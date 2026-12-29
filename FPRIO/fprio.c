/*
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 Francis C Bullen
 * See the LICENSE file for the full licence text.
 */

/*
 * Fprio for MultiTOS / FreeMiNT / SpriNT (GEM)
 *
 * A small window with a processor in it.  It does nothing at all until it is
 * clicked: no timer, no sampling.  Then it looks for half a second who uses the
 * processor, and a menu shows the five busiest programs.  Each has a submenu:
 * its nice level, pause and go on, quit and kill.
 *
 * Where the figures come from:
 *   SpriNT    gemdos(0x1fe): every process and thread, and the time of each processor
 *   others    the process record of the kernel, Fcntl(PPROCADDR) on U:\PROC (the
 *             same offsets since MiNT 1.08; TaskMan reads them the same way)
 * MagiC has neither.
 *
 * Its place is remembered in FPRIO.INF.
 * Keys (window topped): Space or Return shows the menu, Ctrl+Q quits.
 */

#include <gem.h>
#include <mint/osbind.h>
#include <mint/mintbind.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* nothing here recurses or keeps large locals */
long _stksize = 8192L;

#ifndef AP_TERM
#define AP_TERM     50
#endif
#ifndef WF_BEVENT
#define WF_BEVENT   24
#endif
#ifndef PPROCADDR
#define PPROCADDR   0x5001
#endif

#define KIND        (NAME | MOVER | CLOSER)
#define LOOK_MS     500L        /* so long, after the click */
#define TOP         5           /* programs in the menu */

#define SIG_KILL    9
#define SIG_TERM    15
#define SIG_STOP    17
#define SIG_CONT    19

/* ------------------------------------------------------------------ */
/* Processes                                                           */
/* ------------------------------------------------------------------ */

typedef struct
{
    short pid;
    short nice;
    char  state;                /* 'T': stopped */
    char  name[16];
    unsigned long ticks;        /* 200 Hz: all that it has used, with its threads */
    unsigned long used;         /* ... and while we looked */
} PROC;

#define MAXPROC     200
static PROC now[MAXPROC], was[MAXPROC];
static short nnow, nwas;

/* SpriNT's gemdos(0x1fe, 1, buf, max): one for each process and thread */
typedef struct
{
    short pid, tgid, ppid;
    char  state, cpu;
    unsigned long usr, sys, mem;
    char  name[16];
    short nice, res[3];
} SPRPROC;

#ifndef trap_1_wwlw             /* (the libraries have it for Fcntl) */
#define trap_1_wwlw(n, a, b, c) __extension__ ({ \
    register long retvalue __asm__("d0"); \
    short _a = (short)(a); long _b = (long)(b); short _c = (short)(c); \
    __asm__ volatile ("movw %4,%%sp@-\n\tmovl %3,%%sp@-\n\tmovw %2,%%sp@-\n\tmovw %1,%%sp@-\n\ttrap #1\n\tlea %%sp@(10),%%sp" \
        : "=r"(retvalue) : "g"(n), "r"(_a), "r"(_b), "r"(_c) \
        : "d1", "d2", "a0", "a1", "a2", "cc", "memory"); \
    retvalue; })
#endif
#define SPR_LIST(what, buf, max) trap_1_wwlw((short)0x1fe, what, (long)(buf), (short)(max))

static SPRPROC spr[MAXPROC];
static short nspr;              /* 0: another kernel */

static long read_hz200(void)
{
    return *(volatile long *)0x4baL;
}

/* the kernel's record of a process */
static long rec_from;
static short rec[20];

static long read_rec(void)
{
    memcpy(rec, (const void *)rec_from, sizeof rec);
    return 0;
}

static unsigned long rec_long(int off)
{
    return ((unsigned long)(unsigned short)rec[off / 2] << 16) | (unsigned short)rec[off / 2 + 1];
}

/* those that must not be touched: the kernel, the AES and its helper */
static int is_system(const char *n)
{
    static const char *const sys[] = { "GEMAES", "SCRENMGR", "AESSYS", "SPRINT", "MINT", "XAAES", "N_AES" };
    int i;

    for (i = 0; i < (int)(sizeof sys / sizeof *sys); i++)
        if (!strcmp(n, sys[i]))
            return 1;
    return 0;
}

static PROC *add(short pid, const char *name, int len)
{
    PROC *p;
    int i;

    if (nnow >= MAXPROC)
        return NULL;
    p = &now[nnow];
    memset(p, 0, sizeof *p);
    if (len > 15)
        len = 15;
    for (i = 0; i < len && name[i]; i++)
        p->name[i] = name[i] >= 'a' && name[i] <= 'z' ? name[i] - 32 : name[i];
    p->pid = pid;
    p->state = 'S';
    nnow++;
    return p;
}

static PROC *find(PROC *list, short n, short pid)
{
    for ( ; n > 0; n--, list++)
        if (list->pid == pid)
            return list;
    return NULL;
}

/* every process into now[].  Returns 0 if this system does not tell */
static int scan(void)
{
    char buf[68], path[80], *name = buf + 4, *dot;
    long dir, fd, a, n;
    PROC *p;
    short pid;
    int i;

    nnow = 0;
    n = SPR_LIST(1, spr, MAXPROC);
    if (n > 0)
    {
        nspr = n > MAXPROC ? MAXPROC : (short)n;
        for (i = 0; i < nspr; i++)
        {
            p = find(now, nnow, spr[i].tgid);
            if (!p && !(p = add(spr[i].tgid, spr[i].name, 15)))
                continue;
            p->ticks += spr[i].usr + spr[i].sys;
            if (spr[i].pid == spr[i].tgid)
            {
                p->nice = spr[i].nice;
                p->state = spr[i].state;
            }
        }
        return 1;
    }

    dir = Dopendir("U:\\PROC", 0);
    if ((dir & 0xff000000L) == 0xff000000L)
        return 0;
    while (Dreaddir((short)sizeof buf - 4, dir, buf) == 0)
    {
        dot = strrchr(name, '.');
        if (!dot || dot == name)
            continue;
        pid = (short)atoi(dot + 1);
        sprintf(path, "U:\\PROC\\%s", name);
        fd = Fopen(path, 0);
        if (fd < 0)
            continue;
        a = 0;
        if (Fcntl((short)fd, (long)&a, PPROCADDR) < 0)
            a = 0;
        Fclose((short)fd);
        if (!a || (a & 1))
            continue;
        rec_from = a;
        Supexec(read_rec);
        if (rec[4] != pid || !(p = add(pid, name, (int)(dot - name))))
            continue;
        p->nice = -rec[12];
        if (rec[13] == 6)               /* the queue of the stopped ones */
            p->state = 'T';
        else if (rec[13] == 4)
            p->state = 'Z';
        p->ticks = (rec_long(32) + rec_long(36)) / 5;           /* milliseconds */
    }
    Dclosedir(dir);
    return nnow > 0;
}

/* the ticks of all processors, and those that were idle (SpriNT only: -1) */
static unsigned long clock_all(long *idle)
{
    unsigned long c[16 * 3], sum = 0;
    long n = nspr ? SPR_LIST(0, c, 16) : 0;
    int i;

    *idle = -1;
    if (n <= 0)
        return (unsigned long)Supexec(read_hz200);
    if (n > 16)
        n = 16;
    for (i = 0, *idle = 0; i < n; i++)
    {
        sum += c[i * 3] + c[i * 3 + 1] + c[i * 3 + 2];
        *idle += c[i * 3 + 2];
    }
    return sum;
}

static int by_use(const void *a, const void *b)
{
    const PROC *x = a, *y = b;

    if (x->used != y->used)
        return x->used < y->used ? 1 : -1;
    return x->ticks < y->ticks ? 1 : x->ticks > y->ticks ? -1 : x->pid - y->pid;
}

static int percent(unsigned long part, unsigned long all)
{
    if (!all)
        return 0;
    part = (part * 100 + all / 2) / all;
    return part > 100 ? 100 : (int)part;
}

/* ------------------------------------------------------------------ */
/* The menu                                                            */
/* ------------------------------------------------------------------ */

#define M_TITLE     1
#define M_LINE      2
#define M_PROC      3
#define M_OBS       (M_PROC + TOP)
#define M_WIDE      25

static const char *const nice_name[] =
{
    "First", "Before others", "Normal", "After others", "Later", "When all is idle"
};
static const short nice_value[] = { -10, -5, 0, 5, 10, 20 };
#define NICES       6
#define S_LINE      (NICES + 1)
#define S_PAUSE     (NICES + 2)
#define S_QUIT      (NICES + 3)
#define S_KILL      (NICES + 4)
#define S_OBS       (NICES + 5)
#define S_WIDE      23

static OBJECT main_tree[M_OBS], sub_tree[TOP][S_OBS];
static char main_text[M_OBS][M_WIDE + 1], sub_text[TOP][S_OBS][S_WIDE + 1];
static MENU sub_menu[TOP];

static short ap_id, vh, win = -1, char_w, char_h;
static GRECT desk;

static void line_of(char *s, int wide)
{
    memset(s, '-', wide);
    s[wide] = 0;
}

/* a box with a string in each line; the text comes later */
static void make_tree(OBJECT *t, int obs, int wide, char *text, int step)
{
    int i;

    memset(t, 0, obs * sizeof *t);
    for (i = 0; i < obs; i++)
    {
        t[i].ob_next = i ? (i < obs - 1 ? i + 1 : 0) : -1;
        t[i].ob_head = i ? -1 : 1;
        t[i].ob_tail = i ? -1 : obs - 1;
        t[i].ob_type = i ? G_STRING : G_BOX;
        t[i].ob_width = wide * char_w;
        t[i].ob_height = i ? char_h : (obs - 1) * char_h;
        t[i].ob_y = i ? (i - 1) * char_h : 0;
        if (i)
            t[i].ob_spec.free_string = text + i * step;
        else
            t[i].ob_spec.index = 0x00FF1100L;           /* white, a black frame of one pixel */
    }
    t[obs - 1].ob_flags = OF_LASTOB;
}

static int make_menus(void)
{
    int i;

    make_tree(main_tree, M_OBS, M_WIDE, main_text[0], M_WIDE + 1);
    line_of(main_text[M_LINE], M_WIDE);
    main_tree[M_TITLE].ob_state = main_tree[M_LINE].ob_state = OS_DISABLED;
    for (i = 0; i < TOP; i++)
    {
        make_tree(sub_tree[i], S_OBS, S_WIDE, sub_text[i][0], S_WIDE + 1);
        line_of(sub_text[i][S_LINE], S_WIDE);
        sub_tree[i][S_LINE].ob_state = OS_DISABLED;
        sub_menu[i].mn_tree = sub_tree[i];
        sub_menu[i].mn_menu = 0;
        sub_menu[i].mn_item = 1;
        sprintf(main_text[M_PROC + i], "%-*s", M_WIDE, "");
        if (!menu_attach(1, main_tree, M_PROC + i, &sub_menu[i]))
            return 0;
    }
    return 1;
}

static void fill_menus(int busy)
{
    char *s, mark;
    PROC *p;
    int i, k;

    main_tree->ob_height = (M_PROC - 1 + (nnow < TOP ? nnow : TOP)) * char_h;
    sprintf(main_text[M_TITLE], "  Processor: %d%% busy", busy);
    for (i = 0; i < TOP; i++)
    {
        p = &now[i];
        s = main_text[M_PROC + i];
        mark = s[M_WIDE - 2];           /* the arrow, that the AES has put there */
        main_tree[M_PROC + i].ob_state = 0;
        if (i < nnow)
            main_tree[M_PROC + i].ob_flags &= ~OF_HIDETREE;
        else
        {
            main_tree[M_PROC + i].ob_flags |= OF_HIDETREE;
            continue;
        }
        sprintf(s, "  %-13.13s %3d%%   ", p->name, percent(p->used, 100));
        s[M_WIDE - 2] = mark;
        for (k = 0; k < NICES; k++)
        {
            sprintf(sub_text[i][k + 1], "  %-16s %3d ", nice_name[k], nice_value[k]);
            sub_tree[i][k + 1].ob_state = p->nice == nice_value[k] ? OS_CHECKED : 0;
        }
        strcpy(sub_text[i][S_PAUSE], p->state == 'T' ? "  Go on" : "  Pause");
        strcpy(sub_text[i][S_QUIT], "  Quit");
        strcpy(sub_text[i][S_KILL], "  Kill...");
    }
}

/* ------------------------------------------------------------------ */
/* What the menu does                                                  */
/* ------------------------------------------------------------------ */

static void set_nice(const PROC *p, short to)
{
    int i, ok = 0;

    if (nspr)                           /* with all its threads */
    {
        for (i = 0; i < nspr; i++)
            if (spr[i].tgid == p->pid && Prenice(spr[i].pid, (short)(to - spr[i].nice)) >= -20)
                ok = 1;
    }
    else
        ok = Prenice(p->pid, (short)(to - p->nice)) >= -20;
    if (!ok)
        form_alert(1, "[1][The kernel did not|change its priority.][ OK ]");
}

/* a GEM program is asked, as the desktop does before a shutdown; others get a signal */
static void quit_it(const PROC *p)
{
    short id = appl_find((const char *)(0xFFFF0000L | (unsigned short)p->pid)), msg[8];

    if (id >= 0)
    {
        memset(msg, 0, sizeof msg);
        msg[0] = AP_TERM;
        msg[1] = ap_id;
        msg[5] = AP_TERM;
        if (appl_write(id, 16, msg))
            return;
    }
    Pkill(p->pid, SIG_TERM);
}

static void kill_it(const PROC *p)
{
    char s[120];

    sprintf(s, "[2][Kill %s?| |What it has not saved is lost.][ Kill | Cancel ]", p->name);
    if (form_alert(2, s) == 1)
        Pkill(p->pid, SIG_KILL);
}

static void show_menu(void)
{
    MENU m, r;
    GRECT w;
    unsigned long t0, all, sum = 0;
    long idle0, idle;
    PROC *p, *q;
    short x, y;
    int i, k;

    graf_mouse(BUSYBEE, NULL);
    if (!scan())
    {
        graf_mouse(ARROW, NULL);
        form_alert(1, "[1][This system does not tell|which program uses|the processor.][ OK ]");
        return;
    }
    memcpy(was, now, nnow * sizeof *now);
    nwas = nnow;
    t0 = clock_all(&idle0);
    evnt_timer(LOOK_MS);
    all = clock_all(&idle) - t0;
    if (!scan())
        nnow = 0;
    graf_mouse(ARROW, NULL);

    for (i = k = 0; i < nnow; i++)
    {
        p = &now[i];
        q = find(was, nwas, p->pid);
        p->used = q && p->ticks > q->ticks ? p->ticks - q->ticks : 0;
        if (p->pid == 0 || p->pid == Pgetpid() || p->state == 'Z' || is_system(p->name))
        {
            if (p->pid)
                sum += p->used;
            continue;
        }
        sum += p->used;
        now[k++] = *p;
    }
    nnow = k;
    if (sum > all)                              /* on a busy machine it takes a while to look: the shares are still those of one whole */
        all = sum;
    for (i = 0; i < nnow; i++)                  /* in per cent of all processors */
        now[i].used = percent(now[i].used, all);
    qsort(now, nnow, sizeof *now, by_use);
    for (i = TOP; i < nnow; i++)                /* one that was set back may use nothing at all: it stays in the menu, or how would it come back */
        if (now[i].nice >= 10)
        {
            now[TOP - 1] = now[i];
            break;
        }
    fill_menus(percent(idle >= 0 && all > (unsigned long)(idle - idle0) ? all - (idle - idle0) : idle >= 0 ? 0 : sum, all));

    /* above the window or below it, wherever there is room */
    wind_get(win, WF_CURRXYWH, &w.g_x, &w.g_y, &w.g_w, &w.g_h);
    x = w.g_x;
    if (x + main_tree->ob_width > desk.g_x + desk.g_w - 4)
        x = desk.g_x + desk.g_w - 4 - main_tree->ob_width;
    if (x < desk.g_x + 2)
        x = desk.g_x + 2;
    y = w.g_y + w.g_h + 2;
    if (y + main_tree->ob_height > desk.g_y + desk.g_h - 4)
        y = w.g_y - main_tree->ob_height - 4;
    if (y < desk.g_y + 2)
        y = desk.g_y + 2;
    y += main_tree[M_PROC].ob_y;                /* the AES puts that one there */
    if (!nnow)
        return;

    memset(&m, 0, sizeof m);
    memset(&r, 0, sizeof r);
    m.mn_tree = main_tree;
    m.mn_item = M_PROC;
    wind_update(BEG_UPDATE);            /* nobody draws over it, or takes the click for his own */
    wind_update(BEG_MCTRL);
    k = menu_popup(&m, x, y, &r);
    wind_update(END_MCTRL);
    wind_update(END_UPDATE);
    if (!k)
        return;
    for (i = 0; i < TOP && r.mn_tree != sub_tree[i]; i++)
        ;
    if (i >= nnow || i == TOP)
        return;
    p = &now[i];
    k = r.mn_item;
    if (k >= 1 && k <= NICES)
        set_nice(p, nice_value[k - 1]);
    else if (k == S_PAUSE)
        Pkill(p->pid, p->state == 'T' ? SIG_CONT : SIG_STOP);
    else if (k == S_QUIT)
        quit_it(p);
    else if (k == S_KILL)
        kill_it(p);
}

/* ------------------------------------------------------------------ */
/* The window                                                          */
/* ------------------------------------------------------------------ */

static void box(short colour, short x, short y, short w, short h)
{
    short p[4];

    vsf_color(vh, colour);
    p[0] = x;
    p[1] = y;
    p[2] = x + w - 1;
    p[3] = y + h - 1;
    vr_recfl(vh, p);
}

/* a processor, seen from above */
static void draw(const GRECT *w)
{
    short low = char_h < 16 ? 2 : 1;            /* flat pixels: half as high */
    short x = w->g_x + (w->g_w - 32) / 2, y = w->g_y + (w->g_h - 32 / low) / 2, i, d;

    vswr_mode(vh, MD_REPLACE);
    vsf_interior(vh, FIS_SOLID);
    vsf_perimeter(vh, 0);
    box(G_WHITE, w->g_x, w->g_y, w->g_w, w->g_h);
    for (i = 0; i < 5; i++)
    {
        box(G_BLACK, x + 6 + i * 5, y, 2, 32 / low);
        box(G_BLACK, x, y + (6 + i * 5) / low, 32, 2 / low);
    }
    box(G_BLACK, x + 4, y + 4 / low, 24, 24 / low);
    vswr_mode(vh, MD_TRANS);
    vst_color(vh, G_WHITE);
    vst_height(vh, 4, &d, &d, &d, &d);
    v_gtext(vh, x + 7, y + 13 / low + (low == 1 ? 5 : 2), "CPU");
}

static void redraw(const GRECT *area)
{
    GRECT r, w;
    short p[4], x2, y2;

    wind_update(BEG_UPDATE);
    graf_mouse(M_OFF, NULL);
    wind_get(win, WF_WORKXYWH, &w.g_x, &w.g_y, &w.g_w, &w.g_h);
    wind_get(win, WF_FIRSTXYWH, &r.g_x, &r.g_y, &r.g_w, &r.g_h);
    while (r.g_w > 0 && r.g_h > 0)
    {
        x2 = r.g_x + r.g_w < area->g_x + area->g_w ? r.g_x + r.g_w : area->g_x + area->g_w;
        y2 = r.g_y + r.g_h < area->g_y + area->g_h ? r.g_y + r.g_h : area->g_y + area->g_h;
        p[0] = r.g_x > area->g_x ? r.g_x : area->g_x;
        p[1] = r.g_y > area->g_y ? r.g_y : area->g_y;
        p[2] = x2 - 1;
        p[3] = y2 - 1;
        if (p[0] <= p[2] && p[1] <= p[3])
        {
            vs_clip(vh, 1, p);
            draw(&w);
        }
        wind_get(win, WF_NEXTXYWH, &r.g_x, &r.g_y, &r.g_w, &r.g_h);
    }
    vs_clip(vh, 0, p);
    graf_mouse(M_ON, NULL);
    wind_update(END_UPDATE);
}

/* where it was the last time; else at the bottom left */
static void place(GRECT *o, int save)
{
    static short at[2];
    char s[24];
    long fd;

    if (save)
    {
        if (o->g_x == at[0] && o->g_y == at[1])
            return;
        fd = Fcreate("FPRIO.INF", 0);
        if (fd < 0)
            return;
        sprintf(s, "%d %d\r\n", o->g_x, o->g_y);
        Fwrite((short)fd, (long)strlen(s), s);
        Fclose((short)fd);
        return;
    }
    at[0] = desk.g_x + 8;
    at[1] = desk.g_y + desk.g_h - o->g_h - 8;
    fd = Fopen("FPRIO.INF", 0);
    if (fd >= 0)
    {
        long n = Fread((short)fd, (long)sizeof s - 1, s);
        char *e;

        Fclose((short)fd);
        s[n > 0 ? n : 0] = 0;
        at[0] = (short)atoi(s);
        e = strchr(s, ' ');
        at[1] = e ? (short)atoi(e) : 0;
        if (at[0] < desk.g_x || at[0] + 16 > desk.g_x + desk.g_w)
            at[0] = desk.g_x + 8;
        if (at[1] < desk.g_y || at[1] + 16 > desk.g_y + desk.g_h)
            at[1] = desk.g_y + desk.g_h - o->g_h - 8;
    }
    o->g_x = at[0];
    o->g_y = at[1];
}

int main(void)
{
    short in[11], wo[57], msg[8], d, x, y, b, ks, key, ev, i, done = 0;
    GRECT o, w;

    ap_id = appl_init();
    if (ap_id < 0)
        return 1;
    if (aes_global[0] >= 0x400)
        shel_write(9, 1, 0, NULL, NULL);    /* we know AP_TERM: whoever wants us to end can say so */
    graf_mouse(ARROW, NULL);
    d = graf_handle(&char_w, &char_h, &x, &y);
    for (i = 0; i < 10; i++)
        in[i] = 1;
    in[10] = 2;
    vh = d;
    v_opnvwk(in, &vh, wo);
    if (!vh)
    {
        appl_exit();
        return 1;
    }
    wind_get(0, WF_WORKXYWH, &desk.g_x, &desk.g_y, &desk.g_w, &desk.g_h);
    if (gl_ap_version < 0x330 || !make_menus())
    {
        form_alert(1, "[1][Fprio needs an AES with|pop-up menus: MultiTOS 4.1|or SpriNT.][ OK ]");
        v_clsvwk(vh);
        appl_exit();
        return 1;
    }
    menu_register(ap_id, "  Fprio");

    w.g_x = w.g_y = 0;
    w.g_w = 9 * char_w;
    w.g_h = char_h < 16 ? 20 : 40;
    wind_calc(WC_BORDER, KIND, w.g_x, w.g_y, w.g_w, w.g_h, &o.g_x, &o.g_y, &o.g_w, &o.g_h);
    place(&o, 0);
    win = wind_create(KIND, o.g_x, o.g_y, o.g_w, o.g_h);
    if (win < 0)
    {
        v_clsvwk(vh);
        appl_exit();
        return 1;
    }
    wind_set_str(win, WF_NAME, "Fprio");
    wind_set(win, WF_BEVENT, 1, 0, 0, 0);       /* a click works without topping it first */
    wind_open(win, o.g_x, o.g_y, o.g_w, o.g_h);

    while (!done)
    {
        ev = evnt_multi(MU_MESAG | MU_BUTTON | MU_KEYBD, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                        msg, 0L, &x, &y, &b, &ks, &key, &d);
        if (ev & MU_MESAG)
            switch (msg[0])
            {
            case WM_REDRAW:
                redraw((GRECT *)&msg[4]);
                break;
            case WM_TOPPED:
                wind_set(win, WF_TOP, 0, 0, 0, 0);
                break;
            case WM_MOVED:
                wind_set(win, WF_CURRXYWH, msg[4], msg[5], msg[6], msg[7]);
                break;
            case WM_CLOSED:
            case AP_TERM:
                done = 1;
                break;
            }
        if (ev & MU_KEYBD)
        {
            if ((key & 0xff) == 17)
                done = 1;
            else if ((key & 0xff) == ' ' || (key & 0xff) == 13)
                show_menu();
        }
        if ((ev & MU_BUTTON) && !done)
        {
            wind_get(win, WF_WORKXYWH, &w.g_x, &w.g_y, &w.g_w, &w.g_h);
            if (wind_find(x, y) == win && x >= w.g_x && y >= w.g_y && x < w.g_x + w.g_w && y < w.g_y + w.g_h)
                show_menu();
            else
                evnt_button(1, 1, 0, &x, &y, &b, &ks);
        }
    }

    wind_get(win, WF_CURRXYWH, &o.g_x, &o.g_y, &o.g_w, &o.g_h);
    place(&o, 1);
    wind_close(win);
    wind_delete(win);
    for (i = 0; i < TOP; i++)
        menu_attach(2, main_tree, M_PROC + i, &sub_menu[i]);
    v_clsvwk(vh);
    appl_exit();
    return 0;
}
