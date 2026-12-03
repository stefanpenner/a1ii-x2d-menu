/*
 * hui_jit_ctl.c — RAM-only Installer & Putback Helper for A1 II (ILCE-1M2, fw 4.00)
 *
 * Build modes:
 *   -DACTION_INSTALL=1 -> libJit_a1m2_hui_install.so (< 20 KB, single USB packet)
 *   -DACTION_PUTBACK=1 -> libJit_a1m2_hui_putback.so (< 20 KB, single USB packet)
 *
 * SAFETY (AGENTS.md):
 *   - RAM-only USB service mode ONLY. Zero flash writes, zero /etc/ld.so.preload,
 *     zero /setting writes, zero Backup_write*, zero format tools.
 *   - Stock old-value guards verified on EVERY byte BEFORE any write occurs.
 *   - Apply order: cave trampoline FIRST -> 4-byte branch at 0x1d22164 LAST.
 *   - Putback order: restore 0x1d22164 FIRST -> zero cave LAST.
 *   - Cache maintenance (dc cvau, dsb ish, ic ivau, dsb ish, isb) + read-back verification.
 *   - Full automatic rollback on any write or read-back failure.
 */
#include "../../include/a1m2_400_hui_addrs.h"
#include "hui_cave_bytes.h"

#if !defined(ACTION_INSTALL) && !defined(ACTION_PUTBACK)
#error "Define either -DACTION_INSTALL=1 or -DACTION_PUTBACK=1"
#endif

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;
typedef unsigned long  u64;
typedef long           i64;

#define RESULT_PATH  "/tmp_wbshd/readcheck_result.txt"
#define OVERLAY_PATH "/tmp_wbshd/libHuiOverlay.so"
#define TOTAL_CAP    (64 * 1024)
#define MAPS_CAP     (256 * 1024)

/* RTLD flags on AArch64 glibc 2.25 */
#define RTLD_NOW      0x00002
#define RTLD_GLOBAL   0x00100
#define RTLD_NODELETE 0x01000

/* AArch64 Linux syscalls */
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

/* Output log */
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

static void puthex64(u64 v)
{
    static const char hx[] = "0123456789abcdef";
    char buf[18];
    int k = 0, started = 0;
    buf[k++] = '0'; buf[k++] = 'x';
    for (int sh = 60; sh >= 0; sh -= 4) {
        u8 d = (u8)((v >> sh) & 0xFU);
        if (d || started || sh == 0) { buf[k++] = hx[d]; started = 1; }
    }
    put(buf, (u64)k);
}

/* /proc/self/maps lookup */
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
    const char *p = *pp; u64 v = 0; int n = 0;
    for (;; p++, n++) {
        char c = *p; u32 d;
        if (c >= '0' && c <= '9') d = (u32)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (u32)(c - 'a' + 10);
        else break;
        v = (v << 4) | d;
    }
    *pp = p; *out = v; return n;
}

static int find_appfw(u64 *lo_out, u64 *hi_out)
{
    static const char suf[] = "/appFw.so";
    const u64 w = sizeof(suf) - 1;
    u64 pos = 0;
    while (pos < maps_len) {
        u64 end = pos;
        while (end < maps_len && maps_buf[end] != '\n') end++;
        const char *line = maps_buf + pos;
        u64 n = end - pos;
        if (n >= w) {
            int ok = 1;
            for (u64 i = 0; i < w; i++) if (line[n - w + i] != suf[i]) { ok = 0; break; }
            if (ok) {
                const char *p = line;
                u64 a = 0, b = 0, off = 1;
                char perms[5] = { 0 };
                if (parse_hex(&p, &a) && *p++ == '-' && parse_hex(&p, &b) && *p++ == ' ') {
                    for (int k = 0; k < 4; k++) perms[k] = *p ? *p++ : '-';
                    if (*p++ == ' ' && parse_hex(&p, &off) && off == 0 && b > a && perms[0] == 'r') {
                        *lo_out = a; *hi_out = b;
                        return 1;
                    }
                }
            }
        }
        pos = end + 1;
    }
    return 0;
}

/* Instruction cache coherency helper (clean D-cache to PoU, invalidate I-cache to PoU) */
static void sync_icache(u64 addr, u64 len)
{
    for (u64 p = addr & ~63UL; p < addr + len; p += 64) {
        __asm__ volatile("dc cvau, %0" : : "r"(p) : "memory");
    }
    __asm__ volatile("dsb ish" : : : "memory");
    for (u64 p = addr & ~63UL; p < addr + len; p += 64) {
        __asm__ volatile("ic ivau, %0" : : "r"(p) : "memory");
    }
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

typedef void *(*pfn_dlsym)(void *, const char *);
typedef void *(*pfn_dlopen)(const char *, int);
typedef void  (*pfn_hui_init)(u64);
typedef void  (*pfn_hui_shutdown)(void);

__attribute__((constructor)) static void hui_ctl_main(void)
{
    i64 fd = sys_open(RESULT_PATH, F_NEW, 0644);
    if (fd < 0) return;
    out_fd = (int)fd;

#ifdef ACTION_INSTALL
    puts_("hui_ctl 1 A1M2_400 INSTALL (RAM-only)\n");
#else
    puts_("hui_ctl 1 A1M2_400 PUTBACK (RAM-only)\n");
#endif

    read_maps();
    u64 lo = 0, hi = 0;
    if (!find_appfw(&lo, &hi) || (hi - lo) < A1M2_APPFW_CAVE_END) {
        puts_("!! appFw.so not found or mapping too short; nothing is written\n");
        goto finish;
    }
    puts_("appFw.so base="); puthex64(lo); puts_(" end="); puthex64(hi); puts_("\n");

    const volatile u32 *h = (const volatile u32 *)(lo + A1M2_APPFW_PROCESS_INPUT_EVENT);
    const volatile u32 *g = (const volatile u32 *)(lo + A1M2_APPFW_GET_ISO_SENSITIVITY);
    const volatile u8  *c = (const volatile u8  *)(lo + A1M2_APPFW_CAVE_START);

    int guard_tail_ok = (h[1] == A1M2_APPFW_HOOK_GUARD_W1 &&
                         h[2] == A1M2_APPFW_HOOK_GUARD_W2 &&
                         h[3] == A1M2_APPFW_HOOK_GUARD_W3 &&
                         g[0] == A1M2_APPFW_GET_ISO_GUARD_W0 &&
                         g[1] == A1M2_APPFW_GET_ISO_GUARD_W1 &&
                         g[2] == A1M2_APPFW_GET_ISO_GUARD_W2 &&
                         g[3] == A1M2_APPFW_GET_ISO_GUARD_W3);
    int is_stock   = guard_tail_ok && (h[0] == A1M2_APPFW_HOOK_GUARD_W0);
    int is_patched = guard_tail_ok && (h[0] == A1M2_APPFW_HOOK_BRANCH_TO_CAVE);

    if (!is_stock && !is_patched) {
        puts_("!! guard bytes do not match A1 II 4.00 stock or HUI target; nothing is written\n");
        goto finish;
    }

    pfn_dlsym fn_dlsym = (pfn_dlsym)(lo + A1M2_APPFW_DLSYM_PLT);

#ifdef ACTION_INSTALL
    if (is_patched) {
        puts_("NOTHING TO DO: HUI hook is already installed\n");
        goto finish;
    }
    if (!mem_is_zero(c, HUI_CAVE_TRAMPOLINE_SIZE)) {
        puts_("!! cave 0x4d0d8b0 is not all zeros; nothing is written\n");
        goto finish;
    }

    /* Load resident overlay library into RAM (RTLD_NODELETE keeps it alive after libJit dlclose) */
    void *handler = fn_dlsym(0, "hui_a1m2_on_input_event");
    if (!handler) {
        pfn_dlopen fn_dlopen = (pfn_dlopen)fn_dlsym(0, "dlopen");
        if (!fn_dlopen) {
            puts_("!! dlsym(dlopen) failed; nothing is written\n");
            goto finish;
        }
        void *h_ov = fn_dlopen(OVERLAY_PATH, RTLD_NOW | RTLD_GLOBAL | RTLD_NODELETE);
        if (!h_ov) {
            puts_("!! dlopen(" OVERLAY_PATH ") failed; nothing is written\n");
            goto finish;
        }
        handler = fn_dlsym(h_ov, "hui_a1m2_on_input_event");
        pfn_hui_init fn_init = (pfn_hui_init)fn_dlsym(h_ov, "hui_a1m2_init");
        if (fn_init) fn_init(lo);
    }
    if (!handler) {
        puts_("!! hui_a1m2_on_input_event not resolved; nothing is written\n");
        goto finish;
    }
    puts_("handler="); puthex64((u64)handler); puts_("\n");

    /* Build cave payload with embedded 64-bit handler pointer */
    u8 cave_buf[HUI_CAVE_TRAMPOLINE_SIZE];
    for (u32 i = 0; i < HUI_CAVE_TRAMPOLINE_SIZE; i++) cave_buf[i] = HUI_CAVE_TRAMPOLINE[i];
    u64 hptr = (u64)handler;
    for (u32 i = 0; i < 8; i++) cave_buf[HUI_CAVE_HANDLER_SLOT_OFF + i] = (u8)(hptr >> (8 * i));

    u32 branch_word = A1M2_APPFW_HOOK_BRANCH_TO_CAVE;
    u8 branch_bytes[4] = { (u8)branch_word, (u8)(branch_word >> 8), (u8)(branch_word >> 16), (u8)(branch_word >> 24) };

    i64 pm = sys_open("/proc/self/mem", F_RDWR, 0);
    if (pm < 0) {
        puts_("!! /proc/self/mem open failed; nothing is written\n");
        goto finish;
    }

    /* Step 1: Write cave trampoline FIRST */
    if (!patch_bytes((int)pm, lo + A1M2_APPFW_CAVE_START, cave_buf, HUI_CAVE_TRAMPOLINE_SIZE)) {
        puts_("!! cave write/readback failed; rolling back\n");
        u8 zeros[HUI_CAVE_TRAMPOLINE_SIZE];
        for (u32 i = 0; i < HUI_CAVE_TRAMPOLINE_SIZE; i++) zeros[i] = 0;
        int rb = patch_bytes((int)pm, lo + A1M2_APPFW_CAVE_START, zeros, HUI_CAVE_TRAMPOLINE_SIZE);
        puts_(rb ? "NOT DONE: cave rolled back cleanly\n" : "!! UNDO INCOMPLETE: cold boot camera\n");
        sys_close((int)pm);
        goto finish;
    }

    /* Step 2: Patch hook branch at 0x1d22164 SECOND */
    if (!patch_bytes((int)pm, lo + A1M2_APPFW_PROCESS_INPUT_EVENT, branch_bytes, 4)) {
        puts_("!! hook branch write/readback failed; rolling back\n");
        u32 stock_w = A1M2_APPFW_HOOK_STOCK_INSN;
        u8 stock_b[4] = { (u8)stock_w, (u8)(stock_w >> 8), (u8)(stock_w >> 16), (u8)(stock_w >> 24) };
        u8 zeros[HUI_CAVE_TRAMPOLINE_SIZE];
        for (u32 i = 0; i < HUI_CAVE_TRAMPOLINE_SIZE; i++) zeros[i] = 0;
        int rb1 = mem_eq((const volatile u8 *)(lo + A1M2_APPFW_PROCESS_INPUT_EVENT), stock_b, 4)
                  || patch_bytes((int)pm, lo + A1M2_APPFW_PROCESS_INPUT_EVENT, stock_b, 4);
        int rb2 = mem_is_zero((const volatile u8 *)(lo + A1M2_APPFW_CAVE_START), HUI_CAVE_TRAMPOLINE_SIZE)
                  || patch_bytes((int)pm, lo + A1M2_APPFW_CAVE_START, zeros, HUI_CAVE_TRAMPOLINE_SIZE);
        puts_((rb1 && rb2) ? "NOT DONE: hook and cave rolled back cleanly\n" : "!! UNDO INCOMPLETE: cold boot camera\n");
        sys_close((int)pm);
        goto finish;
    }

    sys_close((int)pm);
    puts_("DONE: HUI trampoline and process_input_event hook installed in RAM\n");

#else /* ACTION_PUTBACK */
    pfn_hui_shutdown fn_shut = (pfn_hui_shutdown)fn_dlsym(0, "hui_a1m2_shutdown");
    if (fn_shut) fn_shut();

    if (is_stock && mem_is_zero(c, HUI_CAVE_TRAMPOLINE_SIZE)) {
        puts_("NOTHING TO DO: appFw.so is already stock\n");
        goto finish;
    }

    i64 pm = sys_open("/proc/self/mem", F_RDWR, 0);
    if (pm < 0) {
        puts_("!! /proc/self/mem open failed; nothing is written\n");
        goto finish;
    }

    /* Step 1: Restore stock `sub sp, sp, #0x480` at 0x1d22164 FIRST */
    u32 stock_w = A1M2_APPFW_HOOK_STOCK_INSN;
    u8 stock_b[4] = { (u8)stock_w, (u8)(stock_w >> 8), (u8)(stock_w >> 16), (u8)(stock_w >> 24) };
    if (!patch_bytes((int)pm, lo + A1M2_APPFW_PROCESS_INPUT_EVENT, stock_b, 4)) {
        puts_("!! UNDO INCOMPLETE: could not restore 0x1d22164; cold boot camera\n");
        sys_close((int)pm);
        goto finish;
    }

    /* Step 2: Zero the 120-byte cave at 0x4d0d8b0 SECOND */
    u8 zeros[HUI_CAVE_TRAMPOLINE_SIZE];
    for (u32 i = 0; i < HUI_CAVE_TRAMPOLINE_SIZE; i++) zeros[i] = 0;
    if (!patch_bytes((int)pm, lo + A1M2_APPFW_CAVE_START, zeros, HUI_CAVE_TRAMPOLINE_SIZE)) {
        puts_("!! UNDO INCOMPLETE: 0x1d22164 restored but cave could not be zeroed\n");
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
