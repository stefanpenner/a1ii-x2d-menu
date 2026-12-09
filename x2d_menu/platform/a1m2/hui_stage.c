/*
 * hui_stage.c — Freestanding RAM-only Chunk Stager for A1 II (ILCE-1M2, fw 4.00)
 *
 * Writes ONE verified chunk of libHuiOverlay.so to /tmp_wbshd/libHuiOverlay.so.staging
 * on the camera's RAM disk, verifies every byte by read-back, and logs DONE to
 * /tmp_wbshd/readcheck_result.txt.
 *
 * SAFETY (AGENTS.md):
 *   - RAM disk ONLY (/tmp_wbshd/libHuiOverlay.so.staging and /tmp_wbshd/readcheck_result.txt).
 *   - ZERO flash writes, ZERO /proc/self/mem writes, ZERO dlsym calls, ZERO external imports.
 *   - Never overwrites an existing /tmp_wbshd/readcheck_result.txt (O_CREAT | O_EXCL).
 */
#include STAGE_CHUNK_HDR

typedef unsigned char  u8;
typedef unsigned int   u32;
typedef unsigned long  u64;
typedef long           i64;

#define RESULT_PATH  "/tmp_wbshd/readcheck_result.txt"
#define STAGING_PATH "/tmp_wbshd/libHuiOverlay.so.staging"

/* AArch64 Linux syscall numbers (asm-generic/unistd.h) */
#define NR_openat   56
#define NR_close    57
#define NR_write    64
#define NR_pread64  67
#define NR_pwrite64 68

#define AT_FDCWD (-100)
#define F_RDWR   2
#define F_NEW    (1 | 0x40 | 0x80)           /* O_WRONLY | O_CREAT | O_EXCL */
#define F_CREATE (2 | 0x40 | 0x200)          /* O_RDWR | O_CREAT | O_TRUNC */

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

static i64 sys_open(const char *p, int fl, int mode)           { return sc(NR_openat, AT_FDCWD, (i64)p, fl, mode); }
static i64 sys_write(int fd, const void *b, u64 n)             { return sc(NR_write, fd, (i64)b, (i64)n, 0); }
static i64 sys_pread64(int fd, void *b, u64 n, u64 off)        { return sc(NR_pread64, fd, (i64)b, (i64)n, (i64)off); }
static i64 sys_pwrite64(int fd, const void *b, u64 n, u64 off) { return sc(NR_pwrite64, fd, (i64)b, (i64)n, (i64)off); }
static i64 sys_close(int fd)                                   { return sc(NR_close, fd, 0, 0, 0); }

static int out_fd = -1;
static u64 slen(const char *s) { u64 n = 0; while (s[n]) n++; return n; }
static void puts_(const char *s)
{
    if (out_fd < 0) return;
    const u8 *p = (const u8 *)s;
    u64 n = slen(s);
    while (n) {
        i64 w = sys_write(out_fd, p, n);
        if (w <= 0) { out_fd = -1; return; }
        p += w; n -= (u64)w;
    }
}
static void putdec(i64 v)
{
    char t[24]; int i = 23, neg = v < 0; u64 u = neg ? (u64)(-v) : (u64)v;
    t[i] = 0;
    do { t[--i] = (char)('0' + (u % 10)); u /= 10; } while (u);
    if (neg) t[--i] = '-';
    puts_(t + i);
}

static u8 verify_buf[4096];

__attribute__((constructor)) static void hui_stage_main(void)
{
    i64 rfd = sys_open(RESULT_PATH, F_NEW, 0644);
    if (rfd < 0) return;
    out_fd = (int)rfd;

    puts_("hui_stage 1 A1M2_400 chunk "); putdec(STAGE_CHUNK_IDX);
    puts_("/"); putdec(STAGE_CHUNK_TOTAL);
    puts_(" off="); putdec((i64)STAGE_CHUNK_OFF);
    puts_(" len="); putdec((i64)STAGE_CHUNK_LEN); puts_("\n");

    int fl = (STAGE_CHUNK_IDX == 0) ? F_CREATE : F_RDWR;
    i64 fd = sys_open(STAGING_PATH, fl, 0644);
    if (fd < 0) {
        puts_("!! open staging file failed rc="); putdec(fd); puts_("\n== done\n");
        sys_close(out_fd); out_fd = -1;
        return;
    }

    u64 written = 0;
    while (written < STAGE_CHUNK_LEN) {
        i64 w = sys_pwrite64((int)fd, STAGE_CHUNK_DATA + written,
                             STAGE_CHUNK_LEN - written, STAGE_CHUNK_OFF + written);
        if (w <= 0) {
            puts_("!! pwrite64 failed rc="); putdec(w); puts_("\n== done\n");
            sys_close((int)fd); sys_close(out_fd); out_fd = -1;
            return;
        }
        written += (u64)w;
    }

    /* Read-back verification in 4 KiB blocks */
    u64 checked = 0;
    while (checked < STAGE_CHUNK_LEN) {
        u64 want = STAGE_CHUNK_LEN - checked;
        if (want > sizeof(verify_buf)) want = sizeof(verify_buf);
        i64 r = sys_pread64((int)fd, verify_buf, want, STAGE_CHUNK_OFF + checked);
        if (r != (i64)want) {
            puts_("!! pread64 read-back short rc="); putdec(r); puts_("\n== done\n");
            sys_close((int)fd); sys_close(out_fd); out_fd = -1;
            return;
        }
        for (u64 i = 0; i < want; i++) {
            if (verify_buf[i] != STAGE_CHUNK_DATA[checked + i]) {
                puts_("!! read-back mismatch at "); putdec((i64)(checked + i)); puts_("\n== done\n");
                sys_close((int)fd); sys_close(out_fd); out_fd = -1;
                return;
            }
        }
        checked += want;
    }

    sys_close((int)fd);
    puts_("DONE: staged chunk "); putdec(STAGE_CHUNK_IDX);
    puts_("/"); putdec(STAGE_CHUNK_TOTAL);
    puts_(" ("); putdec((i64)STAGE_CHUNK_LEN); puts_(" bytes verified)\n");
    puts_("== done\n");
    sys_close(out_fd);
    out_fd = -1;
}
