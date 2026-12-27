#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
/* Load Newlib's endian macros once, even when lwIP arch.h came first. */
#ifndef BYTE_ORDER
#undef LITTLE_ENDIAN
#undef BIG_ENDIAN
#include <machine/endian.h>
#endif
uint32_t IpRandom(void);
#define LWIP_RAND() IpRandom()
#define LWIP_PLATFORM_ASSERT(msg) do { \
    printf("lwIP assertion failed at %s line %d: %s\n", __FILE__, __LINE__, msg); \
    __builtin_trap(); \
} while (0)

/* Newlib defines ssize_t but can hide SSIZE_MAX in freestanding builds. */
#include <limits.h>
#include <unistd.h>
#ifndef SSIZE_MAX
#define SSIZE_MAX INT64_MAX
#endif
