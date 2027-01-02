/*
 * kernmem.h - how much memory there is, from SpriNT's U:\KERN\MEMINFO.  In KB: a long ends at 2 GB
 *
 * Copyright (c) 2027 Francis C Bullen.  SPDX-License-Identifier: MIT (see LICENSE)
 *
 * SpriNTtoMac has two kinds: what 32-bit programs share (MemTotal, MemFree), and what 64-bit ones may take of the
 * Mac's beside it (NativeTotal, NativeFree).  Everywhere else there is one, and the last two are 0.
 */
#ifndef KERNMEM_H
#define KERNMEM_H
#include <mint/osbind.h>
#include <stdlib.h>
#include <string.h>

typedef struct { unsigned long all, left, all64, left64; } KERNMEM;

static unsigned long km_word(const char *b, const char *word)
{
    const char *p = strstr(b, word);

    return p ? strtoul(p + strlen(word), 0, 10) : 0;
}

/* 0: this kernel has no such file */
static int kern_mem(KERNMEM *m)
{
    char b[512];
    long h = Fopen("U:\\KERN\\MEMINFO", 0), n;

    m->all = m->left = m->all64 = m->left64 = 0;
    if (h < 0)
        return 0;
    n = Fread((short)h, sizeof b - 1, b);
    Fclose((short)h);
    if (n <= 0)
        return 0;
    b[n] = 0;
    m->all = km_word(b, "MemTotal:");
    m->left = km_word(b, "MemFree:");
    m->all64 = km_word(b, "NativeTotal:");
    m->left64 = km_word(b, "NativeFree:");
    return m->all > 0;
}
#endif
