/* The port for scripts, "TASKMAN", with the commands of the other TaskMan. Figures are per cent with one decimal.
 *   CPU                  "total programs kernel"         SAMPLE: takes one now, then as CPU
 *   CPUS                 "total programs kernel", a line for each processor
 *   MEM                  "used% free all", in KB          TASKS: "pid name cpu;pid name cpu;..."
 *   THREADS name|pid     "number name state processor cpu priority", a line for each thread; the first is the process. processor: 0 if it waits
 *   TASKCPU name|pid     of all its processes; 10 if it does not run
 *   RATE [ms]            how long from one sample to the next
 *   WATCH name|pid       adds up from now on, for up to four programs
 *   WATCHINFO name       "samples average peak all memavg mempeak memall mempeakall"; UNWATCH: the same, and stops
 *   STOP pid, KILL pid
 * Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "TASKMAN.H"
#include <strex.h>
#include <tos.h>
#include <ctype.h>

enum { WATCHES = 4 };

typedef struct
{
    char name[20];
    long n, sum, peak, all, mem, mem_peak, used, used_peak;
} WATCH;

static WATCH watch[WATCHES];

static int matches(const PROC *p, const char *name)
{
    return isdigit(*name) ? p->pid == atoi(name) : !p->owner && !stricmp(p->name, name);
}

/* of all processes with that name; -1: there is none */
static long load_of(const char *name, long *kb)
{
    long v = -1;
    int i;
    *kb = 0;
    for (i = 0; i < nprocs; i++)
    {
        if (matches(&procs[i], name))
        {
            v = (v < 0 ? 0 : v) + procs[i].load;
            *kb += procs[i].mem / 1024;
        }
    }
    return v;
}

static int used(void)
{
    return past_mem[(at + PAST - 1) % PAST];
}

void watch_tick(void)
{
    int i;
    for (i = 0; i < WATCHES; i++)
    {
        WATCH *w = &watch[i];
        long v, kb, u = past_mem[(at + PAST - 1) % PAST];
        if (!*w->name)
        {
            continue;
        }
        v = load_of(w->name, &kb);
        v = v < 0 ? 0 : v;
        w->n++;
        w->sum += v;
        w->peak = v > w->peak ? v : w->peak;
        w->all += all_user + all_sys;
        w->mem += kb;
        w->mem_peak = kb > w->mem_peak ? kb : w->mem_peak;
        w->used += u;
        w->used_peak = u > w->used_peak ? u : w->used_peak;
    }
}

static WATCH *watch_of(const char *name)
{
    int i;
    for (i = 0; i < WATCHES; i++)
    {
        if (!stricmp(watch[i].name, name))
        {
            return &watch[i];
        }
    }
    return NULL;
}

static void three(int user, int sys, char *b)
{
    char x[12], y[12], z[12];
    sprintf(b, "%s %s %s", permille(user + sys, x), permille(user, y), permille(sys, z));
}

static long command(char *cmd, char *arg)
{
    static char b[8000];
    char x[12], y[12], z[12], u[12], v[12];
    WATCH *w;
    long n, kb;
    int i;
    *b = 0;
    if (!strcmp(cmd, "CPU") || !strcmp(cmd, "SAMPLE"))
    {
        if (*cmd == 'S')
        {
            take();
        }
        three(all_user, all_sys, b);
    }
    else if (!strcmp(cmd, "CPUS"))
    {
        for (i = 0; i < ncpus; i++)
        {
            strcat(b, i ? "\n" : "");
            three(cpus[i].now_user, cpus[i].now_sys, b + strlen(b));
        }
    }
    else if (!strcmp(cmd, "MEM"))
    {
        sprintf(b, "%s %ld %ld", permille(used(), x), mem_free, mem_all);
    }
    else if (!strcmp(cmd, "TASKS"))
    {
        char *o = b;
        for (i = 0; i < nprocs && o - b < sizeof b - 60; i++)
        {
            if (!procs[i].owner)
            {
                o += sprintf(o, "%s%d %s %s", o > b ? ";" : "", procs[i].pid, procs[i].name, permille(procs[i].load, x));
            }
        }
    }
    else if (!strcmp(cmd, "THREADS"))
    {
        char *o = b;
        int k;
        for (i = 0; i < nprocs; i++)
        {
            for (k = 0; matches(&procs[i], arg) && k < nprocs && o - b < sizeof b - 80; k++)
            {
                PROC *p = &procs[k];
                if (k == i || p->owner == procs[i].pid)
                {
                    o += sprintf(o, "%s%d %s %c %d %s %d", o > b ? "\n" : "", p->pid, p->name, p->state, p->cpu + 1, permille(p->load, x), p->nice);
                }
            }
        }
        if (o == b)
        {
            return strex_fail("It does not run.");
        }
    }
    else if (!strcmp(cmd, "TASKCPU"))
    {
        n = load_of(arg, &kb);
        if (n < 0)
        {
            return strex_fail("It does not run.");
        }
        permille((int)n, b);
    }
    else if (!strcmp(cmd, "RATE"))
    {
        if (*arg)
        {
            n = atol(arg);
            if (n < 100 || n > 20000)
            {
                return strex_fail("100 to 20000 thousandths of a second.");
            }
            set_interval((int)n);
        }
        sprintf(b, "%d", interval);
    }
    else if (!strcmp(cmd, "WATCH"))
    {
        w = watch_of(arg);
        w = w ? w : watch_of("");
        if (!*arg || strlen(arg) > 19 || !w)
        {
            return strex_fail(w ? "Which program?" : "Four are watched already.");
        }
        memset(w, 0, sizeof *w);
        strcpy(w->name, arg);
    }
    else if (!strcmp(cmd, "WATCHINFO") || !strcmp(cmd, "UNWATCH"))
    {
        w = *arg ? watch_of(arg) : NULL;
        if (!w)
        {
            return strex_fail("It is not watched.");
        }
        n = w->n ? w->n : 1;
        sprintf(b, "%ld %s %s %s %ld %ld %s %s", w->n, permille((int)(w->sum / n), x), permille((int)w->peak, y), permille((int)(w->all / n), z), w->mem / n, w->mem_peak, permille((int)(w->used / n), u), permille((int)w->used_peak, v));
        if (*cmd == 'U')
        {
            *w->name = 0;
        }
    }
    else if (!strcmp(cmd, "ICONIFY") || !strcmp(cmd, "UNICONIFY"))
    {
        windows_away(*cmd == 'I');
    }
    else if (!strcmp(cmd, "STOP") || !strcmp(cmd, "KILL"))
    {
        i = atoi(arg);
        if (i <= 0 || !proc_of(i))
        {
            return strex_fail("There is no such process.");
        }
        if (Pkill(i, *cmd == 'K' ? 9 : 15) < 0)
        {
            return strex_fail("The kernel does not allow that.");
        }
    }
    else
    {
        return STREX_UNKNOWN;
    }
    strex_result(b);
    return STREX_OK;
}

void port_open(void)
{
    strex_open("TASKMAN", command);
}
