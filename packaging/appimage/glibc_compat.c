#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>

extern long real_strtol(const char *, char **, int) __asm__("strtol");
extern unsigned long real_strtoul(const char *, char **, int) __asm__("strtoul");
extern long long real_strtoll(const char *, char **, int) __asm__("strtoll");
extern unsigned long long real_strtoull(const char *, char **, int) __asm__("strtoull");
extern intmax_t real_strtoimax(const char *, char **, int) __asm__("strtoimax");
extern uintmax_t real_strtoumax(const char *, char **, int) __asm__("strtoumax");
extern int real_vsscanf(const char *, const char *, va_list) __asm__("__isoc99_vsscanf");
extern int real_vfscanf(void *, const char *, va_list) __asm__("__isoc99_vfscanf");

long __isoc23_strtol(const char *s, char **e, int b) { return real_strtol(s, e, b); }
unsigned long __isoc23_strtoul(const char *s, char **e, int b) { return real_strtoul(s, e, b); }
long long __isoc23_strtoll(const char *s, char **e, int b) { return real_strtoll(s, e, b); }
unsigned long long __isoc23_strtoull(const char *s, char **e, int b) { return real_strtoull(s, e, b); }
intmax_t __isoc23_strtoimax(const char *s, char **e, int b) { return real_strtoimax(s, e, b); }
uintmax_t __isoc23_strtoumax(const char *s, char **e, int b) { return real_strtoumax(s, e, b); }

int __isoc23_vsscanf(const char *s, const char *fmt, va_list ap) {
    return real_vsscanf(s, fmt, ap);
}

int __isoc23_sscanf(const char *s, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = real_vsscanf(s, fmt, ap);
    va_end(ap);
    return r;
}

int __isoc23_vfscanf(void *fp, const char *fmt, va_list ap) {
    return real_vfscanf(fp, fmt, ap);
}

int __isoc23_fscanf(void *fp, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = real_vfscanf(fp, fmt, ap);
    va_end(ap);
    return r;
}

void arc4random_buf(void *buf, size_t n) {
    uint8_t *p = (uint8_t *)buf;
    while (n > 0) {
        size_t chunk = n > 256 ? 256 : n;
        if (getentropy(p, chunk) != 0) break;
        p += chunk;
        n -= chunk;
    }
}

uint32_t arc4random(void) {
    uint32_t v = 0;
    arc4random_buf(&v, sizeof(v));
    return v;
}

void __attribute__((constructor(101))) _ZSt21ios_base_library_initv(void) {
    static int done = 0;
    static unsigned long long io_init[8];
    if (__atomic_exchange_n(&done, 1, __ATOMIC_ACQ_REL)) return;
    typedef void (*fn_t)(void);
    fn_t next_fn = (fn_t)dlsym(RTLD_NEXT, "_ZSt21ios_base_library_initv");
    if (next_fn && next_fn != &_ZSt21ios_base_library_initv) {
        next_fn();
        return;
    }
    typedef void (*ctor_t)(void *);
    ctor_t ctor = (ctor_t)dlsym(RTLD_DEFAULT, "_ZNSt8ios_base4InitC1Ev");
    if (ctor) ctor(io_init);
}

void _ZNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEE15_M_replace_coldEPcmPKcmm(
    void *self, char *p, size_t len1, const char *s, size_t len2, size_t how_much) {
    (void)self;
    if (len2 && len2 <= len1) memmove(p, s, len2);
    if (how_much && len1 != len2) memmove(p + len2, p + len1, how_much);
    if (len2 > len1) {
        if (s + len2 <= p + len1) {
            memmove(p, s, len2);
        } else if (s >= p + len1) {
            size_t poff = (size_t)(s - p) + (len2 - len1);
            memcpy(p, p + poff, len2);
        } else {
            size_t nleft = (size_t)((p + len1) - s);
            memmove(p, s, nleft);
            memcpy(p + nleft, p + len2, len2 - nleft);
        }
    }
}
