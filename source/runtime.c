#include "runtime.h"
#include "ofw.h"
#include <stdarg.h>

void *memset(void *dst, int c, size_t n) {
    unsigned char *p = dst;
    while (n--) *p++ = (unsigned char)c;
    return dst;
}

void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (n--) *d++ = *s++;
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else if (d > s) {
        d += n; s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *pa = a, *pb = b;
    for (size_t i = 0; i < n; i++) {
        if (pa[i] != pb[i]) return (int)pa[i] - (int)pb[i];
    }
    return 0;
}

size_t strlen(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i] || !a[i]) return (unsigned char)a[i] - (unsigned char)b[i];
    }
    return 0;
}

static int tolower_i(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

int strcasecmp(const char *a, const char *b) {
    while (*a && tolower_i(*a) == tolower_i(*b)) { a++; b++; }
    return tolower_i((unsigned char)*a) - tolower_i((unsigned char)*b);
}

char *strcpy(char *dst, const char *src) {
    char *d = dst;
    while ((*d++ = *src++)) {}
    return dst;
}

char *strncpy(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; i < n && src[i]; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = 0;
    return dst;
}

char *strchr(const char *s, int c) {
    while (*s) {
        if (*s == (char)c) return (char *)s;
        s++;
    }
    return (c == 0) ? (char *)s : NULL;
}

char *strstr(const char *haystack, const char *needle) {
    if (!*needle) return (char *)haystack;
    for (; *haystack; haystack++) {
        const char *h = haystack, *n = needle;
        while (*h && *n && *h == *n) { h++; n++; }
        if (!*n) return (char *)haystack;
    }
    return NULL;
}

static void putc_ofw(char c) {
    ofw_ihandle_t out = ofw_stdout();
    if (out) ofw_write(out, &c, 1);
}

static void puts_ofw(const char *s) {
    while (*s) {
        if (*s == '\n') putc_ofw('\r');
        putc_ofw(*s++);
    }
}

static void put_hex(unsigned long v, int width) {
    char buf[17];
    const char *hex = "0123456789abcdef";
    for (int i = 15; i >= 0; i--) { buf[i] = hex[v & 0xf]; v >>= 4; }
    buf[16] = 0;
    puts_ofw(buf + (16 - width));
}

static void put_dec(unsigned long v) {
    char buf[21];
    int i = 20;
    buf[i] = 0;
    if (v == 0) { puts_ofw("0"); return; }
    while (v && i > 0) { buf[--i] = '0' + (v % 10); v /= 10; }
    puts_ofw(buf + i);
}

static void kvprintf(const char *fmt, va_list ap) {
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            if (*fmt == '\n') putc_ofw('\r');
            putc_ofw(*fmt);
            continue;
        }
        fmt++;
        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); fmt++; }
        switch (*fmt) {
        case 's': { const char *s = va_arg(ap, const char *); puts_ofw(s ? s : "(null)"); break; }
        case 'c': putc_ofw((char)va_arg(ap, int)); break;
        case 'd': case 'i': {
            int v = va_arg(ap, int);
            if (v < 0) { putc_ofw('-'); put_dec((unsigned long)(-v)); }
            else put_dec((unsigned long)v);
            break;
        }
        case 'u': put_dec(va_arg(ap, unsigned int)); break;
        case 'x': case 'p': put_hex(va_arg(ap, unsigned long), width ? width : 1); break;
        case '%': putc_ofw('%'); break;
        case '0':
            break;
        default: putc_ofw('%'); putc_ofw(*fmt); break;
        }
    }
}

void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    kvprintf(fmt, ap);
    va_end(ap);
}

void panic(const char *fmt, ...) {
    va_list ap;
    puts_ofw("\nPANIC: ");
    va_start(ap, fmt);
    kvprintf(fmt, ap);
    va_end(ap);
    puts_ofw("\n");
    for (;;) { __asm__ volatile(""); }
}
