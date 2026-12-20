/*
 * libapi19 (x86) - funkcje libc z Androida 5.0 (API 21), ktorych brakuje w Androidzie 4.4 (API 19).
 * JRE 8 dla x86 z PojavLaunchera jest zbudowane pod API 21, wiec potrzebuje tych symboli.
 * Czyste C, bez STL. Wszystko co mozna robi przez syscall() z libc.
 *
 * Kompilacja: patrz build-x86.sh. Licencja: public domain / CC0.
 */
typedef unsigned int  size_t;
typedef int           ssize_t;
typedef long long     off64_t;
typedef unsigned long long u64;
typedef unsigned int  u32;
typedef unsigned char u8;

#define NULL ((void *)0)
#define EXPORT __attribute__((visibility("default")))

#define EINVAL   22
#define ENOSYS   38
#define EILSEQ   84

/* z libc Androida (istnieja w KitKat) */
extern int  *__errno(void);
extern long  syscall(long number, ...);
extern int   ioctl(int fd, int request, ...);
extern void *readdir(void *dirp);
extern int   readdir_r(void *dirp, void *entry, void **result);
extern void *fopen(const char *path, const char *mode);
extern int   fclose(void *fp);
extern char *fgets(char *s, int n, void *fp);
extern void *bsd_signal(int signum, void *handler);

static int fail(int e) { *__errno() = e; return -1; }

/* ---- numery syscalli i386 ---- */
#define SYS_mmap2       192
#define SYS_stat64      195
#define SYS_lstat64     196
#define SYS_fstat64     197
#define SYS_gettid      224
#define SYS_sendfile64  239

/* ---- stat64 / mmap64 / readdir64 (LFS, w KitKat nie sa eksportowane) ----
 * Uklad struct stat64 w bionic x86 == struktura jadra i386 stat64. */
EXPORT int stat64(const char *path, void *buf)  { return (int)syscall(SYS_stat64, path, buf); }
EXPORT int lstat64(const char *path, void *buf) { return (int)syscall(SYS_lstat64, path, buf); }
EXPORT int fstat64(int fd, void *buf)           { return (int)syscall(SYS_fstat64, fd, buf); }

EXPORT void *mmap64(void *addr, size_t len, int prot, int flags, int fd, off64_t off) {
    if (off & 4095) { fail(EINVAL); return (void *)-1; }
    return (void *)syscall(SYS_mmap2, addr, len, prot, flags, fd, (long)(off >> 12));
}

/* dirent w bionic == linux_dirent64, wiec readdir64 == readdir */
EXPORT void *readdir64(void *dirp)                             { return readdir(dirp); }
EXPORT int   readdir64_r(void *dirp, void *entry, void **res)  { return readdir_r(dirp, entry, res); }

/* uklad struct statvfs64 rozni sie miedzy wersjami - zwracamy blad (Java zwroci 0 dla getTotalSpace itp.) */
EXPORT int statvfs64(const char *path, void *buf) { (void)path; (void)buf; return fail(ENOSYS); }

EXPORT ssize_t sendfile64(int out_fd, int in_fd, off64_t *offset, size_t count) {
    return (ssize_t)syscall(SYS_sendfile64, out_fd, in_fd, offset, count);
}

EXPORT int gettid(void) { return (int)syscall(SYS_gettid); }

/* ---- sigset (sigset_t w LP32 to unsigned long, sygnaly 1..32) ---- */
typedef unsigned long sigset_t_;
EXPORT int sigemptyset(sigset_t_ *s) { if (!s) return fail(EINVAL); *s = 0; return 0; }
EXPORT int sigfillset(sigset_t_ *s)  { if (!s) return fail(EINVAL); *s = ~0UL; return 0; }
EXPORT int sigaddset(sigset_t_ *s, int sig) {
    if (!s || sig < 1 || sig > 32) return fail(EINVAL);
    *s |= 1UL << (sig - 1); return 0;
}
EXPORT int sigdelset(sigset_t_ *s, int sig) {
    if (!s || sig < 1 || sig > 32) return fail(EINVAL);
    *s &= ~(1UL << (sig - 1)); return 0;
}
EXPORT int sigismember(const sigset_t_ *s, int sig) {
    if (!s || sig < 1 || sig > 32) return fail(EINVAL);
    return (int)((*s >> (sig - 1)) & 1UL);
}
EXPORT void *signal(int signum, void *handler) { return bsd_signal(signum, handler); }
EXPORT int __libc_current_sigrtmin(void) { return 32; }
EXPORT int __libc_current_sigrtmax(void) { return 64; }

/* ---- termios (struct termios w bionic == jadro) ---- */
#define TCGETS 0x5401
#define TCSETS 0x5402
EXPORT int tcgetattr(int fd, void *t) { return ioctl(fd, TCGETS, t); }
EXPORT int tcsetattr(int fd, int opt, const void *t) {
    if (opt < 0 || opt > 2) return fail(EINVAL);
    return ioctl(fd, TCSETS + opt, t);
}

/* ---- rozne ---- */
EXPORT char *stpcpy(char *dst, const char *src) {
    while ((*dst = *src) != '\0') { dst++; src++; }
    return dst;
}

EXPORT int __isnanf(float x) { return x != x; }
EXPORT size_t __ctype_get_mb_cur_max(void) { return 4; }

/* pthread_condattr_t to long: bit 0 = shared, bit 1 = zegar (0 REALTIME, 1 MONOTONIC) - jak w KitKat */
EXPORT int pthread_condattr_getclock(const long *attr, int *clock) {
    *clock = (int)((*attr & 2) >> 1); return 0;
}
EXPORT int pthread_condattr_setclock(long *attr, int clock) {
    if (clock != 0 && clock != 1) return EINVAL;
    *attr = (*attr & ~2L) | ((long)clock << 1); return 0;
}

/* ---- cmsg ---- */
struct cmsghdr_ { size_t cmsg_len; int cmsg_level; int cmsg_type; };
struct msghdr_  { void *msg_name; u32 msg_namelen; void *msg_iov; size_t msg_iovlen;
                  void *msg_control; size_t msg_controllen; int msg_flags; };
EXPORT struct cmsghdr_ *__cmsg_nxthdr(struct msghdr_ *mh, struct cmsghdr_ *cm) {
    struct cmsghdr_ *next;
    if (cm->cmsg_len < sizeof(struct cmsghdr_)) return NULL;
    next = (struct cmsghdr_ *)((char *)cm + ((cm->cmsg_len + 3u) & ~3u));
    if ((char *)(next + 1) > (char *)mh->msg_control + mh->msg_controllen) return NULL;
    if ((char *)next + ((next->cmsg_len + 3u) & ~3u) > (char *)mh->msg_control + mh->msg_controllen) return NULL;
    return next;
}

/* ---- mntent ---- */
struct mntent_ { char *mnt_fsname; char *mnt_dir; char *mnt_type; char *mnt_opts; int mnt_freq; int mnt_passno; };

EXPORT void *setmntent(const char *path, const char *mode) { return fopen(path, mode); }
EXPORT int endmntent(void *fp) { if (fp) fclose(fp); return 1; }

static int is_sp(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static int parse_int(char **p) {
    int v = 0, neg = 0;
    while (is_sp(**p)) (*p)++;
    if (**p == '-') { neg = 1; (*p)++; }
    while (**p >= '0' && **p <= '9') { v = v * 10 + (**p - '0'); (*p)++; }
    return neg ? -v : v;
}

EXPORT struct mntent_ *getmntent_r(void *fp, struct mntent_ *e, char *buf, int len) {
    e->mnt_fsname = e->mnt_dir = e->mnt_type = e->mnt_opts = NULL;
    e->mnt_freq = e->mnt_passno = 0;
    while (fgets(buf, len, fp) != NULL) {
        char *p = buf, *tok[4];
        int i;
        for (i = 0; i < 4; i++) {
            while (is_sp(*p)) p++;
            if (*p == '\0') break;
            tok[i] = p;
            while (*p && !is_sp(*p)) p++;
            if (*p) *p++ = '\0';
        }
        if (i < 4) continue;
        e->mnt_fsname = tok[0]; e->mnt_dir = tok[1]; e->mnt_type = tok[2]; e->mnt_opts = tok[3];
        e->mnt_freq = parse_int(&p);
        e->mnt_passno = parse_int(&p);
        return e;
    }
    return NULL;
}

/* ---- UTF-8 <-> char32_t (uzywane tylko przez libtinyiconv) ---- */
typedef struct { u8 seq[4]; u8 res[4]; } mbstate_;
static mbstate_ g_mb;

EXPORT size_t c32rtomb(char *s, u32 c, mbstate_ *ps) {
    (void)ps;
    if (s == NULL) return 1;
    if (c < 0x80)        { s[0] = (char)c; return 1; }
    if (c < 0x800)       { s[0] = (char)(0xC0 | (c >> 6));  s[1] = (char)(0x80 | (c & 0x3F)); return 2; }
    if (c >= 0xD800 && c <= 0xDFFF) { fail(EILSEQ); return (size_t)-1; }
    if (c < 0x10000)     { s[0] = (char)(0xE0 | (c >> 12)); s[1] = (char)(0x80 | ((c >> 6) & 0x3F));
                           s[2] = (char)(0x80 | (c & 0x3F)); return 3; }
    if (c < 0x110000)    { s[0] = (char)(0xF0 | (c >> 18)); s[1] = (char)(0x80 | ((c >> 12) & 0x3F));
                           s[2] = (char)(0x80 | ((c >> 6) & 0x3F)); s[3] = (char)(0x80 | (c & 0x3F)); return 4; }
    fail(EILSEQ); return (size_t)-1;
}

EXPORT size_t mbrtoc32(u32 *pc, const char *s, size_t n, mbstate_ *ps) {
    size_t used = 0;
    int have, need, i;
    u32 c;
    if (ps == NULL) ps = &g_mb;
    if (s == NULL) { ps->res[0] = 0; return 0; }
    have = ps->res[0];
    while (used < n) {
        u8 b = (u8)s[used++];
        ps->seq[have++] = b;
        need = (ps->seq[0] < 0x80) ? 1 : (ps->seq[0] >= 0xF0 && ps->seq[0] < 0xF8) ? 4 :
               (ps->seq[0] >= 0xE0) ? 3 : (ps->seq[0] >= 0xC2 && ps->seq[0] < 0xE0) ? 2 : 0;
        if (need == 0 || (have > 1 && (b & 0xC0) != 0x80)) { ps->res[0] = 0; fail(EILSEQ); return (size_t)-1; }
        if (have == need) {
            c = (need == 1) ? ps->seq[0] : (need == 2) ? (ps->seq[0] & 0x1F) :
                (need == 3) ? (ps->seq[0] & 0x0F) : (ps->seq[0] & 0x07);
            for (i = 1; i < need; i++) c = (c << 6) | (ps->seq[i] & 0x3F);
            ps->res[0] = 0;
            if (pc) *pc = c;
            return c == 0 ? 0 : used;
        }
    }
    ps->res[0] = (u8)have;
    return (size_t)-2;
}
