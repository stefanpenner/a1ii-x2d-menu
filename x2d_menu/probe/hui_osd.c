/*
 * hui_osd.c — Strictly READ-ONLY OSD pixel snapshot for Sony A1 II (ILCE-1M2, fw 4.00)
 *
 * Purpose: settle what BMP_PixelFormat fmt=1 means on this camera (RGBA4444 vs RGB565 vs ARGB1555) by copying the
 * on-screen 640x480 16-bpp OSD bitmap as it is, so it can be decoded on the Mac under each hypothesis.
 *
 * SAFETY (AGENTS.md; same delivery as hui_recon: loaded once over USB service mode, deleted in the same session):
 *   - Writes ONLY ONE file: /tmp_wbshd/readcheck_result.txt (O_WRONLY|O_CREAT|O_EXCL). Never overwrites.
 *   - ZERO memory writes outside its own stack/.bss. ZERO calls to lock, draw, swap, setter or appFw getter functions.
 *   - Calls only what hui_recon v2 already called on this camera: appFw dlsym (PLT) and the GRM bitmap query getters.
 *     It does NOT call GRM_bitmapReadLockBits (a virtual of unknown locking behaviour).
 *   - Every raw memory read goes through readable(): the range must lie inside ONE mapping of /proc/self/maps whose
 *     permissions start with 'r'. The frame is dumped only from a /dev mapping whose page offset places it at exactly the
 *     physical address GRM_bitmapGetPhysicalAddress reported (PROVEN: DRAM, not a register window), or from a dedicated
 *     anonymous mapping no larger than the frame + 64 KiB. Heap and other candidates are listed (32-byte peek if ordinary
 *     RAM), never dumped. /dev and file mappings are never peeked unless PROVEN.
 *   - If the result file exists, or the appFw.so guards do not match 4.00, it does nothing more.
 *
 * v2: the frame is read ONCE into a snapshot, and the byte count and the pairs both come from it.
 *
 * Output: text sections, then one binary block "== osd_rle ... raw N bytes follow\n" of little-endian
 * (u16 value, u16 run) pairs covering width*height pixels row by row, then "== verdict: ..." and "== done".
 */
#include "hui_body_addrs.h"

typedef unsigned char  u8;
typedef unsigned short u16;
typedef short          i16;
typedef unsigned int   u32;
typedef int            i32;
typedef unsigned long  u64;
typedef long           i64;

#define RESULT_PATH "/tmp_wbshd/readcheck_result.txt"
#define TOTAL_CAP   (256 * 1024)
#define RLE_CAP     (224 * 1024)           /* bytes of (value, run) pairs; above this the dump is truncated */
#define MAPS_CAP    (256 * 1024)
#define MAX_MAPS    4096
#define OBJ_SCAN    0x200                  /* bytes of the bitmap object scanned for a pixel pointer */
#define BIG_MAP     (512 * 1024)
#define SNAP_CAP    (1024 * 1024)           /* the frame is copied here ONCE, then encoded from the copy */

#define NR_openat 56
#define NR_close  57
#define NR_read   63
#define NR_write  64
#define AT_FDCWD (-100)
#define F_RDONLY 0
#define F_NEW    (1 | 0x40 | 0x80)

static i64 sc(i64 n, i64 a, i64 b, i64 c, i64 d)
{
    register i64 x8 __asm__("x8") = n;
    register i64 x0 __asm__("x0") = a;
    register i64 x1 __asm__("x1") = b;
    register i64 x2 __asm__("x2") = c;
    register i64 x3 __asm__("x3") = d;
    __asm__ volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2), "r"(x3) : "memory", "cc");
    return x0;
}
static i64 sys_open(const char *p, int fl, int mode) { return sc(NR_openat, AT_FDCWD, (i64)p, fl, mode); }
static i64 sys_read(int fd, void *b, u64 n)          { return sc(NR_read, fd, (i64)b, (i64)n, 0); }
static i64 sys_write(int fd, const void *b, u64 n)   { return sc(NR_write, fd, (i64)b, (i64)n, 0); }
static i64 sys_close(int fd)                         { return sc(NR_close, fd, 0, 0, 0); }

/* ------------------------------------------------------------------ output */
static int out_fd = -1;
static u64 out_total = 0;
static u64 slen(const char *s) { u64 n = 0; while (s[n]) n++; return n; }

__attribute__((noinline)) static void put(const void *b, u64 n)
{
    if (out_fd < 0 || out_total >= TOTAL_CAP) return;
    if (n > TOTAL_CAP - out_total) n = TOTAL_CAP - out_total;
    const u8 *p = (const u8 *)b;
    while (n) {
        i64 w = sys_write(out_fd, p, n);
        if (w <= 0) { out_fd = -1; return; }
        p += w; n -= (u64)w; out_total += (u64)w;
    }
}
static void puts_(const char *s) { put(s, slen(s)); }
static void putdec(i64 v)
{
    char t[24]; int i = 23, neg = v < 0; u64 u = neg ? (u64)(-v) : (u64)v;
    t[i] = 0;
    do { t[--i] = (char)('0' + (u % 10)); u /= 10; } while (u);
    if (neg) t[--i] = '-';
    puts_(t + i);
}
static const char HX[] = "0123456789abcdef";
static void puthex64(u64 v)
{
    char b[18]; int k = 0, st = 0;
    b[k++] = '0'; b[k++] = 'x';
    for (int sh = 60; sh >= 0; sh -= 4) { u8 d = (u8)((v >> sh) & 15); if (d || st || sh == 0) { b[k++] = HX[d]; st = 1; } }
    put(b, (u64)k);
}
static void puthexbytes(const volatile u8 *p, u64 n)
{
    char b[64];
    for (u64 i = 0; i < n;) {
        int k = 0;
        for (; k < 64 && i < n; i++) { u8 v = p[i]; b[k++] = HX[v >> 4]; b[k++] = HX[v & 15]; }
        put(b, (u64)k);
    }
}

/* ------------------------------------------------------------------ /proc/self/maps */
static char maps_buf[MAPS_CAP];
static u64 maps_len;
struct map { u64 lo, hi, off; u32 line, linelen; u8 r; u8 kind; };   /* kind: 0 anon, 1 [heap], 2 /dev/..., 3 other */
static struct map maps[MAX_MAPS];
static u32 nmaps;

static int parse_hex(const char **pp, const char *end, u64 *out)
{
    const char *p = *pp; u64 v = 0; int n = 0;
    for (; p < end; p++, n++) {
        char c = *p; u32 d;
        if (c >= '0' && c <= '9') d = (u32)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (u32)(c - 'a' + 10);
        else break;
        v = (v << 4) | d;
    }
    *pp = p; *out = v; return n;
}
static int starts(const char *s, const char *e, const char *pre)
{
    while (*pre) { if (s >= e || *s++ != *pre++) return 0; }
    return 1;
}
static int ends_with(const char *s, u64 n, const char *suf)
{
    u64 w = slen(suf);
    if (n < w) return 0;
    for (u64 i = 0; i < w; i++) if (s[n - w + i] != suf[i]) return 0;
    return 1;
}

static void read_maps(void)
{
    maps_len = 0; nmaps = 0;
    i64 fd = sys_open("/proc/self/maps", F_RDONLY, 0);
    if (fd < 0) return;
    while (maps_len + 1 < sizeof(maps_buf)) {
        i64 r = sys_read((int)fd, maps_buf + maps_len, sizeof(maps_buf) - 1 - maps_len);
        if (r <= 0) break;
        maps_len += (u64)r;
    }
    maps_buf[maps_len] = 0;
    sys_close((int)fd);
    for (u64 pos = 0; pos < maps_len && nmaps < MAX_MAPS;) {
        u64 end = pos;
        while (end < maps_len && maps_buf[end] != '\n') end++;
        const char *p = maps_buf + pos, *e = maps_buf + end;
        struct map m = { 0, 0, 0, (u32)pos, (u32)(end - pos), 0, 3 };
        if (parse_hex(&p, e, &m.lo) && p < e && *p++ == '-' && parse_hex(&p, e, &m.hi) && p < e && *p++ == ' ' && e - p > 5) {
            m.r = (p[0] == 'r');
            p += 5;                                            /* "rwxp " */
            if (parse_hex(&p, e, &m.off)) {
                int fields = 0;                                /* skip " dev inode" to the path */
                while (p < e && fields < 3) { while (p < e && *p == ' ') p++; if (fields < 2) { while (p < e && *p != ' ') p++; } fields++; }
                if (p >= e)                         m.kind = 0;
                else if (starts(p, e, "[heap]"))    m.kind = 1;
                else if (starts(p, e, "/dev/"))     m.kind = 2;
                else                                m.kind = 3;
                if (m.hi > m.lo) maps[nmaps++] = m;
            }
        }
        pos = end + 1;
    }
}

static const struct map *map_of(u64 a, u64 n)
{
    for (u32 i = 0; i < nmaps; i++)
        if (maps[i].r && a >= maps[i].lo && n <= maps[i].hi - maps[i].lo && a - maps[i].lo <= maps[i].hi - maps[i].lo - n)
            return &maps[i];
    return 0;
}
static int readable(u64 a, u64 n) { return n && map_of(a, n) != 0; }

static void put_map_line(const struct map *m) { put(maps_buf + m->line, m->linelen); puts_("\n"); }

static int find_lib(const char *suffix, u64 *lo, u64 *hi)
{
    for (u32 i = 0; i < nmaps; i++)
        if (maps[i].off == 0 && ends_with(maps_buf + maps[i].line, maps[i].linelen, suffix)) { *lo = maps[i].lo; *hi = maps[i].hi; return maps[i].r; }
    return 0;
}

/* ------------------------------------------------------------------ RLE of the pixel buffer */
static u64 rle_bytes(const volatile u16 *px, u64 n)
{
    u64 pairs = 0;
    for (u64 i = 0; i < n;) {
        u16 v = px[i]; u64 j = i + 1;
        while (j < n && px[j] == v && j - i < 0xFFFF) j++;
        pairs++; i = j;
    }
    return pairs * 4;
}
static void rle_emit(const volatile u16 *px, u64 n, u64 cap)
{
    u8 b[256]; u32 k = 0; u64 done = 0;
    for (u64 i = 0; i < n && done < cap;) {
        u16 v = px[i]; u64 j = i + 1;
        while (j < n && px[j] == v && j - i < 0xFFFF) j++;
        u16 run = (u16)(j - i);
        b[k++] = (u8)v; b[k++] = (u8)(v >> 8); b[k++] = (u8)run; b[k++] = (u8)(run >> 8);
        done += 4;
        if (k == sizeof(b)) { put(b, k); k = 0; }
        i = j;
    }
    if (k) put(b, k);
}

/* ------------------------------------------------------------------ main */
typedef void *(*dlsym_fn)(void *, const char *);
typedef i32 (*grm_get_on_bmp_fn)(void **);
typedef i32 (*grm_q_fn)(void *, void *);

static const char *const KIND[] = { "anon", "heap", "dev", "file" };
static u16 snap[SNAP_CAP / 2];

__attribute__((constructor)) static void hui_osd_main(void)
{
    i64 fd = sys_open(RESULT_PATH, F_NEW, 0644);
    if (fd < 0) return;
    out_fd = (int)fd;
    puts_("hui_osd 2 " HUI_BODY_TAG_STR " READ-ONLY\n");
    read_maps();
    puts_("maps_bytes "); putdec((i64)maps_len); puts_(" mappings "); putdec(nmaps); puts_("\n");

    u64 app_lo = 0, app_hi = 0;
    int guards_ok = 0;
    if (find_lib("/appFw.so", &app_lo, &app_hi) && app_hi - app_lo >= HUI_BODY_APPFW_CAVE_END) {
        const volatile u32 *h = (const volatile u32 *)(app_lo + HUI_BODY_APPFW_PROCESS_INPUT_EVENT);
        int stock = h[0] == HUI_BODY_APPFW_HOOK_GUARD_W0, patched = h[0] == HUI_BODY_APPFW_HOOK_BRANCH_TO_CAVE;
        guards_ok = (stock || patched) && h[1] == HUI_BODY_APPFW_HOOK_GUARD_W1 && h[2] == HUI_BODY_APPFW_HOOK_GUARD_W2 &&
                    h[3] == HUI_BODY_APPFW_HOOK_GUARD_W3;
        puts_("hook@"); puthex64(HUI_BODY_APPFW_PROCESS_INPUT_EVENT); puts_(" "); puts_(guards_ok ? (stock ? "STOCK\n" : "PATCHED\n") : "MISMATCH\n");
    } else {
        puts_("!! appFw.so mapping missing or shorter than expected\n");
    }
    if (!guards_ok) {
        puts_("== verdict: NOT READY (guards did not match " HUI_BODY_TAG_STR ")\n== done\n");
        sys_close(out_fd); out_fd = -1;
        return;
    }

    dlsym_fn fn_dlsym = (dlsym_fn)(app_lo + HUI_BODY_APPFW_DLSYM_PLT);
    grm_get_on_bmp_fn get_bmp = (grm_get_on_bmp_fn)fn_dlsym(0, "GRM_screenGetOnBitmap");
    grm_q_fn get_sz   = (grm_q_fn)fn_dlsym(0, "GRM_bitmapGetSize");
    grm_q_fn get_row  = (grm_q_fn)fn_dlsym(0, "GRM_bitmapGetRowPixelCount");
    grm_q_fn get_fmt  = (grm_q_fn)fn_dlsym(0, "GRM_bitmapGetFormat");
    grm_q_fn get_rect = (grm_q_fn)fn_dlsym(0, "GRM_bitmapGetRectangle");
    grm_q_fn get_phys = (grm_q_fn)fn_dlsym(0, "GRM_bitmapGetPhysicalAddress");
    if (!get_bmp || !get_sz || !get_row || !get_fmt || !get_rect || !get_phys) {
        puts_("!! a GRM symbol did not resolve\n== verdict: NOT DUMPED (symbols)\n== done\n");
        sys_close(out_fd); out_fd = -1;
        return;
    }

    u64 bo[2] = { 0, 0 }, sz[2] = { 0, 0 }, row[2] = { 0, 0 }, fmt[2] = { 0, 0 }, rect[2] = { 0, 0 }, phys[2] = { 0, 0 };
    i32 rc = get_bmp((void **)bo);
    u64 bmp = bo[0];
    if (rc != 0 || !bmp) {
        puts_("!! no on-screen bitmap\n== verdict: NOT DUMPED (bitmap)\n== done\n");
        sys_close(out_fd); out_fd = -1;
        return;
    }
    get_sz((void *)bmp, sz); get_row((void *)bmp, row); get_fmt((void *)bmp, fmt);
    get_rect((void *)bmp, rect); get_phys((void *)bmp, phys);
    u64 bytes = sz[0], width = (u16)row[0];
    u64 height = width ? bytes / (width * 2) : 0;
    puts_("bitmap "); puthex64(bmp); puts_(" fmt "); putdec((i64)(u32)fmt[0]); puts_(" bytes "); putdec((i64)bytes);
    puts_(" width "); putdec((i64)width); puts_(" height "); putdec((i64)height); puts_(" phys "); puthex64(phys[0]); puts_("\n");

    puts_("== large mappings (>= 512 KiB, not file-backed, first 48)\n");
    for (u32 i = 0, shown = 0; i < nmaps && shown < 48; i++)
        if (maps[i].hi - maps[i].lo >= BIG_MAP && maps[i].kind != 3) { puts_("  "); put_map_line(&maps[i]); shown++; }

    u64 obj_n = OBJ_SCAN;
    while (obj_n && !readable(bmp, obj_n)) obj_n -= 0x20;
    puts_("== bitmap object "); puthex64(bmp); puts_(" bytes "); putdec((i64)obj_n); puts_("\n  ");
    puthexbytes((const volatile u8 *)bmp, obj_n); puts_("\n");

    if (readable(rect[0], 8)) {
        const volatile i16 *q = (const volatile i16 *)rect[0];
        puts_("rect "); putdec(q[0]); puts_(","); putdec(q[1]); puts_(","); putdec(q[2]); puts_(","); putdec(q[3]); puts_("\n");
    } else {
        puts_("rect not readable at "); puthex64(rect[0]); puts_("\n");
    }

    /* Pixel buffer candidates: qwords of the bitmap object that point at a readable range of `bytes`.
     * Ranked: 2 = proven (a /dev mapping whose page offset puts it at exactly the reported physical address),
     *         1 = a dedicated anonymous mapping no larger than the frame + 64 KiB, 0 = unproven (heap, big anon): listed only. */
    u64 pick = 0;
    int pick_rank = -1;
    const char *why = "no candidate";
    puts_("== pixel candidates\n");
    if (bytes == 0 || width == 0 || height == 0 || bytes > SNAP_CAP || (bytes & 1) || width * height * 2 > bytes) {
        why = "implausible size";
    } else {
        for (u64 o = 0; o + 8 <= obj_n; o += 8) {
            u64 q = *(const volatile u64 *)(bmp + o);
            const struct map *m = map_of(q, bytes);
            if (!m || (q & 1)) continue;
            u64 pa = m->off + (q - m->lo);
            int rank = (m->kind == 2 && pa == phys[0]) ? 2 : (m->kind == 0 && m->hi - m->lo <= bytes + 0x10000) ? 1 : 0;
            int peekable = rank == 0 && m->kind <= 1;          /* unproven ordinary RAM only: the frame itself is read once, below */
            puts_("  obj+"); puthex64(o); puts_(" -> "); puthex64(q); puts_(" "); puts_(KIND[m->kind]);
            if (m->kind == 2) { puts_(" pgoff_phys "); puthex64(pa); }
            puts_(rank == 2 ? " PROVEN" : rank == 1 ? " DEDICATED" : " unproven");
            if (peekable) { puts_(" peek "); puthexbytes((const volatile u8 *)q, 32); }
            puts_("\n");
            if (rank > pick_rank && rank > 0) { pick = q; pick_rank = rank; }
        }
        /* A /dev mapping whose page offset covers the reported physical address. */
        for (u32 i = 0; i < nmaps && phys[0]; i++) {
            const struct map *m = &maps[i];
            if (m->kind != 2 || !m->r || phys[0] < m->off || phys[0] - m->off >= m->hi - m->lo) continue;
            u64 va = m->lo + (phys[0] - m->off);
            int fits = readable(va, bytes);
            puts_("  phys-map "); puthex64(va); puts_(" "); puts_(fits ? "PROVEN" : "too short"); puts_(" in "); put_map_line(m);
            if (fits && pick_rank < 2) { pick = va; pick_rank = 2; }
        }
        if (!pick) why = "no proven or dedicated frame mapping (candidates listed above)";
    }

    if (pick) {
        /* One pass over the live frame into the snapshot; everything after this reads the snapshot only (v1 read the
         * live frame twice, so the header's byte count and the emitted pairs could disagree when the UI redrew). */
        u64 n = width * height;
        const volatile u16 *live = (const volatile u16 *)pick;
        for (u64 i = 0; i < n; i++) snap[i] = live[i];
        puts_("frame_head "); puthexbytes((const volatile u8 *)snap, 32); puts_("\n");
        u64 rb = rle_bytes(snap, n);
        u64 emit = rb > RLE_CAP ? RLE_CAP : rb;
        puts_("== osd_rle va "); puthex64(pick); puts_(" width "); putdec((i64)width); puts_(" height "); putdec((i64)height);
        puts_(" pairs_bytes "); putdec((i64)rb); puts_(" raw "); putdec((i64)emit); puts_(" bytes follow\n");
        rle_emit(snap, n, emit);
        puts_("\n");
        puts_(rb > RLE_CAP ? "!! rle truncated\n== verdict: DUMPED (truncated)\n" : "== verdict: DUMPED\n");
    } else {
        puts_("== verdict: NOT DUMPED ("); puts_(why); puts_(")\n");
    }
    puts_("== done\n");
    sys_close(out_fd);
    out_fd = -1;
}
