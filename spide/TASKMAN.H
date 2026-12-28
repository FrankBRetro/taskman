/* TaskMan for SpriNTtoMac, made with SpIDE. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef TASKMAN_H
#define TASKMAN_H
#include "FORMS.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOST_CPU = 16, PAST = 600 };             /* processors; samples that the graphs remember */

typedef struct
{
    short pid, parent, nice, load;              /* load: thousandths of one processor; of a process: with all its threads, so it can be more than 1000 */
    short owner, threads, cpu;                  /* owner: the process that this thread belongs to, 0: it is a process. threads: how many it has. cpu: on which processor, -1: on none */
    char name[20], state;
    unsigned long user, sys, before;            /* ticks of 5 ms; before: both, the last time */
    long mem;                                   /* bytes */
    short seen, is_new;
    long shown[7];                              /* what the list has shown: only what is different is made into text again */
} PROC;

typedef struct
{
    unsigned long user, sys, idle;
    short now_user, now_sys;                    /* thousandths */
    short *past_user, *past_sys;
} CPU;

enum { LEVELS = 6 };

typedef struct
{
    short nice;
    const char *name;
} LEVEL;

/* KERNEL.C */
extern const LEVEL level[LEVELS];               /* the priorities that have a name in SpriNT's process menu */
int level_of(int nice);                         /* -1: it has no name */
int set_nice(const PROC *p, int nice);          /* with all its threads; 0: the kernel does not allow it */
extern PROC *procs;
extern int nprocs, ncpus, at, samples, no_kernel;             /* at: where the next sample goes in the graphs */
extern CPU cpus[MOST_CPU];
extern short past_mem[PAST];
extern long mem_all, mem_free;                  /* KB */
extern char load_average[40];
extern short all_user, all_sys;                 /* of the whole machine, thousandths */
void sample(void);
PROC *proc_of(int pid);
int is_system(const PROC *p);
PROC *process_of(PROC *p);                      /* of a thread: its process; of a process: itself */
long run_time(const PROC *p);                   /* seconds */

/* MAIN.C */
extern int hide_system, interval;               /* thousandths of a second */
void take(void);                                /* a sample, and all is shown again */
void set_interval(int ms);
int see_through(void);                          /* the paper of the graphs is */
void windows_away(int away);                    /* 0: those that went come back */
char *permille(int v, char *b);                 /* "42.5" */

/* DRAW.C, PORT.C */
void port_open(void);
void watch_tick(void);
#endif
