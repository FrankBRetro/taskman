/* What the kernel tells: SpriNT has it as texts below U:\KERN, so nothing has to be read out of its memory.
 *   U:\KERN\CPUS          "cpu0 user system idle", a line for each processor, in ticks of 5 ms
 *   U:\KERN\MEMINFO       "MemTotal: 1062912 kB", "MemFree:  ..."; with native programs "NativeTotal:", "NativeFree:"
 *   U:\KERN\LOADAVG       "0.12 0.30 0.21 1/23 45"
 *   U:\KERN\23\IO         SpriNTtoMac: "Cpu: ARM64", "Read: 12 kB" and so on, a line each
 *   U:\KERN\23\STAT       as in Linux: pid (name) state parent ... user system ... nice ... memory
 * and spr_list() gives all processes and their threads in one go. Kernels from before it was there have the texts only, without threads.
 * What other kernels tell comes from OTHERS.C.
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "TASKMAN.H"
#include <folder.h>
#include <tos.h>
#include <ctype.h>

long gemdos_call(int number, const char *kinds, ...);          /* kinds: a letter for each argument, w or l */

PROC *procs;
int nprocs, ncpus = 1, at, samples, no_kernel;
CPU cpus[MOST_CPU];
short past_mem[PAST], past_nat[PAST];
long mem_all, mem_free, nat_all, nat_free;
char load_average[40];
short all_user, all_sys;

/* the four classes of SpriNT; for another kernel the nice level is only a number: has_classes().
 * The program in front gets the second one from the AES */
const LEVEL level[LEVELS] = { { -20, "Real time" }, { -5, "Display" }, { 0, "Normal" }, { 20, "Low" } };

char processor[100], figures[5][2][24];
int nfigures;

static int room, is_sprint;

static void note_cpu(CPU *c, unsigned long user, unsigned long sys, unsigned long all);

/* a small text; 0: there is none */
static int text_of(const char *path, char *b, int size)
{
    int h = (int)Fopen(path, 0);
    long n;
    if (h < 0)
    {
        return 0;
    }
    n = Fread(h, size - 1, b);
    Fclose(h);
    b[n > 0 ? n : 0] = 0;
    return n > 0;
}

static unsigned long number(char **s)
{
    unsigned long v = 0;
    while (**s == ' ' || **s == '\t')
    {
        ++*s;
    }
    if (**s == '-')
    {
        ++*s;
        return -number(s);
    }
    while (isdigit(**s))
    {
        v = v * 10 + *(*s)++ - '0';
    }
    return v;
}

PROC *proc_of(int pid)
{
    int i;
    for (i = 0; i < nprocs; i++)
    {
        if (procs[i].pid == pid)
        {
            return &procs[i];
        }
    }
    return NULL;
}

PROC *process_of(PROC *p)
{
    PROC *q = p && p->owner ? proc_of(p->owner) : NULL;
    return q ? q : p;
}

/* the kernel, the AES and what belongs to them */
int is_system(const PROC *p)
{
    static const char *const names[] = { "AESSYS", "AESMT", "AES41", "AES", "XAAES", "ALERT", "SPRINT", "MINT", "INIT", NULL };
    int i;
    if (!p->pid)
    {
        return 1;
    }
    for (i = 0; names[i]; i++)
    {
        if (!stricmp(p->name, names[i]))
        {
            return 1;
        }
    }
    return 0;
}

long run_time(const PROC *p)
{
    return (p->user + p->sys) / 200;
}

/* ---- the priority ---- */

int level_of(int nice)
{
    return nice <= -20 ? 0 : nice < 0 ? 1 : nice < 20 ? 2 : 3;
}

/* Prenice() returns the priority, which is not below -20: errors are */
static int add_nice(int pid, int by)
{
    return !by || Prenice(pid, by) >= -20;
}

enum { MOST = 250 };

/* all processes and threads that there are now; free() it. -1: the kernel does not have that */
static int listed(LISTED **to)
{
    LISTED *v = *to = malloc(MOST * sizeof(LISTED));
    long n = v ? gemdos_call(0x1fe, "wlw", 1, (long)v, MOST) : -1;
    return n < 0 ? -1 : n > MOST ? MOST : (int)n;
}

/* is this SpriNT? */
int has_classes(void)
{
    static int known = -1;
    if (known < 0)
    {
        known = gemdos_call(0x1fe, "wlw", 1, 0L, 0) >= 0;
    }
    return known;
}

/* Prenice() is for one thread, so each of a process gets it */
int set_nice(const PROC *p, int nice)
{
    LISTED *v = NULL;
    int i, n = p->owner ? 0 : listed(&v);
    int found = 0, ok = 1;
    for (i = 0; i < n; i++)
    {
        if (v[i].tgid == p->pid)
        {
            found = 1;
            ok &= add_nice(v[i].pid, nice - v[i].nice);
        }
    }
    free(v);
    return found ? ok : add_nice(p->pid, nice - p->nice);
}

/* ---- the processors ---- how many ticks have gone by since the last time */

static void note_cpu(CPU *c, unsigned long user, unsigned long sys, unsigned long all)
{
    c->now_user = user * 1000 / all;
    c->now_sys = sys * 1000 / all;
    if (!c->past_user)
    {
        c->past_user = calloc(2 * PAST, sizeof(short));
        if (!c->past_user)
        {
            return;
        }
        c->past_sys = c->past_user + PAST;
    }
    c->past_user[at] = c->now_user;
    c->past_sys[at] = c->now_sys;
}

static long read_cpus(void)
{
    static char b[1600];
    char *s = b;
    int i;
    long ticks = 0;
    unsigned long user = 0, sys = 0, all = 0;
    if (!text_of("U:\\KERN\\CPUS", b, sizeof b))
    {
        no_kernel = 1;
        return 0;
    }
    no_kernel = 0;
    is_sprint = 1;
    for (i = 0; i < MOST_CPU && !strncmp(s, "cpu", 3); i++)
    {
        CPU *c = &cpus[i];
        unsigned long u, y, d, du, dy, di, sum;
        s += strcspn(s, " ");
        u = number(&s);
        y = number(&s);
        d = number(&s);
        s += strcspn(s, "\n");
        s += *s != 0;
        du = u - c->user;
        dy = y - c->sys;
        di = d - c->idle;
        c->user = u;
        c->sys = y;
        c->idle = d;
        sum = du + dy + di;
        if (!samples || !sum)
        {
            sum = 1;
            du = dy = 0;
        }
        user += du;
        sys += dy;
        all += sum;
        ticks = !i ? sum : ticks;
        note_cpu(c, du, dy, sum);
        if (!c->past_user)
        {
            break;
        }
    }
    ncpus = i > 0 ? i : 1;
    all_user = all ? user * 1000 / all : 0;
    all_sys = all ? sys * 1000 / all : 0;
    return ticks;
}

/* ---- the processes ---- */

static PROC *more(void)
{
    if (nprocs == room)
    {
        PROC *p = realloc(procs, (room + 32) * sizeof(PROC));
        if (!p)
        {
            return NULL;
        }
        procs = p;
        room += 32;
    }
    memset(&procs[nprocs], 0, sizeof(PROC));
    procs[nprocs].is_new = 1;
    return &procs[nprocs++];
}

/* 23 (NAME) S 1 pgrp session 0 -1 0 0 0 0 0 user sys chuser chsys priority nice 1 0 start memory pages */
static void one(int pid, long ticks)
{
    char path[40], b[400], name[20], *s, *e;
    PROC *p;
    int i;
    unsigned long spent;
    sprintf(path, "U:\\KERN\\%d\\STAT", pid);
    if (!text_of(path, b, sizeof b) || (s = strchr(b, '(')) == NULL || (e = strrchr(b, ')')) == NULL)
    {
        return;
    }
    *e = 0;
    sprintf(name, "%.19s", s + 1);
    p = proc_of(pid);
    if (p && strcmp(p->name, name))             /* the number has been given to another one */
    {
        memset(p, 0, sizeof *p);
        p->is_new = 1;
    }
    p = p ? p : more();
    if (!p)
    {
        return;
    }
    strcpy(p->name, name);
    p->pid = pid;
    p->seen = 1;
    p->threads = 1;
    p->cpu = -1;
    s = e + 1;
    s += strspn(s + 1, " ") + 1;
    p->state = *s;
    s += *s != 0;
    p->parent = number(&s);
    for (i = 0; i < 9; i++)
    {
        number(&s);
    }
    p->user = number(&s);
    p->sys = number(&s);
    for (i = 0; i < 3; i++)
    {
        number(&s);
    }
    p->nice = (short)number(&s);
    for (i = 0; i < 3; i++)
    {
        number(&s);
    }
    p->mem = number(&s);
    spent = p->user + p->sys;
    p->load = p->is_new || ticks <= 0 || spent < p->before ? 0 : (spent - p->before) * 1000 / ticks;
    p->load = p->load > 1000 ? 1000 : p->load;
    p->before = spent;
    p->is_new = 0;
}

/* a process or a thread of the list */
static void one_listed(const LISTED *l, long ticks)
{
    PROC *p = proc_of(l->pid);
    unsigned long spent = l->user + l->sys;
    char name[16];
    sprintf(name, "%.15s", l->name);
    if (p && (strcmp(p->name, name) || p->owner != (l->tgid == l->pid ? 0 : l->tgid)))
    {
        memset(p, 0, sizeof *p);
        p->is_new = 1;
    }
    p = p ? p : more();
    if (!p)
    {
        return;
    }
    strcpy(p->name, name);
    p->pid = l->pid;
    p->owner = l->tgid == l->pid ? 0 : l->tgid;
    p->parent = p->owner ? p->owner : l->parent;
    p->seen = 1;
    p->threads = 1;
    p->state = l->state;
    p->cpu = l->cpu;
    p->user = l->user;
    p->sys = l->sys;
    p->nice = l->nice;
    p->mem = l->mem;
    p->load = p->is_new || ticks <= 0 || spent < p->before ? 0 : (spent - p->before) * 1000 / ticks;
    p->load = p->load > 1000 ? 1000 : p->load;
    p->before = spent;
    p->is_new = 0;
}

/* what a process has used is what all of its threads have used */
static void add_threads(void)
{
    int i;
    for (i = 0; i < nprocs; i++)
    {
        PROC *p = &procs[i], *q = p->owner && p->seen ? proc_of(p->owner) : NULL;
        if (q && q->seen)
        {
            q->threads++;
            q->user += p->user;
            q->sys += p->sys;
            q->load += p->load;
            q->state = q->state != 'R' && p->state == 'R' ? 'R' : q->state;
        }
    }
}

static void none_seen(void)
{
    int i;
    for (i = 0; i < nprocs; i++)
    {
        procs[i].seen = 0;
    }
}

static void drop_unseen(void)
{
    int i, k;
    for (i = k = 0; i < nprocs; i++)
    {
        if (procs[i].seen)
        {
            if (i != k)
            {
                procs[k] = procs[i];
            }
            k++;
        }
    }
    nprocs = k;
}

/* MiNT, MagiC: the processor's share is what all of them have used together */
static int read_others(void)
{
    const LISTED *v;
    long ticks, idle;
    unsigned long user = 0, sys = 0;
    int i, n = others_listed(&v, &ticks, &idle);
    if (n < 0)
    {
        return 0;
    }
    ticks = ticks > 0 ? ticks : 1;
    none_seen();
    for (i = 0; i < n; i++)
    {
        const PROC *p = proc_of(v[i].pid);
        if (p && v[i].pid && !strcmp(p->name, v[i].name) && v[i].user >= p->user && v[i].sys >= p->sys)
        {
            user += v[i].user - p->user;
            sys += v[i].sys - p->sys;
        }
        one_listed(&v[i], ticks);
    }
    drop_unseen();
    if (idle >= 0)                              /* the kernel's part is what is neither theirs nor idle */
    {
        sys = ticks - idle > (long)user ? ticks - idle - user : 0;
    }
    if (!samples || user + sys > ticks)
    {
        user = !samples ? 0 : user > ticks ? ticks : user;
        sys = !samples ? 0 : ticks - user;
    }
    ncpus = 1;
    note_cpu(&cpus[0], user, sys, ticks);
    all_user = cpus[0].now_user;
    all_sys = cpus[0].now_sys;
    others_memory(&mem_all, &mem_free);
    return 1;
}

static void read_procs(long ticks)
{
    LISTED *all;
    int i, n = listed(&all);
    none_seen();
    if (n >= 0)
    {
        for (i = 0; i < n; i++)
        {
            one_listed(&all[i], ticks);
        }
        add_threads();
    }
    else
    {
        FILEINFO *v = NULL;
        n = folder_read("U:\\KERN\\*.*", &v);
        for (i = 0; i < n; i++)
        {
            if (isdigit(*v[i].name))
            {
                one(atoi(v[i].name), ticks);
            }
        }
        free(v);
    }
    free(all);
    drop_unseen();
}

/* ---- what they read and write ---- */

static long after(const char *b, const char *word)
{
    char *s = strstr(b, word);
    if (!s)
    {
        return 0;
    }
    s += strlen(word);
    return number(&s);
}

static void words_after(const char *b, const char *word, char *to, int size)
{
    char *s = strstr(b, word);
    int n = 0;
    if (s)
    {
        for (s += strlen(word); *s == ' ' || *s == '\t'; s++)
        {
        }
        while (s[n] && s[n] != '\n' && s[n] != '\r' && n < size - 1)
        {
            to[n] = s[n];
            n++;
        }
    }
    to[n] = 0;
}

static void read_io(void)
{
    char path[40], b[500];
    int i;
    for (i = 0; i < nprocs; i++)
    {
        PROC *p = &procs[i];
        if (p->owner || (*p->kind && !want_io && (!nat_all || *p->kind == '6')))        /* the processor stays the same; a native one's memory does not */
        {
            continue;
        }
        sprintf(path, "U:\\KERN\\%d\\IO", p->pid);
        if (!is_sprint || !text_of(path, b, sizeof b))
        {
            strcpy(p->kind, "-");
            strcpy(p->waits, "-");
            continue;
        }
        words_after(b, "Cpu:", p->kind, sizeof p->kind);
        words_after(b, "Waits:", p->waits, sizeof p->waits);
        p->rd = after(b, "Read:");
        p->wr = after(b, "Written:");
        p->in = after(b, "NetIn:");
        p->out = after(b, "NetOut:");
        p->files = (short)after(b, "Files:");
        p->own = after(b, "Native:");
        p->mine = after(b, "Mem:");
    }
}

/* ---- the page about performance ---- */

static void figure(const char *what, const char *much)
{
    if (nfigures < 5)
    {
        strcpy(figures[nfigures][0], what);
        sprintf(figures[nfigures++][1], "%.23s", much);
    }
}

/* "12 KB/s", of what all programs have read or so; the sum goes down when one of them ends */
static void rate(const char *what, unsigned long now, unsigned long *before, long ticks)
{
    char b[24];
    long v = *before && now > *before ? (long)((now - *before) * 200 / ticks) : 0;
    sprintf(b, v > 9999 ? "%ld MB/s" : "%ld KB/s", v > 9999 ? v / 1024 : v);
    *before = now;
    figure(what, b);
}

static void read_figures(long ticks)
{
    static unsigned long switches, files, net;
    unsigned long v, r = 0, w = 0, n = 0, o = 0;
    char b[600], t[24];
    int i;
    nfigures = 0;
    if (!is_sprint || ticks <= 0)
    {
        return;
    }
    if (text_of("U:\\KERN\\SCHED", b, sizeof b))
    {
        v = after(b, "switches:");
        sprintf(t, "%ld", switches ? (long)((v - switches) * 200 / ticks) : 0L);
        switches = v;
        figure("Switches/s", t);
    }
    if (text_of("U:\\KERN\\UPTIME", b, sizeof b))
    {
        v = atol(b);
        sprintf(t, "%ld:%02ld:%02ld", v / 3600, v / 60 % 60, v % 60);
        figure("Up", t);
    }
    sprintf(t, "%.4s", load_average);
    figure("Load", t);
    if (!want_io)
    {
        return;
    }
    for (i = 0; i < nprocs; i++)
    {
        if (!procs[i].owner)
        {
            r += procs[i].rd;
            w += procs[i].wr;
            n += procs[i].in;
            o += procs[i].out;
        }
    }
    if (r + w + n + o)                          /* this kernel counts that */
    {
        rate("Files", r + w, &files, ticks);
        rate("Network", n + o, &net, ticks);
    }
}

/* the processor by its own words, or by the Atari's cookie */
static long look_cpu(void)
{
    long *c = *(long **)0x5a0;
    for (; c && c[0]; c += 2)
    {
        if (c[0] == 0x5f435055)                 /* _CPU */
        {
            return c[1] & 0xffff;
        }
    }
    return 0;
}

/* "Intel(R) Core(TM) i5-9500T CPU @ 2.20GHz": the name without what lawyers and sellers have added */
static void plain_name(char *s)
{
    char *d = s, *p;
    for (p = s; *p; )
    {
        if (!strncmp(p, "(R)", 3))
        {
            p += 3;
        }
        else if (!strncmp(p, "(TM)", 4))
        {
            p += 4;
        }
        else if (!strncmp(p, " CPU", 4) && (p[4] == ' ' || !p[4]))
        {
            p += 4;
        }
        else if (!strncmp(p, " @ ", 3))
        {
            break;
        }
        else
        {
            *d++ = *p++;
        }
    }
    *d = 0;
}

static void read_processor(void)
{
    char b[700], name[60], flags[60];
    long v;
    if (text_of("U:\\KERN\\CPUINFO", b, sizeof b))
    {
        words_after(b, "model:", name, sizeof name);
        plain_name(name);
        v = after(b, "mhz:");
        if (v)
        {
            sprintf(processor, "%s\n%ld MHz, %ld bits", name, v, after(b, "bits:"));
        }
        else
        {
            sprintf(processor, "%s\n%ld bits", name, after(b, "bits:"));
        }
        words_after(b, "flags:", flags, sizeof flags);
        if (strstr(flags, "sse2"))
        {
            strcat(processor, strstr(flags, "avx") ? ", AVX" : ", SSE2");
        }
        return;
    }
    v = Supexec(look_cpu);
    sprintf(processor, v ? "680%02ld" : "68000", v);
}

/* ---- all of it ---- */

/* thousandths */
short part_of(long used, long all)
{
    used = all > 1000 ? used / (all / 1000) : 0;
    return used > 1000 ? 1000 : used;
}

void sample(void)
{
    char b[300];
    long ticks = read_cpus();
    if (!no_kernel)
    {
        read_procs(ticks);
        read_io();
    }
    else if (!is_sprint && read_others())
    {
        no_kernel = 0;
    }
    else
    {
        return;
    }
    if (text_of("U:\\KERN\\MEMINFO", b, sizeof b))
    {
        mem_all = after(b, "MemTotal:");
        mem_free = after(b, "MemFree:");
        nat_all = after(b, "NativeTotal:");
        nat_free = after(b, "NativeFree:");
    }
    past_mem[at] = part_of(mem_all - mem_free, mem_all);
    past_nat[at] = part_of(nat_all - nat_free, nat_all);
    if (text_of("U:\\KERN\\LOADAVG", b, sizeof b))
    {
        char *s = b;
        int i;
        for (i = 0; i < 3; i++)
        {
            s += strcspn(s, " ");
            s += *s == ' ';
        }
        s[s > b ? -1 : 0] = 0;
        sprintf(load_average, "%.39s", b);
    }
    if (!*processor)
    {
        read_processor();
    }
    read_figures(ticks);
    at = (at + 1) % PAST;
    samples += samples < PAST;
    watch_tick();
}
