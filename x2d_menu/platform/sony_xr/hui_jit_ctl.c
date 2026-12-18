/*
 * hui_jit_ctl.c — Generic RAM-only Installer & Putback Helper for any Sony BIONZ XR body
 *
 * Compiled with -I <bodies/<id>/build> so hui_body_addrs.h and hui_cave_bytes.h
 * supply all body-specific addresses, guards, and the 256-byte cave trampoline.
 *
 * Build modes:
 *   -DACTION_INSTALL=1 -> libJit_<id>_hui_install.so (< 20 KB, single USB packet)
 *   -DACTION_PUTBACK=1 -> libJit_<id>_hui_putback.so (< 20 KB, single USB packet)
 *
 * SAFETY (AGENTS.md):
 *   - RAM-only USB service mode ONLY. Zero flash writes, zero /etc/ld.so.preload,
 *     zero /setting writes, zero Backup_write*, zero format tools.
 *   - Stock old-value guards verified on EVERY byte BEFORE any write occurs.
 *   - Apply order: cave trampoline FIRST -> 4-byte hook branches LAST.
 *   - Putback order: shutdown overlay -> restore all 4 hook branches FIRST -> zero cave LAST.
 *   - Cache maintenance (dc cvau, dsb ish, ic ivau, dsb ish, isb) + read-back verification.
 *   - Full automatic rollback on any write or read-back failure.
 */
#include "hui_body_addrs.h"
#include "hui_cave_bytes.h"
#ifdef ACTION_INSTALL
#include "hui_overlay_meta.h"
#endif

#if !defined(ACTION_INSTALL) && !defined(ACTION_PUTBACK)
#error "Define either -DACTION_INSTALL=1 or -DACTION_PUTBACK=1"
#endif

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef unsigned long  u64;
typedef long           i64;

#define RESULT_PATH  "/tmp_wbshd/readcheck_result.txt"
#define STAGING_PATH "/tmp_wbshd/libHuiOverlay.so.staging"
#ifdef ACTION_INSTALL
#define OVERLAY_PATH HUI_OVERLAY_PATH
#else
#define OVERLAY_PATH "/tmp_wbshd/libHuiOverlay.so"
#endif
#define TOTAL_CAP    (64 * 1024)
#define MAPS_CAP     (256 * 1024)

/* RTLD flags on AArch64 glibc */
#define RTLD_LOCAL    0x00000
#define RTLD_NOW      0x00002
#define RTLD_GLOBAL   0x00100
#define RTLD_NODELETE 0x01000

/* AArch64 Linux syscalls */
#define NR_renameat 38
#define NR_openat   56
#define NR_close    57
#define NR_read     63
#define NR_write    64
#define NR_pwrite64 68

#define AT_FDCWD (-100)
#define F_RDONLY 0
#define F_RDWR   2
#define F_NEW    (1 | 0x40 | 0x80)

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
static i64 sys_pwrite64(int fd, const void *b, u64 n, u64 off) { return sc(NR_pwrite64, fd, (i64)b, (i64)n, (i64)off, 0, 0); }
#ifdef ACTION_INSTALL
static i64 sys_rename(const char *oldp, const char *newp) { return sc(NR_renameat, AT_FDCWD, (i64)oldp, AT_FDCWD, (i64)newp, 0, 0); }

/* Minimal freestanding SHA-256 (FIPS 180-4) to verify staged libHuiOverlay.so before dlopen */
static const u32 SHA_K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static inline u32 rotr32(u32 x, u32 n) { return (x >> n) | (x << (32 - n)); }

static void sha256_block(u32 s[8], const u8 blk[64])
{
    u32 w[64];
    for (int i = 0; i < 16; i++)
        w[i] = ((u32)blk[4*i] << 24) | ((u32)blk[4*i+1] << 16) | ((u32)blk[4*i+2] << 8) | blk[4*i+3];
    for (int i = 16; i < 64; i++) {
        u32 s0 = rotr32(w[i-15], 7) ^ rotr32(w[i-15], 18) ^ (w[i-15] >> 3);
        u32 s1 = rotr32(w[i-2], 17) ^ rotr32(w[i-2], 19) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    u32 a=s[0], b=s[1], c=s[2], d=s[3], e=s[4], f=s[5], g=s[6], h=s[7];
    for (int i = 0; i < 64; i++) {
        u32 S1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
        u32 ch = (e & f) ^ ((~e) & g);
        u32 t1 = h + S1 + ch + SHA_K[i] + w[i];
        u32 S0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
        u32 maj = (a & b) ^ (a & c) ^ (b & c);
        u32 t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    s[0]+=a; s[1]+=b; s[2]+=c; s[3]+=d; s[4]+=e; s[5]+=f; s[6]+=g; s[7]+=h;
}

static u8 sha_io[4096];

static int verify_file_sha256(const char *path, u64 want_len, const u8 want_digest[32])
{
    i64 fd = sys_open(path, F_RDONLY, 0);
    if (fd < 0) return 0;
    u32 s[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    u8 blk[64];
    u32 blen = 0;
    u64 total = 0;
    for (;;) {
        i64 r = sys_read((int)fd, sha_io, sizeof(sha_io));
        if (r < 0) { sys_close((int)fd); return 0; }
        if (r == 0) break;
        total += (u64)r;
        if (total > want_len) { sys_close((int)fd); return 0; }
        for (i64 i = 0; i < r; i++) {
            blk[blen++] = sha_io[i];
            if (blen == 64) { sha256_block(s, blk); blen = 0; }
        }
    }
    sys_close((int)fd);
    if (total != want_len) return 0;
    blk[blen++] = 0x80;
    if (blen > 56) {
        while (blen < 64) blk[blen++] = 0;
        sha256_block(s, blk);
        blen = 0;
    }
    while (blen < 56) blk[blen++] = 0;
    u64 bits = total * 8ULL;
    for (int i = 7; i >= 0; i--) blk[56 + (7 - i)] = (u8)(bits >> (8 * i));
    sha256_block(s, blk);
    for (int i = 0; i < 8; i++) {
        u32 v = s[i];
        if ((u8)(v >> 24) != want_digest[4*i] || (u8)(v >> 16) != want_digest[4*i+1] ||
            (u8)(v >> 8)  != want_digest[4*i+2] || (u8)v != want_digest[4*i+3])
            return 0;
    }
    return 1;
}
#endif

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
static const char HEX[] = "0123456789abcdef";
static void puthex64(u64 v)
{
    char b[18]; int k = 0, st = 0;
    b[k++] = '0'; b[k++] = 'x';
    for (int sh = 60; sh >= 0; sh -= 4) {
        u8 d = (u8)((v >> sh) & 0xFU);
        if (d || st || sh == 0) { b[k++] = HEX[d]; st = 1; }
    }
    put(b, (u64)k);
}

static char maps_buf[MAPS_CAP];
static u64  maps_len = 0;

static void read_maps(void)
{
    maps_len = 0;
    i64 fd = sys_open("/proc/self/maps", F_RDONLY, 0);
    if (fd < 0) return;
    while (maps_len + 1 < MAPS_CAP) {
        i64 r = sys_read((int)fd, maps_buf + maps_len, MAPS_CAP - 1 - maps_len);
        if (r <= 0) break;
        maps_len += (u64)r;
    }
    maps_buf[maps_len] = '\0';
    sys_close((int)fd);
}

static int parse_hex_u64(const char **pp, u64 *out)
{
    const char *p = *pp;
    u64 v = 0;
    int any = 0;
    while (*p) {
        u8 c = (u8)*p;
        u8 d;
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = (u8)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (u8)(c - 'A' + 10);
        else break;
        v = (v << 4) | d;
        any = 1;
        p++;
    }
    *pp = p;
    *out = v;
    return any;
}

static int line_contains(const char *s, const char *e, const char *needle)
{
    u64 nlen = slen(needle);
    if (!nlen || (u64)(e - s) < nlen) return 0;
    for (const char *p = s; p + nlen <= e; p++) {
        u64 i = 0;
        while (i < nlen && p[i] == needle[i]) i++;
        if (i == nlen) return 1;
    }
    return 0;
}

static int find_appfw(u64 *out_lo, u64 *out_hi)
{
    const char *p = maps_buf;
    const char *end = maps_buf + maps_len;
    while (p < end) {
        const char *nl = p;
        while (nl < end && *nl != '\n') nl++;
        if (line_contains(p, nl, "appFw.so")) {
            const char *q = p;
            u64 lo = 0, hi = 0, off = 0;
            if (parse_hex_u64(&q, &lo) && *q == '-') {
                q++;
                if (parse_hex_u64(&q, &hi) && *q == ' ') {
                    q++;
                    int is_rx = (q + 3 <= nl && q[0] == 'r' && q[2] == 'x');
                    while (q < nl && *q != ' ') q++;
                    if (q < nl) q++;
                    if (is_rx && parse_hex_u64(&q, &off) && off == 0) {
                        *out_lo = lo;
                        *out_hi = hi;
                        return 1;
                    }
                }
            }
        }
        p = (nl < end) ? nl + 1 : end;
    }
    return 0;
}

static void sync_icache(u64 addr, u64 len)
{
    u64 p = addr & ~63UL;
    u64 e = addr + len;
    for (; p < e; p += 64) __asm__ volatile("dc cvau, %0" : : "r"(p) : "memory");
    __asm__ volatile("dsb ish" : : : "memory");
    for (p = addr & ~63UL; p < e; p += 64) __asm__ volatile("ic ivau, %0" : : "r"(p) : "memory");
    __asm__ volatile("dsb ish" : : : "memory");
    __asm__ volatile("isb" : : : "memory");
}

static int mem_eq(const volatile u8 *a, const u8 *b, u64 n)
{
    for (u64 i = 0; i < n; i++) if (a[i] != b[i]) return 0;
    return 1;
}

static int mem_is_zero(const volatile u8 *a, u64 n)
{
    for (u64 i = 0; i < n; i++) if (a[i] != 0) return 0;
    return 1;
}

static int patch_bytes(int pm_fd, u64 va, const u8 *data, u64 len)
{
    if (sys_pwrite64(pm_fd, data, len, va) != (i64)len) return 0;
    sync_icache(va, len);
    return mem_eq((const volatile u8 *)va, data, len);
}

typedef struct {
    volatile u8 open_flag;
    u8          _pad[7];
    u64         input_fn;
    u64         touch_fn;
    u64         shutdown_fn;
} hui_tramp_ctx_t;

typedef void *(*pfn_dlsym)(void *, const char *);
typedef void *(*pfn_dlopen)(const char *, int);
typedef void  (*pfn_hui_init)(u64);
typedef hui_tramp_ctx_t *(*pfn_hui_get_ctx)(void);
typedef void  (*pfn_hui_shutdown)(void);

__attribute__((constructor)) static void hui_ctl_main(void)
{
    i64 fd = sys_open(RESULT_PATH, F_NEW, 0644);
    if (fd < 0) return;
    out_fd = (int)fd;

#ifdef ACTION_INSTALL
    puts_("hui_ctl 1 " HUI_BODY_TAG_STR " INSTALL (RAM-only)\n");
#else
    puts_("hui_ctl 1 " HUI_BODY_TAG_STR " PUTBACK (RAM-only)\n");
#endif

    read_maps();
    u64 lo = 0, hi = 0;
    if (!find_appfw(&lo, &hi) || (hi - lo) < HUI_BODY_APPFW_CAVE_END) {
        puts_("!! appFw.so not found or mapping too short; nothing is written\n");
        goto finish;
    }
    puts_("appFw.so base="); puthex64(lo); puts_(" end="); puthex64(hi); puts_("\n");

    const volatile u32 *h  = (const volatile u32 *)(lo + HUI_BODY_APPFW_PROCESS_INPUT_EVENT);
    const volatile u32 *tp = (const volatile u32 *)(lo + HUI_BODY_APPFW_TOUCH_PRESS);
    const volatile u32 *tm = (const volatile u32 *)(lo + HUI_BODY_APPFW_TOUCH_MOVE);
    const volatile u32 *tr = (const volatile u32 *)(lo + HUI_BODY_APPFW_TOUCH_RELEASE);
    const volatile u8  *c  = (const volatile u8  *)(lo + HUI_BODY_APPFW_CAVE_START);

    int guard_tail_ok = (h[1] == HUI_BODY_APPFW_HOOK_GUARD_W1 &&
                         h[2] == HUI_BODY_APPFW_HOOK_GUARD_W2 &&
                         h[3] == HUI_BODY_APPFW_HOOK_GUARD_W3 &&
                         tp[1] == HUI_BODY_APPFW_TOUCH_PRESS_W1 &&
                         tm[1] == HUI_BODY_APPFW_TOUCH_MOVE_W1 &&
                         tr[1] == HUI_BODY_APPFW_TOUCH_RELEASE_W1);
#if HUI_BODY_HAS_GET_ISO_GUARD
    {
        const volatile u32 *g = (const volatile u32 *)(lo + HUI_BODY_APPFW_GET_ISO_SENSITIVITY);
        if (g[0] != HUI_BODY_APPFW_GET_ISO_GUARD_W0 ||
            g[1] != HUI_BODY_APPFW_GET_ISO_GUARD_W1 ||
            g[2] != HUI_BODY_APPFW_GET_ISO_GUARD_W2 ||
            g[3] != HUI_BODY_APPFW_GET_ISO_GUARD_W3)
            guard_tail_ok = 0;
    }
#endif
    int touch_all_stock = (tp[0] == HUI_BODY_APPFW_TOUCH_PRESS_STOCK &&
                           tm[0] == HUI_BODY_APPFW_TOUCH_MOVE_STOCK &&
                           tr[0] == HUI_BODY_APPFW_TOUCH_RELEASE_STOCK);
    int touch_valid = ((tp[0] == HUI_BODY_APPFW_TOUCH_PRESS_STOCK || tp[0] == HUI_BODY_APPFW_TOUCH_PRESS_BRANCH) &&
                       (tm[0] == HUI_BODY_APPFW_TOUCH_MOVE_STOCK  || tm[0] == HUI_BODY_APPFW_TOUCH_MOVE_BRANCH) &&
                       (tr[0] == HUI_BODY_APPFW_TOUCH_RELEASE_STOCK || tr[0] == HUI_BODY_APPFW_TOUCH_RELEASE_BRANCH));
    int is_stock   = guard_tail_ok && (h[0] == HUI_BODY_APPFW_HOOK_GUARD_W0) && touch_all_stock;
    int is_patched = guard_tail_ok && (h[0] == HUI_BODY_APPFW_HOOK_BRANCH_TO_CAVE) && touch_valid;

    if (!is_stock && !is_patched) {
        puts_("!! guard bytes do not match " HUI_BODY_TAG_STR " stock or HUI target; nothing is written\n");
        goto finish;
    }

    pfn_dlsym fn_dlsym = (pfn_dlsym)(lo + HUI_BODY_APPFW_DLSYM_PLT);

#ifdef ACTION_INSTALL
    if (is_patched) {
        puts_("NOTHING TO DO: HUI hook is already installed\n");
        goto finish;
    }
    if (!mem_is_zero(c, HUI_CAVE_TOTAL_BYTES)) {
        puts_("!! cave is not all zeros; nothing is written\n");
        goto finish;
    }

    if (verify_file_sha256(STAGING_PATH, HUI_OVERLAY_SIZE, HUI_OVERLAY_SHA256)) {
        if (sys_rename(STAGING_PATH, OVERLAY_PATH) < 0) {
            puts_("!! rename(" STAGING_PATH " -> " OVERLAY_PATH ") failed; nothing is written\n");
            goto finish;
        }
    } else if (!verify_file_sha256(OVERLAY_PATH, HUI_OVERLAY_SIZE, HUI_OVERLAY_SHA256)) {
        puts_("!! staged overlay missing or SHA-256 mismatch; nothing is written\n");
        goto finish;
    }
    pfn_dlopen fn_dlopen = (pfn_dlopen)fn_dlsym(0, "dlopen");
    if (!fn_dlopen) {
        puts_("!! dlsym(dlopen) failed; nothing is written\n");
        goto finish;
    }
    void *h_ov = fn_dlopen(OVERLAY_PATH, RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
    if (!h_ov) {
        puts_("!! dlopen(" OVERLAY_PATH ") failed; nothing is written\n");
        goto finish;
    }
    pfn_hui_init fn_init = (pfn_hui_init)fn_dlsym(h_ov, "hui_xr_init");
    pfn_hui_get_ctx fn_get_ctx = (pfn_hui_get_ctx)fn_dlsym(h_ov, "hui_xr_get_tramp_ctx");
    if (fn_init) fn_init(lo);
    hui_tramp_ctx_t *ctx = fn_get_ctx ? fn_get_ctx() : 0;
    if (!ctx || !ctx->input_fn || !ctx->touch_fn) {
        puts_("!! hui_xr_get_tramp_ctx not resolved or incomplete; nothing is written\n");
        goto finish;
    }
    puts_("ctx="); puthex64((u64)ctx);
    puts_(" handler="); puthex64(ctx->input_fn);
    puts_(" touch="); puthex64(ctx->touch_fn); puts_("\n");

    u8 cave_buf[HUI_CAVE_TOTAL_BYTES];
    for (u32 i = 0; i < HUI_CAVE_TOTAL_BYTES; i++) cave_buf[i] = HUI_CAVE_TEMPLATE[i];
    u64 cptr = (u64)ctx;
    for (u32 i = 0; i < 8; i++) cave_buf[HUI_CAVE_CTX_SLOT_OFF + i] = (u8)(cptr >> (8 * i));

    u32 hook_vas[4]    = { (u32)HUI_BODY_APPFW_PROCESS_INPUT_EVENT, (u32)HUI_BODY_APPFW_TOUCH_PRESS,
                           (u32)HUI_BODY_APPFW_TOUCH_MOVE,          (u32)HUI_BODY_APPFW_TOUCH_RELEASE };
    u32 hook_branch[4] = { HUI_BODY_APPFW_HOOK_BRANCH_TO_CAVE,      HUI_BODY_APPFW_TOUCH_PRESS_BRANCH,
                           HUI_BODY_APPFW_TOUCH_MOVE_BRANCH,        HUI_BODY_APPFW_TOUCH_RELEASE_BRANCH };
    u32 hook_stock[4]  = { HUI_BODY_APPFW_HOOK_STOCK_INSN,          HUI_BODY_APPFW_TOUCH_PRESS_STOCK,
                           HUI_BODY_APPFW_TOUCH_MOVE_STOCK,         HUI_BODY_APPFW_TOUCH_RELEASE_STOCK };

    i64 pm = sys_open("/proc/self/mem", F_RDWR, 0);
    if (pm < 0) {
        puts_("!! /proc/self/mem open failed; nothing is written\n");
        goto finish;
    }

    /* Step 1: Write cave trampoline FIRST */
    if (!patch_bytes((int)pm, lo + HUI_BODY_APPFW_CAVE_START, cave_buf, HUI_CAVE_TOTAL_BYTES)) {
        puts_("!! cave write/readback failed; rolling back\n");
        u8 zeros[HUI_CAVE_TOTAL_BYTES];
        for (u32 i = 0; i < HUI_CAVE_TOTAL_BYTES; i++) zeros[i] = 0;
        int rb = patch_bytes((int)pm, lo + HUI_BODY_APPFW_CAVE_START, zeros, HUI_CAVE_TOTAL_BYTES);
        puts_(rb ? "NOT DONE: cave rolled back cleanly\n" : "!! UNDO INCOMPLETE: cold boot camera\n");
        sys_close((int)pm);
        goto finish;
    }

    /* Step 2: Patch process_input_event + 3 raw touch hooks SECOND (with full rollback on failure) */
    for (int k = 0; k < 4; k++) {
        u32 bw = hook_branch[k];
        u8 bb[4] = { (u8)bw, (u8)(bw >> 8), (u8)(bw >> 16), (u8)(bw >> 24) };
        if (!patch_bytes((int)pm, lo + (u64)hook_vas[k], bb, 4)) {
            puts_("!! hook branch write/readback failed; rolling back\n");
            int ok_all = 1;
            for (int r = k; r >= 0; r--) {
                u32 sw = hook_stock[r];
                u8 sb[4] = { (u8)sw, (u8)(sw >> 8), (u8)(sw >> 16), (u8)(sw >> 24) };
                if (!mem_eq((const volatile u8 *)(lo + (u64)hook_vas[r]), sb, 4) &&
                    !patch_bytes((int)pm, lo + (u64)hook_vas[r], sb, 4)) ok_all = 0;
            }
            u8 zeros[HUI_CAVE_TOTAL_BYTES];
            for (u32 i = 0; i < HUI_CAVE_TOTAL_BYTES; i++) zeros[i] = 0;
            if (!mem_is_zero((const volatile u8 *)(lo + HUI_BODY_APPFW_CAVE_START), HUI_CAVE_TOTAL_BYTES) &&
                !patch_bytes((int)pm, lo + HUI_BODY_APPFW_CAVE_START, zeros, HUI_CAVE_TOTAL_BYTES)) ok_all = 0;
            puts_(ok_all ? "NOT DONE: hook and cave rolled back cleanly\n" : "!! UNDO INCOMPLETE: cold boot camera\n");
            sys_close((int)pm);
            goto finish;
        }
    }

    sys_close((int)pm);
    puts_("DONE: HUI trampoline, input hook, and 3 raw touch hooks installed in RAM\n");

#else /* ACTION_PUTBACK */
    pfn_hui_shutdown fn_shut = 0;
    if (is_patched) {
        u64 cptr = 0;
        for (u32 i = 0; i < 8; i++) cptr |= ((u64)c[HUI_CAVE_CTX_SLOT_OFF + i]) << (8 * i);
        if (cptr >= 0x100000UL) {
            const volatile hui_tramp_ctx_t *ctx = (const volatile hui_tramp_ctx_t *)cptr;
            if (ctx->shutdown_fn >= 0x100000UL) fn_shut = (pfn_hui_shutdown)ctx->shutdown_fn;
        }
    }
    if (!fn_shut) fn_shut = (pfn_hui_shutdown)fn_dlsym(0, "hui_xr_shutdown");
    if (fn_shut) fn_shut();

    if (is_stock && mem_is_zero(c, HUI_CAVE_TOTAL_BYTES)) {
        puts_("NOTHING TO DO: appFw.so is already stock\n");
        goto finish;
    }

    i64 pm = sys_open("/proc/self/mem", F_RDWR, 0);
    if (pm < 0) {
        puts_("!! /proc/self/mem open failed; nothing is written\n");
        goto finish;
    }

    /* Step 1: Restore stock instructions at all 4 hook sites FIRST */
    u32 hook_vas[4]   = { (u32)HUI_BODY_APPFW_PROCESS_INPUT_EVENT, (u32)HUI_BODY_APPFW_TOUCH_PRESS,
                          (u32)HUI_BODY_APPFW_TOUCH_MOVE,          (u32)HUI_BODY_APPFW_TOUCH_RELEASE };
    u32 hook_stock[4] = { HUI_BODY_APPFW_HOOK_STOCK_INSN,          HUI_BODY_APPFW_TOUCH_PRESS_STOCK,
                          HUI_BODY_APPFW_TOUCH_MOVE_STOCK,         HUI_BODY_APPFW_TOUCH_RELEASE_STOCK };
    for (int k = 0; k < 4; k++) {
        u32 sw = hook_stock[k];
        u8 sb[4] = { (u8)sw, (u8)(sw >> 8), (u8)(sw >> 16), (u8)(sw >> 24) };
        if (!mem_eq((const volatile u8 *)(lo + (u64)hook_vas[k]), sb, 4) &&
            !patch_bytes((int)pm, lo + (u64)hook_vas[k], sb, 4)) {
            puts_("!! UNDO INCOMPLETE: could not restore hook site; cold boot camera\n");
            sys_close((int)pm);
            goto finish;
        }
    }

    /* Step 2: Zero the cave SECOND */
    u8 zeros[HUI_CAVE_TOTAL_BYTES];
    for (u32 i = 0; i < HUI_CAVE_TOTAL_BYTES; i++) zeros[i] = 0;
    if (!patch_bytes((int)pm, lo + HUI_BODY_APPFW_CAVE_START, zeros, HUI_CAVE_TOTAL_BYTES)) {
        puts_("!! UNDO INCOMPLETE: hooks restored but cave could not be zeroed\n");
        sys_close((int)pm);
        goto finish;
    }

    sys_close((int)pm);
    puts_("DONE: appFw.so restored to stock (put back)\n");
#endif

finish:
    puts_("== done\n");
    sys_close(out_fd);
    out_fd = -1;
}
