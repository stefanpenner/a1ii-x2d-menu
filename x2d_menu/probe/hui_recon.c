/*
 * hui_recon.c — Strictly READ-ONLY Camera Recon Probe for Sony A1 II (ILCE-1M2, fw 4.00)
 *
 * SAFETY (AGENTS.md):
 *   - RAM-only USB service mode ONLY (loaded via libJiritsu.so dlopen, then dlclosed).
 *   - Writes ONLY ONE file: /tmp_wbshd/readcheck_result.txt (O_WRONLY|O_CREAT|O_EXCL).
 *   - ZERO memory writes to appFw.so, libObj.so, coprocessor, /dev/mem, or flash.
 *   - ZERO calls to Backup_write*, format tools, mount, reboot, or any setter.
 *   - If /tmp_wbshd/readcheck_result.txt already exists, does nothing and returns.
 *
 * What it probes (strictly read-only):
 *   1. Locates appFw.so, libObj.so, libgpe.so, libsencore.so in /proc/self/maps.
 *   2. Verifies appFw.so 4.00 stock guard bytes at process_input_event (0x1d22164),
 *      get_iso_sensitivity (0x2c3a794), and zero-tail cave (0x4d0d8b0..0x4d0e000).
 *   3. Lists display/input device nodes in /dev (read-only getdents64).
 *   4. Resolves libObj.so GRM_* and ux::gfxeng::GraphicsEngine read-only query symbols
 *      via appFw.so's dlsym PLT (0x155fe80) and logs live OSD bitmap dimensions,
 *      row stride, pixel format enum, byte size, and physical address.
 *   5. Reads the system mode word through system_mode_acc (pure address computation:
 *      adrp/mov/add/add/ret, verified in appFw.so 4.00).
 *
 * v2 (2026-12-09, pre-hardware hardening):
 *   - REMOVED the appFw setting getters (ISO, file format, shoot mode, WB temp). Disassembly
 *     shows get_file_format / get_shoot_mode_switch_position take their index in w1, not w0
 *     (v1 passed garbage, which can reach an assert path), and get_iso / get_wb enter a
 *     model-access scope (0x2bc06b4) that is not safe to assume from the USB service thread.
 *     Live writes are disabled, so these values are not needed yet.
 *   - Every GRM out-parameter is a zeroed 16-byte buffer (the virtual callees' store width is
 *     not verified), and the rectangle result is printed raw, NEVER dereferenced (v1 treated
 *     it as a pointer: a crash in im.elf if it is the rectangle itself).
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
#define MAPS_CAP    (256 * 1024)

/* AArch64 Linux syscall numbers (asm-generic/unistd.h) */
#define NR_openat     56
#define NR_close      57
#define NR_getdents64 61
#define NR_read       63
#define NR_write      64

#define AT_FDCWD (-100)
#define F_RDONLY 0
#define F_DIR    (0 | 0x4000)          /* O_RDONLY | O_DIRECTORY on arm64 */
#define F_NEW    (1 | 0x40 | 0x80)     /* O_WRONLY | O_CREAT | O_EXCL */

static i64 sc(i64 n, i64 a, i64 b, i64 c, i64 d, i64 e, i64 f)
{
    register i64 x8 __asm__("x8") = n;
    register i64 x0 __asm__("x0") = a;
    register i64 x1 __asm__("x1") = b;
    register i64 x2 __asm__("x2") = c;
    register i64 x3 __asm__("x3") = d;
    register i64 x4 __asm__("x4") = e;
    register i64 x5 __asm__("x5") = f;
    __asm__ volatile("svc #0"
                     : "+r"(x0)
                     : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
                     : "memory", "cc");
    return x0;
}

static i64 sys_open(const char *p, int flags, int mode) { return sc(NR_openat, AT_FDCWD, (i64)p, flags, mode, 0, 0); }
static i64 sys_read(int fd, void *b, u64 n)             { return sc(NR_read, fd, (i64)b, (i64)n, 0, 0, 0); }
static i64 sys_write(int fd, const void *b, u64 n)      { return sc(NR_write, fd, (i64)b, (i64)n, 0, 0, 0); }
static i64 sys_close(int fd)                            { return sc(NR_close, fd, 0, 0, 0, 0, 0); }
static i64 sys_getdents64(int fd, void *b, u64 n)       { return sc(NR_getdents64, fd, (i64)b, (i64)n, 0, 0, 0); }

/* ------------------------------------------------------------------ output helpers */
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
    char t[24];
    int i = 23, neg = v < 0;
    u64 u = neg ? (u64)(-v) : (u64)v;
    t[i] = 0;
    do { t[--i] = (char)('0' + (u % 10)); u /= 10; } while (u);
    if (neg) t[--i] = '-';
    puts_(t + i);
}

static void puthex64(u64 v)
{
    static const char hx[] = "0123456789abcdef";
    char buf[18];
    int k = 0;
    buf[k++] = '0'; buf[k++] = 'x';
    int started = 0;
    for (int sh = 60; sh >= 0; sh -= 4) {
        u8 d = (u8)((v >> sh) & 0xFU);
        if (d || started || sh == 0) {
            buf[k++] = hx[d];
            started = 1;
        }
    }
    put(buf, (u64)k);
}

static void puthex32_pad(u32 v)
{
    static const char hx[] = "0123456789abcdef";
    char buf[10];
    buf[0] = '0'; buf[1] = 'x';
    for (int i = 0; i < 8; i++) buf[2 + i] = hx[(v >> (28 - 4 * i)) & 0xFU];
    put(buf, 10);
}

/* ------------------------------------------------------------------ /proc/self/maps parser */
static char maps_buf[MAPS_CAP];
static u64  maps_len = 0;

static void read_maps(void)
{
    maps_len = 0;
    i64 fd = sys_open("/proc/self/maps", F_RDONLY, 0);
    if (fd < 0) return;
    while (maps_len + 1 < sizeof(maps_buf)) {
        i64 r = sys_read((int)fd, maps_buf + maps_len, sizeof(maps_buf) - 1 - maps_len);
        if (r <= 0) break;
        maps_len += (u64)r;
    }
    maps_buf[maps_len] = 0;
    sys_close((int)fd);
}

static int parse_hex(const char **pp, u64 *out)
{
    const char *p = *pp;
    u64 v = 0;
    int n = 0;
    for (;; p++, n++) {
        char c = *p;
        u32 d;
        if (c >= '0' && c <= '9') d = (u32)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (u32)(c - 'a' + 10);
        else break;
        v = (v << 4) | d;
    }
    *pp = p;
    *out = v;
    return n;
}

static int ends_with(const char *s, u64 n, const char *suf)
{
    u64 w = slen(suf);
    if (n < w) return 0;
    for (u64 i = 0; i < w; i++) {
        if (s[n - w + i] != suf[i]) return 0;
    }
    return 1;
}

static int find_lib_base(const char *suffix, u64 *lo_out, u64 *hi_out, char perms_out[5])
{
    u64 pos = 0;
    while (pos < maps_len) {
        u64 end = pos;
        while (end < maps_len && maps_buf[end] != '\n') end++;
        const char *line = maps_buf + pos;
        u64 n = end - pos;
        if (ends_with(line, n, suffix)) {
            const char *p = line;
            u64 a = 0, b = 0, off = 1;
            if (parse_hex(&p, &a) && *p++ == '-' && parse_hex(&p, &b) && *p++ == ' ') {
                for (int k = 0; k < 4; k++) perms_out[k] = *p ? *p++ : '-';
                perms_out[4] = 0;
                if (*p++ == ' ' && parse_hex(&p, &off) && off == 0 && b > a) {
                    *lo_out = a;
                    *hi_out = b;
                    return 1;
                }
            }
        }
        pos = end + 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ /dev scan (read-only) */
struct dirent64_ { u64 ino; i64 off; u16 reclen; u8 type; char name[]; };

static int has_prefix(const char *s, const char *pre)
{
    while (*pre) { if (*s++ != *pre++) return 0; }
    return 1;
}

static void probe_dev_nodes(void)
{
    static u8 dbuf[4096];
    puts_("== dev nodes (display/input/gpe)\n");
    i64 fd = sys_open("/dev", F_DIR, 0);
    if (fd < 0) { puts_("!! /dev open failed "); putdec(fd); puts_("\n"); return; }
    int matched = 0;
    for (;;) {
        i64 r = sys_getdents64((int)fd, dbuf, sizeof(dbuf));
        if (r <= 0) break;
        for (i64 o = 0; o < r;) {
            struct dirent64_ *d = (struct dirent64_ *)(dbuf + o);
            if (d->reclen == 0) break;
            const char *nm = d->name;
            if (has_prefix(nm, "fb") || has_prefix(nm, "gpe") || has_prefix(nm, "osd") ||
                has_prefix(nm, "vdf") || has_prefix(nm, "input") || has_prefix(nm, "touch") ||
                has_prefix(nm, "event") || has_prefix(nm, "disp") || has_prefix(nm, "dri")) {
                puts_("  /dev/"); puts_(nm); puts_("\n");
                matched++;
            }
            o += d->reclen;
        }
    }
    sys_close((int)fd);
    puts_("dev_matched "); putdec(matched); puts_("\n");
}

/* ------------------------------------------------------------------ dlsym & GRM/setting recon */
typedef void *(*dlsym_fn)(void *handle, const char *symbol);
typedef u32  *(*sysmode_fn)(void);
typedef u32   (*u32_void_fn)(void);
typedef u32   (*u32_u32_fn)(u32);

typedef i32 (*grm_get_on_bmp_fn)(void **out_bmp);
typedef i32 (*grm_bmp_get_fmt_fn)(void *bmp, i32 *out_fmt);
typedef i32 (*grm_bmp_get_size_fn)(void *bmp, u64 *out_size);
typedef i32 (*grm_bmp_get_rowpix_fn)(void *bmp, i16 *out_pix);
typedef i32 (*grm_bmp_get_rect_fn)(void *bmp, void **out_rect);
typedef i32 (*grm_bmp_get_phys_fn)(void *bmp, u64 *out_phys);
typedef void *(*gfx_get_inst_fn)(void);
typedef u16 (*gfx_get_u16_fn)(void *self);

static void probe_grm_display(dlsym_fn fn_dlsym)
{
    puts_("== display/OSD recon (libObj.so GRM & GraphicsEngine, read-only)\n");
    grm_get_on_bmp_fn     p_get_bmp   = (grm_get_on_bmp_fn)    fn_dlsym(0, "GRM_screenGetOnBitmap");
    grm_bmp_get_fmt_fn    p_get_fmt   = (grm_bmp_get_fmt_fn)   fn_dlsym(0, "GRM_bitmapGetFormat");
    grm_bmp_get_size_fn   p_get_sz    = (grm_bmp_get_size_fn)  fn_dlsym(0, "GRM_bitmapGetSize");
    grm_bmp_get_rowpix_fn p_get_row   = (grm_bmp_get_rowpix_fn)fn_dlsym(0, "GRM_bitmapGetRowPixelCount");
    grm_bmp_get_rect_fn   p_get_rect  = (grm_bmp_get_rect_fn)  fn_dlsym(0, "GRM_bitmapGetRectangle");
    grm_bmp_get_phys_fn   p_get_phys  = (grm_bmp_get_phys_fn)  fn_dlsym(0, "GRM_bitmapGetPhysicalAddress");
    void                 *p_wlock     =                        fn_dlsym(0, "GRM_bitmapWriteLockBits");
    void                 *p_wunlock   =                        fn_dlsym(0, "GRM_bitmapWriteUnlockBits");
    void                 *p_lockswap  =                        fn_dlsym(0, "GRM_fbrmLockSwap");
    void                 *p_unlswap   =                        fn_dlsym(0, "GRM_fbrmUnlockSwap");
    gfx_get_inst_fn       p_gfx_inst  = (gfx_get_inst_fn)      fn_dlsym(0, "_ZN2ux6gfxeng14GraphicsEngine15sys_getInstanceEv");
    gfx_get_u16_fn        p_gfx_w     = (gfx_get_u16_fn)       fn_dlsym(0, "_ZNK2ux6gfxeng14GraphicsEngine19getFramebufferWidthEv");
    gfx_get_u16_fn        p_gfx_h     = (gfx_get_u16_fn)       fn_dlsym(0, "_ZNK2ux6gfxeng14GraphicsEngine20getFramebufferHeightEv");
    void                 *p_gfx_draw  =                        fn_dlsym(0, "_ZN2ux6gfxeng14GraphicsEngine15drawFramebufferEv");

    puts_("  GRM_screenGetOnBitmap     = "); puthex64((u64)p_get_bmp);  puts_("\n");
    puts_("  GRM_bitmapGetFormat       = "); puthex64((u64)p_get_fmt);  puts_("\n");
    puts_("  GRM_bitmapGetSize         = "); puthex64((u64)p_get_sz);   puts_("\n");
    puts_("  GRM_bitmapGetRowPixelCnt  = "); puthex64((u64)p_get_row);  puts_("\n");
    puts_("  GRM_bitmapWriteLockBits   = "); puthex64((u64)p_wlock);    puts_("\n");
    puts_("  GRM_bitmapWriteUnlockBits = "); puthex64((u64)p_wunlock);  puts_("\n");
    puts_("  GRM_fbrmLockSwap          = "); puthex64((u64)p_lockswap); puts_("\n");
    puts_("  GRM_fbrmUnlockSwap        = "); puthex64((u64)p_unlswap);  puts_("\n");
    puts_("  GraphicsEngine::instance  = "); puthex64((u64)p_gfx_inst); puts_("\n");
    puts_("  GraphicsEngine::drawFB    = "); puthex64((u64)p_gfx_draw); puts_("\n");

    if (p_gfx_inst && p_gfx_w && p_gfx_h) {
        void *eng = p_gfx_inst();
        puts_("  gfx_engine_ptr = "); puthex64((u64)eng); puts_("\n");
        if (eng) {
            u16 w = p_gfx_w(eng);
            u16 h = p_gfx_h(eng);
            puts_("  gfx_fb_dims = "); putdec(w); puts_("x"); putdec(h); puts_("\n");
        }
    }

    if (p_get_bmp) {
        u64 bo[2] = { 0, 0 };
        i32 rc = p_get_bmp((void **)bo);
        void *bmp = (void *)bo[0];
        puts_("  on_bitmap rc="); putdec(rc); puts_(" ptr="); puthex64((u64)bmp); puts_("\n");
        if (rc == 0 && bmp) {
            /* Out-parameters: zeroed 16-byte buffers, whatever width the callee stores. */
            if (p_get_fmt) {
                u64 o[2] = { 0, 0 };
                i32 r2 = p_get_fmt(bmp, (i32 *)o);
                puts_("  bmp_format rc="); putdec(r2); puts_(" fmt="); putdec((i32)(u32)o[0]);
                puts_(" raw="); puthex64(o[0]); puts_("\n");
            }
            if (p_get_sz) {
                u64 o[2] = { 0, 0 };
                i32 r2 = p_get_sz(bmp, o);
                puts_("  bmp_size rc="); putdec(r2); puts_(" bytes="); putdec((i64)o[0]); puts_("\n");
            }
            if (p_get_row) {
                u64 o[2] = { 0, 0 };
                i32 r2 = p_get_row(bmp, (i16 *)o);
                puts_("  bmp_row_pixels rc="); putdec(r2); puts_(" px="); putdec((i16)(u16)o[0]);
                puts_(" raw="); puthex64(o[0]); puts_("\n");
            }
            if (p_get_rect) {
                u64 o[2] = { 0, 0 };
                i32 r2 = p_get_rect(bmp, (void **)o);
                /* Printed raw and never dereferenced: whether this is a pointer or the
                 * {x, y, w, h} record itself is what this line is meant to show. */
                puts_("  bmp_rect rc="); putdec(r2); puts_(" raw0="); puthex64(o[0]);
                puts_(" raw1="); puthex64(o[1]); puts_("\n");
            }
            if (p_get_phys) {
                u64 o[2] = { 0, 0 };
                i32 r2 = p_get_phys(bmp, o);
                puts_("  bmp_phys rc="); putdec(r2); puts_(" phys="); puthex64(o[0]); puts_("\n");
            }
        }
    }
}

static void probe_camera_settings(u64 app_lo)
{
    puts_("== live camera state (system_mode_acc only; setting getters removed in v2)\n");

#if HUI_BODY_HAS_ACC_SYSTEM_MODE
    sysmode_fn fn_sysmode = (sysmode_fn)(app_lo + HUI_BODY_APPFW_ACC_SYSTEM_MODE);
    u32 *pmode = fn_sysmode();
    puts_("  system_mode ptr="); puthex64((u64)pmode);
    if (pmode) { puts_(" val="); putdec(*pmode); puts_(" raw="); puthex32_pad(*pmode); }
    puts_("\n");
#else
    (void)app_lo;
#endif
}

__attribute__((constructor)) static void hui_recon_main(void)
{
    i64 fd = sys_open(RESULT_PATH, F_NEW, 0644);
    if (fd < 0) return; /* never overwrite existing result */
    out_fd = (int)fd;

    puts_("hui_recon 2 " HUI_BODY_TAG_STR " READ-ONLY\n");
    read_maps();
    puts_("maps_bytes "); putdec((i64)maps_len); puts_("\n");

    static const char *const libs[] = { "/appFw.so", "/libObj.so", "/libgpe.so", "/libsencore.so" };
    u64 app_lo = 0, app_hi = 0;
    char app_perms[5] = { 0 };
    puts_("== libraries in /proc/self/maps\n");
    for (int i = 0; i < 4; i++) {
        u64 lo = 0, hi = 0;
        char perms[5] = { 0 };
        int ok = find_lib_base(libs[i], &lo, &hi, perms);
        puts_("  "); puts_(libs[i]);
        if (ok) {
            puts_(" "); puthex64(lo); puts_("-"); puthex64(hi); puts_(" "); puts_(perms); puts_("\n");
            if (i == 0) { app_lo = lo; app_hi = hi; for (int k = 0; k < 5; k++) app_perms[k] = perms[k]; }
        } else {
            puts_(" NOT_FOUND\n");
        }
    }

    probe_dev_nodes();

    int guards_ok = 0;
    puts_("== appFw.so guard verification\n");
    if (!app_lo || app_perms[0] != 'r' || (app_hi - app_lo) < HUI_BODY_APPFW_CAVE_END) {
        puts_("!! appFw.so mapping missing or shorter than expected\n");
    } else {
        const volatile u32 *h = (const volatile u32 *)(app_lo + HUI_BODY_APPFW_PROCESS_INPUT_EVENT);
        const volatile u8  *c = (const volatile u8  *)(app_lo + HUI_BODY_APPFW_CAVE_START);

        u32 hw0 = h[0], hw1 = h[1], hw2 = h[2], hw3 = h[3];
        int hook_stock = (hw0 == HUI_BODY_APPFW_HOOK_GUARD_W0 && hw1 == HUI_BODY_APPFW_HOOK_GUARD_W1 &&
                          hw2 == HUI_BODY_APPFW_HOOK_GUARD_W2 && hw3 == HUI_BODY_APPFW_HOOK_GUARD_W3);
        int hook_patched = (hw0 == HUI_BODY_APPFW_HOOK_BRANCH_TO_CAVE && hw1 == HUI_BODY_APPFW_HOOK_GUARD_W1 &&
                            hw2 == HUI_BODY_APPFW_HOOK_GUARD_W2 && hw3 == HUI_BODY_APPFW_HOOK_GUARD_W3);
        int iso_ok = 1;
#if HUI_BODY_HAS_GET_ISO_GUARD
        const volatile u32 *g = (const volatile u32 *)(app_lo + HUI_BODY_APPFW_GET_ISO_SENSITIVITY);
        u32 gw0 = g[0], gw1 = g[1], gw2 = g[2], gw3 = g[3];
        iso_ok = (gw0 == HUI_BODY_APPFW_GET_ISO_GUARD_W0 && gw1 == HUI_BODY_APPFW_GET_ISO_GUARD_W1 &&
                  gw2 == HUI_BODY_APPFW_GET_ISO_GUARD_W2 && gw3 == HUI_BODY_APPFW_GET_ISO_GUARD_W3);
#endif
        u32 cave_nz = 0;
        for (u32 k = 0; k < HUI_BODY_APPFW_CAVE_BYTES; k++) if (c[k] != 0) cave_nz++;

        puts_("  hook@"); puthex64(HUI_BODY_APPFW_PROCESS_INPUT_EVENT); puts_(": "); puthex32_pad(hw0); puts_(" "); puthex32_pad(hw1);
        puts_(hook_stock ? " STOCK\n" : hook_patched ? " PATCHED\n" : " MISMATCH\n");
#if HUI_BODY_HAS_GET_ISO_GUARD
        puts_("  iso_getter@"); puthex64(HUI_BODY_APPFW_GET_ISO_SENSITIVITY); puts_(": "); puthex32_pad(gw0); puts_(" "); puthex32_pad(gw1);
        puts_(iso_ok ? " STOCK\n" : " MISMATCH\n");
#endif
        puts_("  cave_nonzero_bytes: "); putdec(cave_nz); puts_("\n");

        guards_ok = (hook_stock || hook_patched) && iso_ok;
    }

    if (guards_ok) {
        dlsym_fn fn_dlsym = (dlsym_fn)(app_lo + HUI_BODY_APPFW_DLSYM_PLT);
        probe_grm_display(fn_dlsym);
        probe_camera_settings(app_lo);
        puts_("== verdict: READY\n");
    } else {
        puts_("== verdict: NOT READY (guards did not match " HUI_BODY_TAG_STR ")\n");
    }

    puts_("== done\n");
    sys_close(out_fd);
    out_fd = -1;
}
