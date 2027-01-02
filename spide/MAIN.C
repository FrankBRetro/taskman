/* The window and the list. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "TASKMAN.H"
#include <easy.h>
#include <tos.h>
#include <tablelow.h>
#include <formlow.h>

int hide_system, interval = 1000, want_io;
static int threads = 1;                         /* they are in the list, below their process */

static int hold;
static int picked(short *pid, int most);
enum { WINDOWS = 5 };
enum { NAME_, PID_, PARENT_, STATE_, CPU_, TIME_, MEM_, NICE_, PART_, KIND_, READ_, WRITTEN_, IN_, OUT_, FILES_, WAITS_, OWN_ };

/* the pages of the Task Manager */
static struct
{
    CONTROL *table;
    short column[8], n, first;                  /* what is in its columns; by which it is sorted at first */
} page[3] =
{
    { &main_list, { NAME_, PID_, STATE_, CPU_, TIME_, MEM_, NICE_, KIND_ }, 8, 3 },
    { &main_memlist, { NAME_, PID_, MEM_, OWN_, PART_, STATE_, PARENT_ }, 7, 2 },
    { &main_iolist, { NAME_, PID_, READ_, WRITTEN_, IN_, OUT_, FILES_, WAITS_ }, 8, 2 }
};

static int graphs_seen(void)                    /* the last page, which has no list */
{
    return ctl_value(&main_page) == 3;
}

/* KB of the machine's memory: in mem there is what a native program has of the Mac's, too */
static long shared(const PROC *p)
{
    return p->own ? p->mine : (p->mem + 1023) / 1024;
}

static int shown(void)                          /* which of them */
{
    int k = ctl_value(&main_page);
    return k < 0 || k > 2 ? 0 : k;
}


char *permille(int v, char *b)
{
    sprintf(b, "%d.%d", v / 10, v % 10);
    return b;
}

/* ---- the list ---- */

static int wanted_process(const PROC *p)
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

static int wanted(const PROC *p)
{
    if (p->owner)                               /* only below a process that is there, and not in the list about memory: they share it */
    {
        PROC *q = proc_of(p->owner);
        return threads && !shown() && q && wanted(q);
    }
    return wanted_process(p);
}

static void nice_text(int nice, char *b)
{
    int i = level_of(nice);
    if (!has_classes())
    {
        sprintf(b, nice ? "%+d" : "%d", nice);
    }
    else if (nice == level[i].nice)
    {
        strcpy(b, level[i].name);
    }
    else
    {
        sprintf(b, "%s %+d", level[i].name, nice);
    }
}

static void cell(const PROC *p, int column, char *b)
{
    long t;
    switch (column)
    {
        case NAME_:
            if (p->owner)
            {
                PROC *q = proc_of(p->owner);
                sprintf(b, "   %.15s", q && strcmp(q->name, p->name) ? p->name : "thread");
            }
            else
            {
                strcpy(b, p->pid ? p->name : "(kernel)");
            }
            break;
        case PID_:
            sprintf(b, "%d", p->pid);
            break;
        case PARENT_:
            sprintf(b, "%d", p->parent);
            break;
        case STATE_:
            if (p->state == 'R' && p->cpu >= 0 && ncpus > 1 && p->threads < 2)
            {
                sprintf(b, "runs, %d", p->cpu + 1);             /* the number of its graph */
                break;
            }
            strcpy(b, p->state == 'R' ? "runs" : p->state == 'S' ? "waits" : p->state == 'D' ? "reads" : p->state == 'T' ? "stopped" : p->state == 'Z' ? "has ended" : p->state == '-' ? "-" : "?");
            break;
        case CPU_:
            if (no_times())
            {
                strcpy(b, "-");
                break;
            }
            permille(p->load, b);
            break;
        case TIME_:
            if (is_magic())                     /* what MCPU.PRG has seen is only since it was started */
            {
                strcpy(b, "-");
                break;
            }
            t = run_time(p);
            sprintf(b, "%02ld:%02ld:%02ld", t / 3600, t / 60 % 60, t % 60);
            break;
        case MEM_:
            sprintf(b, p->owner ? "" : "%ld", shown() == 1 ? shared(p) : p->own + shared(p));
            break;
        case OWN_:
            if (p->own)
            {
                sprintf(b, "%ld", p->own);
            }
            else
            {
                strcpy(b, p->owner ? "" : "-");
            }
            break;
        case PART_:                             /* of what there is for its kind */
            permille(p->own ? part_of(p->own, nat_all) : part_of(shared(p), mem_all), b);
            break;
        case KIND_:
            strcpy(b, p->owner ? "" : p->kind);
            break;
        case READ_:
            sprintf(b, "%lu", p->rd);
            break;
        case WRITTEN_:
            sprintf(b, "%lu", p->wr);
            break;
        case IN_:
            sprintf(b, "%lu", p->in);
            break;
        case OUT_:
            sprintf(b, "%lu", p->out);
            break;
        case FILES_:
            sprintf(b, "%d", p->files);
            break;
        case WAITS_:
            strcpy(b, strcmp(p->waits, "no") ? p->waits : "- (runs)");
            break;
        default:
            if (is_magic())
            {
                strcpy(b, "-");
                break;
            }
            nice_text(p->nice, b);
    }
}

/* by the figures, and not by what is written: "Idle" is less than "Low" */
static int order(const ROW *a, const ROW *b, int column, int down)
{
    PROC *p = proc_of((int)a->tag), *q = proc_of((int)b->tag), *m, *n;
    long v = 0;
    if (!p || !q)
    {
        return 0;
    }
    m = process_of(p);
    n = process_of(q);
    if (m == n && (p == m || q == m))           /* a process, and then its threads */
    {
        return p == q ? 0 : p == m ? -1 : 1;
    }
    if (m != n)
    {
        p = m;
        q = n;
    }
    switch (page[shown()].column[column])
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
        case PART_:
            v = (shared(p) + p->own) - (shared(q) + q->own);
            break;
        case OWN_:
            v = p->own - q->own;
            break;
        case KIND_:
            v = strcmp(p->kind, q->kind);
            break;
        case READ_:
            v = p->rd - q->rd;
            break;
        case WRITTEN_:
            v = p->wr - q->wr;
            break;
        case IN_:
            v = p->in - q->in;
            break;
        case OUT_:
            v = p->out - q->out;
            break;
        case FILES_:
            v = p->files - q->files;
            break;
        case WAITS_:
            v = strcmp(p->waits, q->waits);
            break;
        default:
            v = q->nice - p->nice;              /* the more urgent one is the greater one */
    }
    v = down ? -v : v;
    return v < 0 ? -1 : v > 0 ? 1 : p->pid - q->pid;
}

/* is there anything new to show? Text from numbers takes 2 ms on an ST, and there are eight in a line */
static int same(PROC *p)
{
    long now[11];
    int i;
    now[0] = (long)p->load << 16 | (p->parent & 0xffff);
    now[1] = (long)p->state << 16 | (p->nice & 0xffff);
    now[2] = run_time(p);
    now[3] = p->mem;
    now[4] = (long)p->cpu << 16 | (p->threads & 0xffff);
    now[5] = (long)shown() << 16 | (ncpus & 0xffff);
    now[6] = mem_all;
    now[10] = p->own ^ nat_all << 3;
    now[7] = p->rd ^ p->wr << 7 ^ (long)p->files << 24;
    now[8] = p->in ^ p->out << 9;
    now[9] = *p->kind;
    for (i = 0; p->waits[i]; i++)
    {
        now[9] = now[9] * 31 + p->waits[i];
    }
    if (!memcmp(now, p->shown, sizeof now))
    {
        return 1;
    }
    memcpy(p->shown, now, sizeof now);
    return 0;
}

/* only what is different is written, so that the choice and the place stay as they are */
static void show_list(void)
{
    char b[40], old[40], row[300];
    int i, k, column, down = 1, changed = 0, n = page[shown()].n;
    const short *what = page[shown()].column;
    CONTROL *t = page[shown()].table;
    if (t->data)
    {
        ((TABLE *)t->data)->order = order;
    }
    for (i = table_rows(t) - 1; i >= 0; i--)
    {
        PROC *p = proc_of((int)table_tag(t, i));
        if (!p || !wanted(p))
        {
            table_delete(t, i);
            changed = 1;
            continue;
        }
        p->seen = 2;
        for (k = same(p) ? n : 0; k < n; k++)
        {
            cell(p, what[k], b);
            if (strcmp(b, table_cell(t, i, k, old, sizeof old)))
            {
                table_set_cell(t, i, k, b);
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
        for (k = 0; k < n; k++)
        {
            cell(&procs[i], what[k], b);
            strcat(row, k ? "\t" : "");
            strcat(row, b);
        }
        table_add(t, row, 0, procs[i].pid);
        changed = 1;
    }
    if (!changed)
    {
        return;
    }
    column = table_sorted(t, &down);
    table_sort(t, column < 0 ? page[shown()].first : column, column < 0 ? 1 : down);
    table_refresh(t);
}

static void show_line(void)
{
    char b[180], t[12];
    static char last[180];
    if (no_kernel)
    {
        strcpy(b, "This system does not tell which programs run: it takes SpriNT, MiNT or MagiC.");
    }
    else
    {
        int i, n = 0;
        for (i = 0; i < nprocs; i++)
        {
            n += !procs[i].owner;
        }
        if (nat_all)
        {
            sprintf(b, "%d programs  %d CPU%s, %s %%  32-bit: %ld of %ld MB  64-bit: %ld of %ld MB  load %.4s", n, ncpus, ncpus == 1 ? "" : "s",
                    permille(all_user + all_sys, t), (mem_all - mem_free + 512) / 1024, (mem_all + 512) / 1024, (nat_all - nat_free + 512) / 1024, (nat_all + 512) / 1024, load_average);
            *strstr(b, "  load ") = 0;          /* that is on the page Performance: there is no room for all */
        }
        else if (nprocs > n)                    /* shorter, so that it fits */
        {
            sprintf(b, "%d program%s, %d threads  %d CPU%s, %s %% busy  %ld of %ld MB  load %.4s", n, n == 1 ? "" : "s", nprocs, ncpus, ncpus == 1 ? "" : "s", permille(all_user + all_sys, t),
                    (mem_all - mem_free + 512) / 1024, (mem_all + 512) / 1024, load_average);
        }
        else
        {
            sprintf(b, "%d program%s  %d processor%s, %s %% busy  %ld of %ld MB used  load %.4s", n, n == 1 ? "" : "s", ncpus, ncpus == 1 ? "" : "s", permille(all_user + all_sys, t),
                    (mem_all - mem_free + 512) / 1024, (mem_all + 512) / 1024, load_average);
        }
    }
    if (!no_kernel && !*load_average && strstr(b, "  load "))           /* MultiTOS and MagiC do not count that */
    {
        *strstr(b, "  load ") = 0;
        strcat(b, no_times() ? "  (start MCPU.PRG for the processor)" : "");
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
        toolbar_enable(&main_bar, i, on && (i < 2 || !is_magic()));
    }
    menu_enable(&menu_m_stop, on);
    menu_enable(&menu_m_kill, on);
    on = on && !is_magic();                     /* it has no priorities */
    menu_enable(&menu_m_up, on);
    menu_enable(&menu_m_down, on);
    menu_enable(&menu_m_prio, on);
}

/* ---- once in a while ---- */

static FORM *const window[WINDOWS] = { &frm_main, &frm_cpum, &frm_cpuh, &frm_memm, &frm_memh };
static MENUITEM *const window_entry[WINDOWS] = { &menu_m_w0, &menu_m_w1, &menu_m_w2, &menu_m_w3, &menu_m_w4 };
static const char *const window_title[WINDOWS] = { "Task Manager", "CPU", "CPU History", "Memory", "Memory History" };

/* the last page, and the bars for the memory, are grey like the window, and not white paper: the form's box for them stays empty */
static void no_paper(void)
{
    FORM *f = &frm_main;
    if (f->tree && main_perf.ob > 0)
    {
        f->tree[main_perf.ob].ob_type = G_IBOX; /* a hollow G_BOX is white, too */
        f->tree[main_perf.ob].ob_spec = 0x1100;
        f->tree[main_bars.ob].ob_type = G_IBOX;
        f->tree[main_bars.ob].ob_spec = 0x1100;
    }
}

static void show_all(void)
{
    char b[40], t[12];
    int i;
    for (i = 0; i < WINDOWS; i++)
    {
        FORM *f = window[i];
        if (!f->win)
        {
            continue;
        }
        if (f->iconified)                       /* the icon tells the figure too */
        {
            sprintf(b, i < 3 ? "CPU %s%%" : "Mem %s%%", permille(i < 3 ? all_user + all_sys : past_mem[(at + PAST - 1) % PAST], t));
            form_title(f, b);
            f->tag = 1;
            form_redraw(f);
        }
        else
        {
            if (f->tag)
            {
                form_title(f, window_title[i]);
                f->tag = 0;
            }
            if (i)
            {
                ctl_redraw(&f->ctl[0]);
            }
            else
            {
                if (graphs_seen())
                {
                    no_paper();
                    ctl_redraw(&main_perf);
                }
                else
                {
                    show_list();
                    if (shown() == 1)
                    {
                        no_paper();
                        ctl_redraw(&main_bars);
                    }
                }
                on_list(NULL, NULL);
                show_line();
            }
        }
    }
}

/* where the windows are the first time: the list at the left, the others beside it, or below it on a narrow screen */
static void place_windows(void)
{
    GRECT d;
    int left, wide, k, meter;
    wind_rect(0, WF_WORKXYWH, &d);
    left = d.w * 2 / 3;
    wide = d.w - left - 2;
    if (wide >= 24 * app_cw && left >= frm_main.w * app_cw / 8 + 2 * app_cw)
    {
        form_place(&frm_main, d.x + 2, d.y + 2, left - 4, d.h * 3 / 4);
        form_place(&frm_cpuh, d.x + left, d.y + 2, wide, d.h / 4);
        form_place(&frm_memh, d.x + left, d.y + d.h / 4 + 6, wide, d.h / 4);
        k = 12 * app_cw;
        meter = ncpus * 10 + 20;                /* a column for each processor */
        meter = meter < k ? k : meter > wide - k - 4 ? wide - k - 4 : meter;
        form_place(&frm_cpum, d.x + d.w - meter - 2, d.y + d.h / 2 + 10, meter, d.h / 4 - 8);
        form_place(&frm_memm, d.x + d.w - meter - k - 6, d.y + d.h / 2 + 10, k, d.h / 4 - 8);
        return;
    }
    k = d.h * 11 / 16;
    form_place(&frm_main, d.x, d.y, d.w - 2, k);
    left = d.w / 6;
    wide = d.w / 2 - left;
    form_place(&frm_cpum, d.x, d.y + k + 2, left - 4, d.h - k - 4);
    form_place(&frm_cpuh, d.x + left, d.y + k + 2, wide - 4, d.h - k - 4);
    form_place(&frm_memm, d.x + d.w / 2, d.y + k + 2, left - 4, d.h - k - 4);
    form_place(&frm_memh, d.x + d.w / 2 + left, d.y + k + 2, wide - 2, d.h - k - 4);
}

static void check_windows(void)
{
    int i;
    for (i = 0; i < WINDOWS; i++)
    {
        menu_check(window_entry[i], window[i]->win > 0);
    }
}

/* a window that is closed is only out of sight: the menu brings it back */
static void put_window(int i, int on)
{
    if (on)
    {
        form_show(window[i]);
        show_all();
    }
    else if (window[i]->win)
    {
        form_close(window[i]);
    }
    check_windows();
}

static void toggle_window(int i)
{
    put_window(i, !window[i]->win);
}

static void all_windows(void)
{
    int i;
    for (i = WINDOWS - 1; i >= 0; i--)
    {
        put_window(i, 1);
    }
}

/* for scripts: out of the way, and back again */
void windows_away(int away)
{
    static char was[WINDOWS];
    int i;
    for (i = WINDOWS - 1; i >= 0; i--)
    {
        if (away)
        {
            was[i] = window[i]->win > 0;
            put_window(i, 0);
        }
        else if (was[i])
        {
            put_window(i, 1);
            was[i] = 0;
        }
    }
}

void on_window_done(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    check_windows();
}

void take(void)
{
    sample();
    show_all();
}

static long clock200(void)
{
    return TICKS200;
}

/* on a slow or a busy machine there is more time between two of them than the user has set: it never takes more than a third of the processor */
static void tick(FORM *f, CONTROL *c)
{
    static long now;
    long wait = interval, t = Supexec(clock200);
    (void)f;
    (void)c;
    if (!hold)
    {
        take();
        t = (Supexec(clock200) - t) * 5 * 2;
        wait = t > wait ? t > 20000 ? 20000 : t : wait;
    }
    if (wait != interval || (now && now != interval))
    {
        app_every(wait, tick);
    }
    now = wait;
}

void set_interval(int ms)
{
    interval = ms;
    menu_check(&menu_m_r500, ms == 500);
    menu_check(&menu_m_r1000, ms == 1000);
    menu_check(&menu_m_r2000, ms == 2000);
    menu_check(&menu_m_r5000, ms == 5000);
    menu_check(&menu_m_r10000, ms == 10000);
    menu_check(&menu_m_r15000, ms == 15000);
    menu_check(&menu_m_r20000, ms == 20000);
    app_every(ms, tick);
    set_setting_number("rate", ms);
}

/* how solid the windows of this program are, on SpriNTtoMac: a menu as SprWin has it. 0: as the user has set it for all */
static const short degree[] = { 0, 100, 90, 80, 65, 50 };
static MENUITEM *const degree_entry[] = { &menu_m_g0, &menu_m_g100, &menu_m_g90, &menu_m_g80, &menu_m_g65, &menu_m_g50 };
static int solid;

int see_through(void)
{
    return solid && solid < 100 && glass_hook && glass_hook(GL_ON, NULL);
}

static void set_solid(int n)
{
    static CONTROL *const paper[] = { &main_list, &main_memlist, &main_iolist, &main_perf, &cpum_view, &cpuh_view, &memm_view, &memh_view };
    int i, k = 0;
    for (i = 0; i < 6; i++)
    {
        k = degree[i] == n ? i : k;
    }
    solid = degree[k];
    for (i = 0; i < 8; i++)                     /* what has white paper of its own goes with the rest */
    {
        paper[i]->glass = solid && solid < 100 ? solid : GLASS_USUAL;
    }
    k = app_glass(solid);
    for (i = 0; i < 6; i++)
    {
        menu_check(degree_entry[i], degree[i] == solid);
        menu_enable(degree_entry[i], k);
    }
    set_setting_number("solid", solid);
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

static void set_threads(int on)
{
    threads = on;
    menu_check(&menu_m_threads, on);
    set_setting_number("threads", on);
    show_all();
}

/* ---- what can be done to a program ---- */

/* the numbers of all that are picked and that one may touch: the list can change while a question is on the screen */
static int picked(short *pid, int most)
{
    int i, n = 0;
    if (graphs_seen())                          /* nobody can see what is picked */
    {
        return 0;
    }
    for (i = -1; (i = table_picked(page[shown()].table, i)) >= 0 && n < most; )
    {
        int k = (int)table_tag(page[shown()].table, i);
        PROC *p = proc_of(k);
        if (k > 0 && (p ? process_of(p)->pid : k) != Pgetpid())
        {
            pid[n++] = k;
        }
    }
    return n;
}

/* the same for what is only possible with a whole process: a thread stands for it, and each is there once */
static int picked_processes(short *pid, int most)
{
    int i, k, m = 0, n = picked(pid, most);
    for (i = 0; i < n; i++)
    {
        PROC *p = process_of(proc_of(pid[i]));
        int v = p ? p->pid : pid[i];
        for (k = 0; k < m && pid[k] != v; k++)
        {
        }
        if (k == m)
        {
            pid[m++] = v;
        }
    }
    return m;
}

static void end_it(int hard)
{
    short pid[64];
    char b[400];
    int i, n = picked_processes(pid, 64), bad = 0;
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

/* a thread whose process is picked as well gets it with that */
static int has_it_already(const short *pid, int n, const PROC *p)
{
    int i;
    for (i = 0; i < n && p->owner; i++)
    {
        if (pid[i] == p->owner)
        {
            return 1;
        }
    }
    return 0;
}

static void nicer(int by)
{
    short pid[64];
    int i, n = picked(pid, 64), bad = 0;
    for (i = 0; i < n; i++)
    {
        PROC *p = proc_of(pid[i]);
        if (p && !has_it_already(pid, n, p) && p->nice + by >= -20 && p->nice + by <= 20)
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
    static CONTROL *const radio[LEVELS] = { &prio_l0, &prio_l1, &prio_l2, &prio_l3 };
    char b[12];
    int i;
    for (i = 0; i < LEVELS; i++)
    {
        ctl_set(radio[i], has_classes() ? i == level_of(nice) : nice == level[i].nice);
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
        sprintf(b, "%d of them", n);
    }
    else
    {
        sprintf(b, p->owner ? "%.19s, thread %d, now %s" : "%.19s (%d), now %s", p->name, p->pid, now);
    }
    ctl_set_text(&prio_who, b);
    if (!has_classes())                         /* MiNT, MultiTOS: these are only numbers there */
    {
        ctl_set_text(&prio_l0, "First");
        ctl_set_text(&prio_l1, "Before others");
        ctl_set_text(&prio_l3, "When all is idle");
    }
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
        bad += p && !has_it_already(pid, n, p) && !set_nice(p, nice);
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

/* sorting from the menu, as a click on a column's head does it */
static void sort_by(int what, int down)
{
    int i, k = shown(), was, d = 1;
    if (graphs_seen())
    {
        return;
    }
    was = table_sorted(page[k].table, &d);
    if (what >= 0)
    {
        for (i = 0; i < page[k].n && page[k].column[i] != what; i++)
        {
        }
        if (i == page[k].n)
        {
            return;
        }
        was = i;
        d = what != NAME_;
    }
    d = down >= 0 ? down : d;
    table_sort(page[k].table, was < 0 ? page[k].first : was, d);
    ctl_redraw(page[k].table);
}

static void go_page(int k)
{
    if (!frm_main.win)
    {
        put_window(0, 1);
    }
    ctl_set(&main_page, k);
    show_all();
}

void on_page(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    int io = shown() == 2 || (graphs_seen() && show_figures);
    menu_check(&menu_m_tab0, !shown() && !graphs_seen());
    menu_check(&menu_m_tab1, shown() == 1);
    menu_check(&menu_m_tab2, shown() == 2);
    menu_check(&menu_m_tab3, graphs_seen());
    menu_enable(&menu_m_bycpu, !shown() && !graphs_seen());
    menu_enable(&menu_m_bymem, shown() < 2 && !graphs_seen());
    if (io && !want_io)               /* not before, as it is a file for each process */
    {
        want_io = 1;
        take();
        return;
    }
    want_io = io;
    show_all();
}

/* what the last page shows besides */
static void set_shown(int *what, int on, MENUITEM *m, const char *name)
{
    *what = on;
    menu_check(m, on);
    set_setting_number(name, on);
    on_page(NULL, NULL);
}

void on_find(FORM *f, CONTROL *c)
{
    (void)f;
    (void)c;
    if (!graphs_seen())
    {
        show_list();
    }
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
DO(m_w0, toggle_window(0))
DO(m_w1, toggle_window(1))
DO(m_w2, toggle_window(2))
DO(m_w3, toggle_window(3))
DO(m_w4, toggle_window(4))
DO(m_wall, all_windows())
DO(m_tab0, go_page(0); on_page(NULL, NULL))
DO(m_tab1, go_page(1); on_page(NULL, NULL))
DO(m_tab2, go_page(2); on_page(NULL, NULL))
DO(m_tab3, go_page(3); on_page(NULL, NULL))
DO(m_ktimes, set_shown(&kernel_times, !kernel_times, &menu_m_ktimes, "ktimes"))
DO(m_details, set_shown(&show_details, !show_details, &menu_m_details, "details"))
DO(m_figures, set_shown(&show_figures, !show_figures, &menu_m_figures, "figures"))
DO(m_byname, sort_by(NAME_, -1))
DO(m_bymem, sort_by(MEM_, -1))
DO(m_bycpu, sort_by(CPU_, -1))
DO(m_up1, sort_by(-1, 0))
DO(m_down1, sort_by(-1, 1))
DO(m_system, set_system(!hide_system))
DO(m_hold, set_hold(!hold))
DO(m_threads, set_threads(!threads))
DO(m_g0, set_solid(0))
DO(m_g100, set_solid(100))
DO(m_g90, set_solid(90))
DO(m_g80, set_solid(80))
DO(m_g65, set_solid(65))
DO(m_g50, set_solid(50))
DO(m_r500, set_interval(500))
DO(m_r1000, set_interval(1000))
DO(m_r2000, set_interval(2000))
DO(m_r5000, set_interval(5000))
DO(m_r10000, set_interval(10000))
DO(m_r15000, set_interval(15000))
DO(m_r20000, set_interval(20000))

void app_start(void)
{
    port_open();
    set_solid((int)setting_number("solid", 0));
    sample();                                   /* how many processors there are */
    place_windows();
    all_windows();                              /* the list comes last, in front */
    set_shown(&kernel_times, (int)setting_number("ktimes", 1), &menu_m_ktimes, "ktimes");
    set_shown(&show_details, (int)setting_number("details", 1), &menu_m_details, "details");
    set_shown(&show_figures, (int)setting_number("figures", 1), &menu_m_figures, "figures");
    set_system(!setting_number("system", 1));
    set_threads((int)setting_number("threads", 1));
    set_interval((int)setting_number("rate", 1000));
    take();
}
