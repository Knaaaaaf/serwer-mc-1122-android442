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

/* ======================================================================
 * dladdr - naprawa dla Androida 4.4: systemowy dladdr zwraca SCIEZKE WZGLEDNA (lub zawodzi), przez co HotSpot
 * (os::jvm_path / init_system_properties_values) nie wyznacza lokalizacji libjvm.so i konczy sie SIGSEGV pod adresem 0.
 * Tu: wolamy prawdziwy dladdr, a gdy sciezka jest wzgledna/brak - uzupelniamy ja z /proc/self/maps.
 * ====================================================================== */
extern void *dlopen(const char *name, int flags);
extern void *dlsym(void *handle, const char *symbol);
extern int   open(const char *path, int flags, ...);
extern int   read(int fd, void *buf, size_t n);
extern int   close(int fd);

typedef struct { const char *dli_fname; void *dli_fbase; const char *dli_sname; void *dli_saddr; } Dl_info_;
static char maps_buf[196608];     /* /proc/self/maps */
static char path_buf[1024];       /* wynik: zawsze absolutna sciezka */

static int hexv(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
static const char *parse_hex(const char *p, u64 *out) {
    u64 v = 0; int d;
    while ((d = hexv(*p)) >= 0) { v = (v << 4) | (u64)d; p++; }
    *out = v; return p;
}

/* Szuka mapowania zawierajacego addr. Zwraca 1 i wypelnia path_buf oraz *base (poczatek obrazu pliku). */
static int maps_lookup(u64 addr, u64 *base) {
    int fd = open("/proc/self/maps", 0 /* O_RDONLY */);
    int total = 0, n, found = 0;
    char *p, *end;
    if (fd < 0) return 0;
    while (total < (int)sizeof(maps_buf) - 1 && (n = read(fd, maps_buf + total, sizeof(maps_buf) - 1 - total)) > 0) total += n;
    close(fd);
    maps_buf[total] = 0;
    p = maps_buf; end = maps_buf + total;
    while (p < end && !found) {
        u64 lo, hi, off; const char *q = p;
        char *eol = p; while (eol < end && *eol != '\n') eol++;
        q = parse_hex(q, &lo); if (*q == '-') q++;
        q = parse_hex(q, &hi);
        if (addr >= lo && addr < hi) {
            int f, i = 0;
            while (*q == ' ') q++;
            while (*q && *q != ' ') q++;                 /* perms */
            while (*q == ' ') q++;
            q = parse_hex(q, &off);
            for (f = 0; f < 2; f++) { while (*q == ' ') q++; while (*q && *q != ' ' && q < eol) q++; }   /* dev, inode */
            while (*q == ' ') q++;
            if (*q == '/' && q < eol) {
                while (q < eol && i < (int)sizeof(path_buf) - 1) path_buf[i++] = *q++;
                path_buf[i] = 0; found = 1;
                /* poczatek obrazu: najnizsze mapowanie z ta sama sciezka (liczymy od poczatku pliku maps) */
                *base = lo - off;
                {
                    char *r = maps_buf;
                    while (r < p) {
                        char *e2 = r; u64 l2, h2; const char *z = r;
                        int k;
                        while (e2 < end && *e2 != '\n') e2++;
                        z = parse_hex(z, &l2); if (*z == '-') z++; z = parse_hex(z, &h2);
                        { const char *pp = z; u64 o2;
                          while (*pp == ' ') pp++; while (*pp && *pp != ' ') pp++; while (*pp == ' ') pp++;
                          pp = parse_hex(pp, &o2);
                          for (k = 0; k < 2; k++) { while (*pp == ' ') pp++; while (*pp && *pp != ' ' && pp < e2) pp++; }
                          while (*pp == ' ') pp++;
                          if (*pp == '/' && pp < e2) {
                              int j = 0, same = 1;
                              while (pp + j < e2 && path_buf[j]) { if (pp[j] != path_buf[j]) { same = 0; break; } j++; }
                              if (same && path_buf[j] == 0 && pp + j == e2 && o2 == 0) { *base = l2; break; }
                          }
                        }
                        r = e2 + 1;
                    }
                }
            }
        }
        p = eol + 1;
    }
    return found;
}

typedef int (*dladdr_fn)(const void *, Dl_info_ *);
static dladdr_fn sys_dladdr;

static int real_dladdr(const void *addr, Dl_info_ *info) {
    if (!sys_dladdr) {
        void *h = dlopen("libdl.so", 0);
        if (h) sys_dladdr = (dladdr_fn)dlsym(h, "dladdr");
    }
    return sys_dladdr ? sys_dladdr(addr, info) : 0;
}

EXPORT int dladdr(const void *addr, Dl_info_ *info) {
    int r = real_dladdr(addr, info);
    u64 base = 0;
    if (r && info->dli_fname && info->dli_fname[0] == '/') return r;      /* juz absolutna */
    if (maps_lookup((u64)(u32)addr, &base)) {
        info->dli_fname = path_buf;
        if (!r) { info->dli_fbase = (void *)(u32)base; info->dli_sname = NULL; info->dli_saddr = NULL; }
        return 1;
    }
    return r;
}

/* ======================================================================
 * Reporter awarii (diagnostyka): przy SIGSEGV/SIGBUS/SIGILL/SIGFPE/SIGABRT wypisuje na stderr
 * adres bledu, rejestry i slad stosu z nazwami bibliotek (przez dladdr). stderr trafia do konsoli aplikacji.
 * Instaluje sie sam przy zaladowaniu biblioteki; JVM pozniej podmienia wlasne handlery (SEGV/BUS/ILL/FPE).
 * ====================================================================== */
static int real_dladdr(const void *addr, Dl_info_ *info);
extern int write(int fd, const void *buf, size_t n);
extern int sigaction(int sig, const void *act, void *old);

struct sigaction_ { void *handler; unsigned long mask; int flags; void *restorer; };

static void w_str(const char *s) { size_t n = 0; while (s[n]) n++; write(2, s, n); }
static void w_hex(u32 v) {
    char b[11]; int i; b[0] = '0'; b[1] = 'x';
    for (i = 0; i < 8; i++) b[2 + i] = "0123456789abcdef"[(v >> (28 - 4 * i)) & 15];
    b[10] = 0; w_str(b);
}
static void w_sym(u32 addr) {
    Dl_info_ di;
    if (real_dladdr((void *)addr, &di) && di.dli_fname) {
        const char *f = di.dli_fname, *s = f; while (*s) s++; while (s > f && s[-1] != '/') s--;
        w_str(s); w_str("+"); w_hex(addr - (u32)di.dli_fbase);
        if (di.dli_sname) { w_str(" "); w_str(di.dli_sname); }
    } else w_str("?");
}

static volatile int crash_once;
static void crash_handler(int sig, void *info, void *uctx) {
    u32 *mc = (u32 *)((char *)uctx + 20);           /* uc_mcontext (i386) */
    u32 eip = mc[14], esp = mc[7], ebp = mc[6];
    u32 fault = ((u32 *)info)[3];                   /* si_addr */
    int i, shown = 0;
    struct sigaction_ dfl;
    if (crash_once++) return;
    w_str("\n[crash] SIGNAL "); w_hex((u32)sig); w_str(" adres bledu "); w_hex(fault);
    w_str("\n[crash] eip="); w_hex(eip); w_str(" "); w_sym(eip);
    w_str("\n[crash] esp="); w_hex(esp); w_str(" ebp="); w_hex(ebp);
    w_str(" eax="); w_hex(mc[11]); w_str(" ebx="); w_hex(mc[8]);
    w_str(" ecx="); w_hex(mc[10]); w_str(" edx="); w_hex(mc[9]);
    w_str(" esi="); w_hex(mc[5]); w_str(" edi="); w_hex(mc[4]);
    w_str("\n[crash] stos (adresy w bibliotekach):\n");
    for (i = 0; i < 1024 && shown < 28; i++) {
        u32 w = ((u32 *)esp)[i];
        Dl_info_ di;
        if (w > 0x1000 && real_dladdr((void *)w, &di) && di.dli_fname) {
            w_str("[crash]  sp+"); w_hex((u32)i * 4); w_str("  "); w_sym(w); w_str("\n"); shown++;
        }
    }
    w_str("[crash] koniec\n");
    dfl.handler = (void *)0; dfl.mask = 0; dfl.flags = 0; dfl.restorer = (void *)0;   /* SIG_DFL */
    sigaction(sig, &dfl, (void *)0);
}

__attribute__((constructor)) static void crash_reporter_init(void) {
    struct sigaction_ sa;
    static const int sigs[] = { 11, 7, 4, 8, 6 };
    int i;
    sa.handler = (void *)crash_handler; sa.mask = 0; sa.flags = 4 /* SA_SIGINFO */; sa.restorer = (void *)0;
    for (i = 0; i < 5; i++) sigaction(sigs[i], &sa, (void *)0);
}
