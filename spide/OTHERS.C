/* The same figures from other kernels: MiNT and MultiTOS, FreeMiNT, MagiC. SpriNT's come from KERNEL.C.
 * U:\PROC has a file for each process, NAME.PID, as large as its memory. From MiNT an Fcntl() on it gives the address of the
 * kernel's record of that process, whose beginning is the same since MiNT 1.08; TaskMan for these systems reads them the same way.
 * MagiC has no such record: the parent is in the basepage, and who has used the processor is only known if MCPU.PRG (it comes
 * with MShell) is there to count.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "TASKMAN.H"
#include <folder.h>
#include <tos.h>
#include <ctype.h>

long gemdos_call(int number, const char *kinds, ...);

enum { MOST_KNOWN = 160, F_PROCADDR = 0x5001, F_BASEADDR = 0x5002 };

typedef struct
{
    short pid, seen;
    char name[16];
    long record, base;                          /* 0: the kernel does not tell */
} KNOWN;

/* what MiNT has at the beginning of its record */
typedef struct
{
    long system_stack[2];
    short pid, parent;
    short other[6];
    short priority, queue;                      /* 0 runs, 1 ready, 2 waits, 3 reads, 4 zombie, 5 resident, 6 stopped, 7 select */
    long more;
    unsigned long sys, user;                    /* thousandths of a second */
} RECORD;

/* MCPU.PRG's cookie: MShell's src/cmds/mcpu.h has it */
typedef struct
{
    long base;
    short pid, reserved;
    unsigned long ticks, last;
} COUNTED;

typedef struct
{
    long magic;
    short version, slots, hz, reserved;
    unsigned long all, idle;
    long *running, *ready;
    COUNTED slot[1];
} COUNTER;

static KNOWN *known;
static int nknown;
static LISTED *list;
static int nlist, most_list;
static unsigned long now_ticks;
static long ram, magic, all_ticks, idle_ticks;
static COUNTER *counter;

/* ---- in supervisor mode ---- */

static long cookie(long id)
{
    long *c = *(long **)0x5a0;
    for (; c && c[0]; c += 2)
    {
        if (c[0] == id)
        {
            return c[1] ? c[1] : 1;
        }
    }
    return 0;
}

static long look_first(void)
{
    COUNTER *c = (COUNTER *)cookie(0x4d435055);                 /* MCPU */
    magic = cookie(0x4d616758);                                 /* MagX */
    counter = magic && c && !((long)c & 1) && c->magic == 0x4d435055 && c->version == 0x100 ? c : NULL;
    ram = *(long *)0x42e / 1024;
    if (*(long *)0x5a8 == 0x1357bd13 && *(long *)0x5a4 > 0x1000000)
    {
        ram += (*(long *)0x5a4 - 0x1000000) / 1024;
    }
    return 0;
}

/* all at one time: nobody else runs meanwhile */
static long look(void)
{
    int i, k;
    now_ticks = *(unsigned long *)0x4ba;
    if (counter)
    {
        all_ticks = counter->all;
        idle_ticks = counter->idle;
    }
    for (i = 0; i < nlist; i++)
    {
        LISTED *l = &list[i];
        const KNOWN *w = &known[l->reserved[0]];
        const RECORD *r = (const RECORD *)w->record;
        if (r)
        {
            if (r->pid != l->pid)               /* it has gone, and that memory is somebody else's */
            {
                l->pid = -1;
                continue;
            }
            l->parent = r->parent > 0 ? r->parent : 0;
            l->nice = -r->priority;
            l->state = "RRSDZSTS"[r->queue & 7];
            l->user = r->user / 5;
            l->sys = r->sys / 5;
        }
        else if (magic && w->base > 0x800 && !(w->base & 1) && *(short *)(w->base + 0x28) == l->pid)
        {
            long p = *(long *)(w->base + 0x24);
            l->parent = p > 0x800 && !(p & 1) ? *(short *)(p + 0x28) : 0;
        }
        for (k = 0; counter && k < counter->slots; k++)
        {
            const COUNTED *c = &counter->slot[k];
            if (c->base == w->base && c->pid == l->pid && w->base)
            {
                l->user = c->ticks;
            }
        }
    }
    return 0;
}

/* ---- */

int is_magic(void)
{
    return magic != 0;
}

/* no idea who has used the processor */
int no_times(void)
{
    return magic && !counter;
}

/* where the kernel has it: asked only once for each */
static int known_as(int pid, const char *name, const char *file)
{
    char path[60];
    KNOWN *w = NULL;
    long h;
    int i;
    for (i = 0; i < nknown; i++)
    {
        if (known[i].pid == pid)
        {
            w = &known[i];
        }
    }
    if (!w)
    {
        if (nknown == MOST_KNOWN)
        {
            return -1;
        }
        w = &known[nknown++];
        w->pid = pid;
        *w->name = 0;
    }
    if (strcmp(w->name, name) || !(w->record || magic))
    {
        strcpy(w->name, name);
        w->record = w->base = 0;
        sprintf(path, "U:\\PROC\\%.40s", file);
        h = Fopen(path, 0);
        if (h >= 0)
        {
            if (gemdos_call(0x104, "wlw", (int)h, (long)&w->record, F_PROCADDR) < 0 || (w->record & 1))
            {
                w->record = 0;
            }
            if (gemdos_call(0x104, "wlw", (int)h, (long)&w->base, F_BASEADDR) < 0)
            {
                w->base = 0;
            }
            Fclose((int)h);
        }
    }
    w->seen = 1;
    return (int)(w - known);
}

static void forget(void)
{
    int i, k;
    for (i = k = 0; i < nknown; i++)
    {
        if (known[i].seen)
        {
            known[k] = known[i];
            known[k++].seen = 0;
        }
    }
    nknown = k;
}

/* all processes that there are now, and how many ticks have gone by. -1: this system has none to show */
int others_listed(const LISTED **to, long *ticks, long *idle)
{
    static unsigned long before, idle_before;
    FILEINFO *v = NULL;
    int i, k, n;
    if (!known)
    {
        known = calloc(MOST_KNOWN, sizeof(KNOWN));
        if (!known)
        {
            return -1;
        }
        Supexec(look_first);
    }
    n = folder_read("U:\\PROC\\*.*", &v);
    if (n <= 0)
    {
        free(v);
        return -1;
    }
    if (n > most_list)
    {
        LISTED *p = realloc(list, (n + 8) * sizeof(LISTED));
        if (!p)
        {
            free(v);
            return -1;
        }
        list = p;
        most_list = n + 8;
    }
    forget();
    nlist = 0;
    for (i = 0; i < n; i++)
    {
        const char *dot = strrchr(v[i].name, '.');
        char name[16];
        LISTED *l = &list[nlist];
        if (!dot || dot == v[i].name || !isdigit(dot[1]))
        {
            continue;
        }
        sprintf(name, "%.*s", (int)(dot - v[i].name > 15 ? 15 : dot - v[i].name), v[i].name);
        memset(l, 0, sizeof *l);
        l->pid = l->tgid = atoi(dot + 1);
        k = known_as(l->pid, name, v[i].name);
        if (k < 0)
        {
            continue;
        }
        strcpy(l->name, name);
        l->mem = v[i].size;
        l->state = '-';
        l->cpu = -1;
        l->reserved[0] = k;
        nlist++;
    }
    free(v);
    Supexec(look);
    for (i = k = 0; i < nlist; i++)
    {
        if (list[i].pid >= 0)
        {
            list[i].reserved[0] = 0;
            list[k++] = list[i];
        }
        else
        {
            *known[list[i].reserved[0]].name = 0;               /* to be asked again */
        }
    }
    nlist = k;
    if (counter)
    {
        *ticks = all_ticks - before;
        *idle = idle_ticks - idle_before;
        before = all_ticks;
        idle_before = idle_ticks;
    }
    else
    {
        *ticks = now_ticks - before;
        *idle = -1;                             /* what is left */
        before = now_ticks;
    }
    *to = list;
    return nlist;
}

/* KB: the largest free block of each kind of memory counts as free */
void others_memory(long *all, long *left)
{
    long st = (long)Mxalloc(-1, 0), tt = (long)Mxalloc(-1, 1);
    *all = ram;
    *left = (st > 0 ? st / 1024 : 0) + (tt > 0 ? tt / 1024 : 0);
}
