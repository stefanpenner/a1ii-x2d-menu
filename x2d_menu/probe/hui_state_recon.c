/*
 * hui_state_recon.c — Strictly READ-ONLY Live Camera State Recon Probe (A1 II fw 4.00)
 *
 * SAFETY (AGENTS.md):
 *   - RAM-only USB service mode ONLY (loaded via libJiritsu.so dlopen, then dlclosed).
 *   - Writes ONLY ONE file: /tmp_wbshd/readcheck_result.txt (O_WRONLY|O_CREAT|O_EXCL).
 *   - ZERO memory writes to appFw.so, libObj.so, coprocessor, /dev/mem, or flash.
 *   - ZERO calls to any setter, lock helper, Backup_write*, format tool, mount, or reboot.
 *   - Calls ONLY 5-instruction pure address-arithmetic model_data accessors
 *     (adrp/add/add/add/ret — verified word-for-word before calling) and reads their
 *     live uint32_t words inside appFw.so's mapped BSS range.
 *
 * Purpose:
 *   Confirm live enum encodings on physical A1 II 4.00 hardware (battery, WB mode/temp/shift,
 *   ISO primary/alt/movie, Creative Look, LCD brightness, MR mode, movie format, system mode)
 *   and verify all 8 zero-Backup_write live setter prologues before enabling live writes.
 */
#include "hui_body_addrs.h"

typedef unsigned char  u8;
typedef unsigned int   u32;
typedef int            i32;
typedef unsigned long  u64;
typedef long           i64;

#define RESULT_PATH "/tmp_wbshd/readcheck_result.txt"
#define TOTAL_CAP   (64 * 1024)
#define MAPS_CAP    (256 * 1024)

#define NR_openat   56
#define NR_close    57
#define NR_read     63
#define NR_write    64

#define AT_FDCWD (-100)
#define F_RDONLY 0
#define F_NEW    (1 | 0x40 | 0x80) /* O_WRONLY | O_CREAT | O_EXCL */

#define ARM64_RET_INSN 0xD65F03C0U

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
    int k = 0, started = 0;
    buf[k++] = '0'; buf[k++] = 'x';
    for (int sh = 60; sh >= 0; sh -= 4) {
        u8 d = (u8)((v >> sh) & 0xFU);
        if (d || started || sh == 0) { buf[k++] = hx[d]; started = 1; }
    }
    put(buf, (u64)k);
}

static void puthex32(u32 v)
{
    static const char hx[] = "0123456789abcdef";
    char buf[10];
    buf[0] = '0'; buf[1] = 'x';
    for (int i = 0; i < 8; i++) buf[2 + i] = hx[(v >> (28 - 4 * i)) & 0xFU];
    put(buf, 10);
}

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

static int find_appfw(u64 *lo_out, u64 *hi_out, u64 *data_hi_out)
{
    u64 pos = 0;
    int found_text = 0;
    u64 lo = 0, hi = 0, dhi = 0;
    while (pos < maps_len) {
        u64 end = pos;
        while (end < maps_len && maps_buf[end] != '\n') end++;
        const char *line = maps_buf + pos;
        u64 n = end - pos;
        const char *p = line;
        u64 a = 0, b = 0, off = 1;
        char perms[5] = { 0 };
        if (parse_hex(&p, &a) && *p++ == '-' && parse_hex(&p, &b) && *p++ == ' ') {
            for (int k = 0; k < 4; k++) perms[k] = *p ? *p++ : '-';
            if (*p++ == ' ' && parse_hex(&p, &off) && b > a) {
                if (!found_text && off == 0 && perms[0] == 'r' && ends_with(line, n, "/appFw.so")) {
                    lo = a; hi = b; dhi = b; found_text = 1;
                } else if (found_text && a >= lo && a <= lo + 0x09400000UL && perms[0] == 'r') {
                    if (b > dhi) dhi = b;
                }
            }
        }
        pos = end + 1;
    }
    if (!found_text) return 0;
    *lo_out = lo;
    *hi_out = hi;
    *data_hi_out = dhi;
    return 1;
}

typedef const volatile u32 *(*acc_fn_t)(void);
#include "hui_body_recon_tables.h"

__attribute__((constructor)) static void hui_state_recon_main(void)
{
    i64 fd = sys_open(RESULT_PATH, F_NEW, 0644);
    if (fd < 0) return;
    out_fd = (int)fd;

    puts_("hui_state_recon 1 " HUI_BODY_TAG_STR " READ-ONLY\n");
    read_maps();

    u64 app_lo = 0, app_hi = 0, app_dhi = 0;
    if (!find_appfw(&app_lo, &app_hi, &app_dhi) || (app_hi - app_lo) < HUI_BODY_APPFW_CAVE_END) {
        puts_("!! appFw.so mapping not found or too short\n");
        puts_("== verdict: NOT READY\n== done\n");
        sys_close(out_fd);
        out_fd = -1;
        return;
    }

    puts_("appFw_text="); puthex64(app_lo); puts_("-"); puthex64(app_hi);
    puts_(" data_hi="); puthex64(app_dhi); puts_("\n");

    const volatile u32 *h = (const volatile u32 *)(app_lo + HUI_BODY_APPFW_PROCESS_INPUT_EVENT);
    int hook_ok = ((h[0] == HUI_BODY_APPFW_HOOK_GUARD_W0 || h[0] == HUI_BODY_APPFW_HOOK_BRANCH_TO_CAVE) &&
                   h[1] == HUI_BODY_APPFW_HOOK_GUARD_W1 &&
                   h[2] == HUI_BODY_APPFW_HOOK_GUARD_W2 &&
                   h[3] == HUI_BODY_APPFW_HOOK_GUARD_W3);
    puts_("hook_guard="); puts_(hook_ok ? "OK\n" : "MISMATCH\n");

    u32 acc_ok_cnt = 0;
    u32 acc_total = (u32)(sizeof(ACCS) / sizeof(ACCS[0]));
    u64 md_lo = HUI_BODY_APPFW_MODEL_DATA_BASE & ~0xFFFUL;
    u64 md_hi = HUI_BODY_APPFW_MODEL_DATA_BASE + 0x160000UL;
    puts_("== live model_data accessors (5-insn pure read-only)\n");
    for (u32 i = 0; i < acc_total; i++) {
        const acc_spec_t *a = &ACCS[i];
        const volatile u32 *ins = (const volatile u32 *)(app_lo + a->va);
        int ok = (ins[0] == a->w0 && ins[1] == a->w1 && ins[2] == a->w2 &&
                  ins[3] == a->w3 && ins[4] == ARM64_RET_INSN);
        puts_("  "); puts_(a->name); puts_(" ");
        if (!ok) {
            puts_("GUARD_MISMATCH "); puthex32(ins[0]); puts_(" "); puthex32(ins[1]); puts_("\n");
            continue;
        }
        acc_ok_cnt++;
        acc_fn_t fn = (acc_fn_t)(app_lo + a->va);
        const volatile u32 *ptr = fn();
        u64 pva = (u64)ptr;
        puts_("off="); puthex64(pva >= app_lo ? (pva - app_lo) : 0);
        if (pva < app_lo + md_lo || pva + (u64)a->nwords * 4UL > app_lo + md_hi ||
            pva + (u64)a->nwords * 4UL > app_dhi || (pva & 3UL) != 0) {
            puts_(" OUT_OF_RANGE\n");
            continue;
        }
        puts_(" dec0="); putdec((i64)(i32)ptr[0]);
        puts_(" words=");
        for (u32 k = 0; k < a->nwords; k++) {
            if (k) puts_(",");
            puthex32(ptr[k]);
        }
        puts_("\n");
    }

    u32 set_ok_cnt = 0;
    u32 set_total = (u32)(sizeof(SETS) / sizeof(SETS[0]));
    puts_("== live setter prologues (checked only, NEVER called)\n");
    for (u32 i = 0; i < set_total; i++) {
        const set_spec_t *s = &SETS[i];
        const volatile u32 *ins = (const volatile u32 *)(app_lo + s->va);
        int ok = (ins[0] == s->w0 && ins[1] == s->w1);
        if (ok) set_ok_cnt++;
        puts_("  "); puts_(s->name); puts_(ok ? " OK\n" : " MISMATCH\n");
    }

    puts_("summary accessors="); putdec((i64)acc_ok_cnt); puts_("/"); putdec((i64)acc_total);
    puts_(" setters="); putdec((i64)set_ok_cnt); puts_("/"); putdec((i64)set_total); puts_("\n");
    if (hook_ok && acc_ok_cnt == acc_total && set_ok_cnt == set_total) {
        puts_("== verdict: READY\n");
    } else {
        puts_("== verdict: NOT READY\n");
    }
    puts_("== done\n");
    sys_close(out_fd);
    out_fd = -1;
}
