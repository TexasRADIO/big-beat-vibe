/* SPDX-License-Identifier: GPL-3.0-only */
/* the string routines the instrument uses; the VIBE FM SDK supplies them (there is no C library) */
#ifndef BBV_STRING_H
#define BBV_STRING_H
#include <stddef.h>
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
int strcmp(const char *a, const char *b);
size_t strlen(const char *s);
#endif
