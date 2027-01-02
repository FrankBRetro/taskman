/* TaskMan for SpriNTtoMac, made with SpIDE. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#ifndef TASKMAN_H
#define TASKMAN_H
#include "FORMS.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOST_CPU = 32, PAST = 600 };             /* processors; samples that the graphs remember */

typedef struct
{
    short pid, parent, nice, load;              /* load: thousandths of one processor; of a process: with all its threads, so it can be more than 1000 */
    short owner, threads, cpu;                  /* owner: the process that this thread belongs to, 0: it is a process. threads: how many it has. cpu: on which processor, -1: on none */
    char name[20], state;
    unsigned long user, sys, before;            /* ticks of 5 ms; before: both, the last time */
    long mem;                                   /* bytes */
    long mine;                                  /* KB of the machine's memory, if it is a native program */
    long own;                                   /* KB of the Mac's memory that a native program has beside the machine's; in mem as well */
    short seen, is_new;
    char kind[8], waits[20];                    /* the processor that it is made for; what it waits for */
    unsigned long rd, wr, in, out;              /* KB read and written, from and to the network */
    short files;
    long shown[11];                              /* what the list has shown: only what is different is made into text again */
} PROC;

typedef struct
{
    unsigned long user, sys, idle;
    short now_user, now_sys;                    /* thousandths */
    short *past_user, *past_sys;
} CPU;

enum { LEVELS = 4 };

typedef struct
{
    short nice;
    const char *name;
} LEVEL;

/* what SpriNT's spr_list(1, ...) gives for each process and each thread */
typedef struct
{
    short pid, tgid, parent;                    /* tgid: the process that a thread belongs to */
    char state, cpu;
    unsigned long user, sys, mem;
    char name[16];
    short nice, reserved[3];
} LISTED;

/* KERNEL.C */
extern const LEVEL level[LEVELS];               /* the four classes of priority, as in SpriNT's process menu */
int level_of(int nice);                         /* the class that it is in */
int has_classes(void);                          /* SpriNT's names mean something here */
int set_nice(const PROC *p, int nice);          /* with all its threads; 0: the kernel does not allow it */
extern PROC *procs;
extern int nprocs, ncpus, at, samples, no_kernel;             /* at: where the next sample goes in the graphs */
extern CPU cpus[MOST_CPU];
extern short past_mem[PAST], past_nat[PAST];
extern long mem_all, mem_free;                  /* KB */
extern long nat_all, nat_free;                  /* KB: what native programs may have on SpriNTtoMac; 0: there is no such thing */
extern char load_average[40];
extern short all_user, all_sys;                 /* of the whole machine, thousandths */
extern char processor[100], figures[5][2][24];   /* its name; what the kernel counts besides: what, and how much */
extern int nfigures;
void sample(void);
short part_of(long used, long all);             /* thousandths */
PROC *proc_of(int pid);
int is_system(const PROC *p);
PROC *process_of(PROC *p);                      /* of a thread: its process; of a process: itself */
long run_time(const PROC *p);                   /* seconds */

/* OTHERS.C: MiNT, MultiTOS, MagiC */
int others_listed(const LISTED **to, long *ticks, long *idle);
void others_memory(long *all, long *left);
int is_magic(void);
int no_times(void);                             /* MagiC without MCPU.PRG */

/* MAIN.C */
extern int want_io;                             /* the page about files and the network, or what all of them do together, is seen: KERNEL.C reads those figures, too */
extern int hide_system, interval;               /* thousandths of a second */
void take(void);                                /* a sample, and all is shown again */
void set_interval(int ms);
int see_through(void);                          /* the paper of the graphs is */
void windows_away(int away);                    /* 0: those that went come back */
char *permille(int v, char *b);                 /* "42.5" */

/* PERF.C */
extern int kernel_times, show_details, show_figures;

/* DRAW.C, PORT.C */
void lamps(int x, int y, int w, int n, int low, int all, int color);
int best_columns(int wide, int high);
void port_open(void);
void watch_tick(void);
#endif
