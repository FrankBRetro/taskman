/* The window and the list. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "TASKMAN.H"
#include <easy.h>
#include <tos.h>
#include <tablelow.h>

int hide_system, interval = 1000;

static int hold;
enum { NAME_, PID_, PARENT_, STATE_, CPU_, TIME_, MEM_, NICE_, COLUMNS };

char *permille(int v, char *b)
{
    sprintf(b, "%d.%d", v / 10, v % 10);
    return b;
}

/* ---- the list ---- */

static int wanted(const PROC *p)
{
    const char *f = ctl_text(&main_find);
    char a[24], b[24];
    int i;
    if (hide_system && is_system(p))
    {
        return 0;
    }
    for (i = 0; i < 23 && f[i]; i++)
    {
        a[i] = f[i] & 0xdf;
    }
    a[i] = 0;
    for (i = 0; p->name[i]; i++)
    {
        b[i] = p->name[i] & 0xdf;
    }
    b[i] = 0;
    return strstr(b, a) != NULL;
}

static void nice_text(int nice, char *b)
{
    int i = level_of(nice);
    if (i >= 0)
    {
        strcpy(b, level[i].name);
    }
    else
    {
        sprintf(b, "%+d", nice);
    }
}

static void cell(const PROC *p, int column, char *b)
{
    long t;
    switch (column)
    {
        case NAME_:
            strcpy(b, p->pid ? p->name : "(kernel)");
            break;
        case PID_:
            sprintf(b, "%d", p->pid);
            break;
        case PARENT_:
            sprintf(b, "%d", p->parent);
            break;
        case STATE_:
            strcpy(b, p->state == 'R' ? "runs" : p->state == 'S' ? "waits" : p->state == 'D' ? "reads" : p->state == 'T' ? "stopped" : p->state == 'Z' ? "has ended" : "?");
            break;
        case CPU_:
            permille(p->load, b);
            break;
        case TIME_:
            t = run_time(p);
            sprintf(b, "%02ld:%02ld:%02ld", t / 3600, t / 60 % 60, t % 60);
            break;
        case MEM_:
            sprintf(b, "%ld", (p->mem + 1023) / 1024);
            break;
        default:
            nice_text(p->nice, b);
    }
}

/* by the figures, and not by what is written: "Idle" is less than "Low" */
static int order(const ROW *a, const ROW *b, int column, int down)
{
    const PROC *p = proc_of((int)a->tag), *q = proc_of((int)b->tag);
    long v = 0;
    if (!p || !q)
    {
        return 0;
    }
    switch (column)
    {
        case NAME_:
            v = stricmp(p->pid ? p->name : "(kernel)", q->pid ? q->name : "(kernel)");
            break;
        case PID_:
            v = p->pid - q->pid;
            break;
        case PARENT_:
            v = p->parent - q->parent;
            break;
        case STATE_:
            v = p->state - q->state;
            break;
        case CPU_:
            v = p->load - q->load;
            break;
        case TIME_:
            v = run_time(p) - run_time(q);
            break;
        case MEM_:
            v = p->mem - q->mem;
            break;
        default:
            v = q->nice - p->nice;              /* the more urgent one is the greater one */
    }
    v = down ? -v : v;
    return v < 0 ? -1 : v > 0 ? 1 : p->pid - q->pid;
}

/* only what is different is written, so that the choice and the place stay as they are */
static void show_list(void)
{
    char b[40], old[40], row[200];
    int i, k, column, down = 1, changed = 0;
    if (main_list.data)
    {
        ((TABLE *)main_list.data)->order = order;
    }
    for (i = table_rows(&main_list) - 1; i >= 0; i--)
    {
        PROC *p = proc_of((int)table_tag(&main_list, i));
        if (!p || !wanted(p))
        {
            table_delete(&main_list, i);
            changed = 1;
            continue;
        }
        p->seen = 2;
        for (k = 0; k < COLUMNS; k++)
        {
            cell(p, k, b);
            if (strcmp(b, table_cell(&main_list, i, k, old, sizeof old)))
            {
                table_set_cell(&main_list, i, k, b);
                changed = 1;
            }
        }
    }
    for (i = 0; i < nprocs; i++)
    {
        if (procs[i].seen == 2 || !wanted(&procs[i]))
        {
            procs[i].seen = 1;
            continue;
        }
        *row = 0;
        for (k = 0; k < COLUMNS; k++)
        {
            cell(&procs[i], k, b);
            strcat(row, k ? "\t" : "");
            strcat(row, b);
        }
        table_add(&main_list, row, 0, procs[i].pid);
        changed = 1;
    }
    if (!changed)
    {
        return;
    }
    column = table_sorted(&main_list, &down);
    table_sort(&main_list, column < 0 ? CPU_ : column, column < 0 ? 1 : down);
    ctl_redraw(&main_list);
}

static void show_line(void)
{
    char b[160], t[12];
    static char last[160];
    if (no_kernel)
    {
        strcpy(b, "U:\\KERN\\CPUS is not there: this TaskMan needs SpriNT.");
    }
    else
    {
        sprintf(b, "%d program%s  %d processor%s, %s %% busy  %ld of %ld MB used  load %.4s", nprocs, nprocs == 1 ? "" : "s", ncpus, ncpus == 1 ? "" : "s", permille(all_user + all_sys, t),
                (mem_all - mem_free + 512) / 1024, (mem_all + 512) / 1024, load_average);
    }
    if (strcmp(b, last))
    {
        strcpy(last, b);
        ctl_set_text(&main_line, b);
    }
}

static int picked(short *pid, int most);

void on_list(FORM *f, CONTROL *c)
{
    short one;
    int on = picked(&one, 1), i;
    (void)f;
    (void)c;
    for (i = 0; i < 5; i++)
    {
        toolbar_enable(&main_bar, i, on);
    }
    menu_enable(&menu_m_stop, on);
    menu_enable(&menu_m_kill, on);
    menu_enable(&menu_m_up, on);
    menu_enable(&menu_m_down, on);
    menu_enable(&menu_m_prio, on);
}

/* ---- once in a while ---- */

static void show_all(void)
{
    if (!frm_main.win || frm_main.iconified)
    {
        return;
    }
    switch ((int)ctl_value(&main_page))
    {
        case 0:
            show_list();
            on_list(NULL, NULL);
            break;
        case 1:
            ctl_redraw(&main_cpu);
            break;
        default:
            ctl_redraw(&main_mem);
            ctl_redraw(&main_who);
    }
    show_line();
}

void take(void)
{
    sample();
    show_all();
    if (frm_main.win && frm_main.iconified)     /* the icon tells it too */
    {
        char b[40], t[12];
        sprintf(b, "CPU %s %%", permille(all_user + all_sys, t));
        form_title(&frm_main, b);
        form_redraw(&frm_main);
    }
}

static void tick(FORM *f, CONTROL *c)
{
    static int was;
    (void)f;
    (void)c;
    if (was && !frm_main.iconified)
    {
        form_title(&frm_main, "TaskMan");
    }
    was = frm_main.iconified;
    if (!hold)
    {
        take();
    }
}

void set_interval(int ms)
{
    interval = ms;
    menu_check(&menu_m_r500, ms == 500);
    menu_check(&menu_m_r1000, ms == 1000);
    menu_check(&menu_m_r2000, ms == 2000);
    menu_check(&menu_m_r5000, ms == 5000);
    menu_check(&menu_m_r10000, ms == 10000);
    app_every(ms, tick);
    set_setting_number("rate", ms);
}

static void set_hold(int on)
{
    hold = on;
    toolbar_press(&main_bar, 6, on);
    menu_check(&menu_m_hold, on);
}

static void set_system(int on)
{
    hide_system = on;
    ctl_set(&main_system, on);
    menu_check(&menu_m_system, on);
    set_setting_number("system", !on);
    show_all();
}

/* ---- what can be done to a program ---- */

/* the numbers of all that are picked and that one may touch: the list can change while a question is on the screen */
static int picked(short *pid, int most)
{
    int i, n = 0;
    for (i = -1; (i = table_picked(&main_list, i)) >= 0 && n < most; )
    {
        int k = (int)table_tag(&main_list, i);
        if (k > 0 && k != Pgetpid())
        {
            pid[n++] = k;
        }
    }
    return n;
}

static void end_it(int hard)
{
    short pid[64];
    char b[400];
    int i, n = picked(pid, 64), bad = 0;
    if (!n)
    {
        return;
    }
    if (hard)
    {
        strcpy(b, "Kill ");
        for (i = 0; i < n && i < 8; i++)
        {
            PROC *p = proc_of(pid[i]);
            sprintf(b + strlen(b), "%s%.19s (%d)", !i ? "" : i == n - 1 ? " and " : ", ", p ? p->name : "?", pid[i]);
        }
        if (n > 8)
        {
            sprintf(b + strlen(b), " and %d more", n - 8);
        }
        strcat(b, n > 1 ? "? They cannot save anything." : "? It cannot save anything.");
        if (!app_yes(b))
        {
            return;
        }
    }
    for (i = 0; i < n; i++)
    {
        bad += proc_of(pid[i]) && Pkill(pid[i], hard ? 9 : 15) < 0;
    }
    if (bad)
    {
        app_say("The kernel does not allow that.");
    }
    take();
}

static void nicer(int by)
{
    short pid[64];
    int i, n = picked(pid, 64), bad = 0;
    for (i = 0; i < n; i++)
    {
        PROC *p = proc_of(pid[i]);
        if (p && p->nice + by >= -20 && p->nice + by <= 20)
        {
            bad += !set_nice(p, p->nice + by);
        }
    }
    if (bad)
    {
        app_say("The kernel does not allow that.");
    }
    take();
}

/* the dialog for it */
static void show_nice(int nice)
{
    static CONTROL *const radio[LEVELS] = { &prio_l0, &prio_l1, &prio_l2, &prio_l3, &prio_l4, &prio_l5 };
    char b[12];
    int i;
    for (i = 0; i < LEVELS; i++)
    {
        ctl_set(radio[i], i == level_of(nice));
    }
    sprintf(b, nice ? "%+d" : "%d", nice);
    ctl_set_text(&prio_number, b);
}

void on_prio_level(FORM *f, CONTROL *c)
{
    (void)f;
    ctl_set(&prio_value, level[c->tag].nice);
    show_nice(level[c->tag].nice);
}

void on_prio_slide(FORM *f, CONTROL *c)
{
    (void)f;
    show_nice((int)ctl_value(c));
}

static void ask_nice(void)
{
    short pid[64];
    char b[80], now[16];
    int i, n = picked(pid, 64), bad = 0, nice;
    PROC *p = n ? proc_of(pid[0]) : NULL;
    if (!p)
    {
        return;
    }
    nice = p->nice < -20 ? -20 : p->nice > 20 ? 20 : p->nice;
    nice_text(p->nice, now);
    if (n > 1)
    {
        sprintf(b, "%d programs", n);
    }
    else
    {
        sprintf(b, "%.19s (%d), now %s", p->name, p->pid, now);
    }
    ctl_set_text(&prio_who, b);
    ctl_set(&prio_value, nice);
    show_nice(nice);
    if (!form_modal(&frm_prio))
    {
        return;
    }
    nice = (int)ctl_value(&prio_value);
    for (i = 0; i < n; i++)
    {
        p = proc_of(pid[i]);
        bad += p && !set_nice(p, nice);
    }
    if (bad)
    {
        app_say("The kernel does not allow that.");
    }
    take();
}

/* ---- the events ---- */

void on_bar(FORM *f, CONTROL *c)
{
    (void)f;
    switch ((int)ctl_value(c))
    {
        case 0:
            end_it(0);
            break;
        case 1:
            end_it(1);
            break;
        case 3:
            nicer(-1);
            break;
        case 4:
            nicer(1);
            break;
        case 6:
            set_hold(!hold);
    }
}

void on_page(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    show_all();
}

void on_find(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    show_list();
}

void on_system(FORM *f, CONTROL *c)
{
    (void)f;
    set_system((int)ctl_value(c));
}

void on_key(FORM *f, CONTROL *c)
{
    (void)c;
    if ((f->keycode & 255) == 127 && !*ctl_text(&main_find))
    {
        end_it(0);
        f->keycode = 0;
    }
}

void on_open(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
}

void on_main_done(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    app_quit();
}

void m_quit(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    app_quit();
}

#define DO(name, what) void name(FORM *f, CONTROL *c) { (void)f; (void)c; what; }
DO(m_stop, end_it(0))
DO(m_kill, end_it(1))
DO(m_up, nicer(-1))
DO(m_down, nicer(1))
DO(m_prio, ask_nice())
DO(m_procs, ctl_set(&main_page, 0); show_all())
DO(m_cpus, ctl_set(&main_page, 1); show_all())
DO(m_mem, ctl_set(&main_page, 2); show_all())
DO(m_system, set_system(!hide_system))
DO(m_hold, set_hold(!hold))
DO(m_r500, set_interval(500))
DO(m_r1000, set_interval(1000))
DO(m_r2000, set_interval(2000))
DO(m_r5000, set_interval(5000))
DO(m_r10000, set_interval(10000))

void app_start(void)
{
    port_open();
    form_show(&frm_main);
    set_system(!setting_number("system", 1));
    set_interval((int)setting_number("rate", 1000));
    take();
}
