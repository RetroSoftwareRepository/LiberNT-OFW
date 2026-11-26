#ifndef LIBERNT_OFW_RUNTIME_H
#define LIBERNT_OFW_RUNTIME_H

#include <stdint.h>
#include <stddef.h>

#define ALIGN_UP(x, a)   (((x) + ((a) - 1)) & ~((uintptr_t)(a) - 1))
#define ALIGN_DOWN(x, a) ((x) & ~((uintptr_t)(a) - 1))
#define ARRAY_SIZE(a)    (sizeof(a) / sizeof((a)[0]))

static inline uint16_t bswap16(uint16_t v) { return (uint16_t)((v >> 8) | (v << 8)); }
static inline uint32_t bswap32(uint32_t v) {
    return ((v & 0xff000000u) >> 24) | ((v & 0x00ff0000u) >> 8) |
           ((v & 0x0000ff00u) << 8)  | ((v & 0x000000ffu) << 24);
}

/* PowerPC OF is typically big-endian; MMIO helpers use eieio/sync. */
static inline void eieio(void) { __asm__ volatile("eieio" ::: "memory"); }
static inline void sync(void)  { __asm__ volatile("sync" ::: "memory"); }
static inline void isync(void) { __asm__ volatile("isync" ::: "memory"); }

static inline uint8_t mmio_read8(volatile void *addr) {
    uint8_t v = *(volatile uint8_t *)addr;
    eieio();
    return v;
}
static inline void mmio_write8(volatile void *addr, uint8_t v) {
    *(volatile uint8_t *)addr = v;
    eieio();
}
static inline uint16_t mmio_read16(volatile void *addr) {
    uint16_t v = *(volatile uint16_t *)addr;
    eieio();
    return v;
}
static inline void mmio_write16(volatile void *addr, uint16_t v) {
    *(volatile uint16_t *)addr = v;
    eieio();
}
static inline uint32_t mmio_read32(volatile void *addr) {
    uint32_t v = *(volatile uint32_t *)addr;
    eieio();
    return v;
}
static inline void mmio_write32(volatile void *addr, uint32_t v) {
    *(volatile uint32_t *)addr = v;
    eieio();
}

static inline uint32_t mmio_read32_le(volatile void *addr) {
    return bswap32(mmio_read32(addr));
}
static inline void mmio_write32_le(volatile void *addr, uint32_t v) {
    mmio_write32(addr, bswap32(v));
}

void *memset(void *dst, int c, size_t n);
void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
int strcasecmp(const char *a, const char *b);
char *strcpy(char *dst, const char *src);
char *strncpy(char *dst, const char *src, size_t n);
char *strchr(const char *s, int c);
char *strstr(const char *haystack, const char *needle);

void kprintf(const char *fmt, ...);
void panic(const char *fmt, ...);

#endif /* LIBERNT_OFW_RUNTIME_H */
