/* The graphs. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "TASKMAN.H"
#include <draw.h>

enum { STEP = 2 };                              /* how wide a sample is */

/* the last samples, the newest on the right: low, and high on top of it */
static void graph(int x, int y, int w, int h, const short *low, const short *high, int low_color, int high_color)
{
    int i, m, n = (w - 2) / STEP;
    if (!see_through())
    {
        draw_color(WHITE);
        draw_box(x, y, w, h);
    }
    draw_color(LIGHT_GREY);
    for (i = 1; i < 4; i++)
    {
        draw_line(x, y + h * i / 4, x + w - 1, y + h * i / 4);
    }
    n = n > samples ? samples : n;
    for (i = 0; i < n; i = m)                   /* samples of the same height are one box: that is much quicker on an ST */
    {
        int k = (at - 1 - i + 2 * PAST) % PAST, a = (long)low[k] * (h - 2) / 1000, b = high ? (long)high[k] * (h - 2) / 1000 : 0, left;
        for (m = i + 1; m < n; m++)
        {
            k = (at - 1 - m + 2 * PAST) % PAST;
            if ((long)low[k] * (h - 2) / 1000 != a || (high ? (long)high[k] * (h - 2) / 1000 : 0) != b)
            {
                break;
            }
        }
        left = x + w - 1 - m * STEP;
        if (a)
        {
            draw_color(low_color);
            draw_box(left, y + h - 1 - a, (m - i) * STEP, a);
        }
        if (b)
        {
            draw_color(high_color);
            draw_box(left, y + h - 1 - a - b, (m - i) * STEP, b);
        }
    }
    draw_color(BLACK);
    draw_frame(x, y, w, h);
}

/* how many graphs beside each other: what makes each about twice as wide as high */
int best_columns(int wide, int high)
{
    int c, best = 1, good = 0;
    for (c = 1; c <= ncpus; c++)
    {
        int w = wide / c, h = high / ((ncpus + c - 1) / c) * 2, v = w < h ? w : h;
        if (v > good)
        {
            good = v;
            best = c;
        }
    }
    return best;
}

/* each processor has its graph if there is room at all; otherwise there is one for all together */
void on_cpu_draw(FORM *f, CONTROL *c)
{
    static short user[PAST], sys[PAST];
    GRECT r;
    int i, k, columns, rows, w, h, names, text = draw_text_height() + 2;
    char b[60], t[12], u[12];
    (void)f;
    ctl_rect(c, &r);
    columns = ncpus < 2 ? 1 : ncpus <= 4 ? 2 : best_columns(r.w - 4, r.h - 4);
    rows = (ncpus + columns - 1) / columns;
    w = (r.w - 4) / columns;
    h = (r.h - 4) / rows;
    names = ncpus <= 4 ? h >= text + 24 && w >= 12 * draw_text_width("0") : h >= text + 18 && w >= 9 * draw_text_width("0");      /* with many only the graphs */
    if (ncpus > 1 && (h < 12 || w < 16 || (!names && ncpus <= 4)))        /* a few: rather one with its numbers */
    {
        for (k = 0; k < PAST; k++)
        {
            long a = 0, z = 0;
            for (i = 0; i < ncpus && cpus[i].past_user; i++)
            {
                a += cpus[i].past_user[k];
                z += cpus[i].past_sys[k];
            }
            user[k] = a / ncpus;
            sys[k] = z / ncpus;
        }
        sprintf(b, "User %s%%  Kernel %s%%", permille(all_user, t), permille(all_sys, u));
        draw_text(4, 2, b);
        graph(4, 2 + text, r.w - 10, r.h - text - 8, sys, user, RED, BLUE);
        return;
    }
    for (i = 0; i < ncpus; i++)
    {
        int x = 4 + i % columns * w, y = 2 + i / columns * h;
        CPU *p = &cpus[i];
        if (!p->past_user)
        {
            continue;
        }
        if (!names)
        {
            graph(x, y, w - 3, h - 3, p->past_sys, p->past_user, RED, BLUE);
            continue;
        }
        sprintf(b, "%d: %s %%", i + 1, permille(p->now_user + p->now_sys, t));
        draw_text(x, y, b);
        if (h > text + 8)
        {
            graph(x, y + text, w - 6, h - text - 4, p->past_sys, p->past_user, RED, BLUE);
        }
    }
}

void on_mem_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    int text = draw_text_height() + 2;
    char b[80];
    (void)f;
    ctl_rect(c, &r);
    if (nat_all)                                /* two kinds: what programs for the 68030 share, and what native ones may have of the Mac's */
    {
        int k, h = (r.h - 6) / 2;
        for (k = 0; k < 2; k++)
        {
            sprintf(b, k ? "64-bit: %ld MB free of %ld" : "32-bit: %ld MB free of %ld", (k ? nat_free : mem_free) / 1024, (k ? nat_all : mem_all) / 1024);
            if (draw_text_width(b) > r.w - 8)
            {
                sprintf(b, k ? "64-bit: %ld MB free" : "32-bit: %ld MB free", (k ? nat_free : mem_free) / 1024);
            }
            draw_text(4, 2 + k * h, b);
            if (h > text + 8)
            {
                graph(4, 2 + k * h + text, r.w - 10, h - text - 4, k ? past_nat : past_mem, NULL, k ? BLUE : DARK_GREEN, 0);
            }
        }
        return;
    }
    sprintf(b, "%ld MB free of %ld", mem_free / 1024, mem_all / 1024);
    draw_text(4, 2, b);
    graph(4, 2 + text, r.w - 10, r.h - text - 8, past_mem, NULL, DARK_GREEN, 0);
}

/* one column of n lamps, the lowest one at y */
void lamps(int x, int y, int w, int n, int low, int all, int color)
{
    int i, red = ((long)low * n + 500) / 1000, lit = ((long)all * n + 500) / 1000;
    for (i = 0; i < n; i++)
    {
        draw_color(i < red ? RED : i < lit ? color : LIGHT_GREY);
        draw_box(x, y - i * 4, w, 3);
    }
}

/* columns of lamps: red for the kernel, blue for programs, and the figure for all below them.  each: one for each processor */
static void meter(CONTROL *c, int low, int all, int color, int each)
{
    GRECT r;
    char b[16], t[12];
    int text, high, wide, left, n, i, step;
    ctl_rect(c, &r);
    text = r.h >= 3 * draw_text_height() + 12 ? draw_text_height() + 6 : 0;
    high = r.h - text - 8;
    wide = r.w - 12 > 6 * draw_text_width("0") ? 6 * draw_text_width("0") : r.w - 12;
    left = (r.w - wide) / 2;
    n = high / 4;
    step = each && ncpus > 1 ? (r.w - 6) / ncpus : 0;
    if (step > 6 * draw_text_width("0"))
    {
        step = 6 * draw_text_width("0");
    }
    if (step >= 3)
    {
        left = (r.w - step * ncpus + (step > 5 ? 2 : 1)) / 2;
        for (i = 0; i < ncpus; i++)
        {
            CPU *p = &cpus[i];
            lamps(left + i * step, 4 + high - 3, step - (step > 5 ? 2 : 1), n, p->now_sys, p->now_user + p->now_sys, color);
        }
    }
    else
    {
        lamps(left, 4 + high - 3, wide, n, low, all, color);
    }
    if (text)
    {
        sprintf(b, "%s%%", permille(all, t));
        draw_color(BLACK);
        draw_text((r.w - draw_text_width(b)) / 2, r.h - text + 1, b);
    }
}

/* a column for each kind of memory, with its name and its figure */
static void two_kinds(CONTROL *c, int shared, int native)
{
    GRECT r;
    char b[16], t[12];
    int k, text = draw_text_height(), low, n, wide;
    ctl_rect(c, &r);
    low = r.h >= 4 * text + 24 ? text + 4 : 0;  /* room for both lines of text */
    n = (r.h - 2 * low - 8) / 4;
    wide = (r.w - 4) / 2;
    for (k = 0; k < 2; k++)
    {
        int all = k ? native : shared, x = 2 + k * wide;
        lamps(x + 3, 4 + low + n * 4 - 4, wide - 6, n, 0, all, k ? BLUE : DARK_GREEN);
        draw_color(BLACK);
        if (low)
        {
            const char *name = k ? "64-bit" : "32-bit";
            if (draw_text_width("64-bit") + 4 > wide)
            {
                name = k ? "64" : "32";
            }
            draw_text(x + (wide - draw_text_width(name)) / 2, 2, name);
            sprintf(b, all < 100 ? "%s%%" : "%.2s%%", permille(all, t));
            if (all >= 1000)
            {
                strcpy(b, "100%");
            }
            draw_text(x + (wide - draw_text_width(b)) / 2, r.h - text - 1, b);
        }
    }
}

void on_cpum_draw(FORM *f, CONTROL *c)
{
    (void)f;
    meter(c, all_sys, all_user + all_sys, BLUE, 1);
}

void on_memm_draw(FORM *f, CONTROL *c)
{
    int k = (at + PAST - 1) % PAST;
    (void)f;
    if (nat_all)
    {
        two_kinds(c, past_mem[k], past_nat[k]);
        return;
    }
    meter(c, 0, past_mem[k], DARK_GREEN, 0);
}

static void amount(char *b, long kb)
{
    if (kb >= 10240000)
    {
        sprintf(b, "%ld GB", kb / 1048576);
    }
    else
    {
        sprintf(b, "%ld MB", kb / 1024);
    }
}

/* the bars below the list of the page Memory: how much of what is allowed has been taken */
void on_bars_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    int k, x, w, h = draw_text_height() + 2, n = nat_all ? 2 : 1;
    char b[40], s[16], t[16];
    (void)f;
    ctl_rect(c, &r);
    for (k = 0; k < n; k++)
    {
        long all = k ? nat_all : mem_all, used = all - (k ? nat_free : mem_free);
        int y = n > 1 ? k * (r.h / 2) : (r.h - h) / 2, in;
        draw_color(BLACK);
        draw_text(2, y + 1, k ? "64-bit" : n > 1 ? "32-bit" : "Memory");
        amount(s, used);
        amount(t, all);
        sprintf(b, "%s of %s", s, t);
        draw_text(r.w - draw_text_width(b) - 2, y + 1, b);
        x = 7 * draw_text_width("0") + 2;
        w = r.w - x - 21 * draw_text_width("0");
        if (w < 20)
        {
            continue;
        }
        draw_color(WHITE);
        draw_box(x, y + 1, w, h - 2);
        in = (long)part_of(used, all) * (w - 2) / 1000;
        if (used > 0 && in < 1)
        {
            in = 1;
        }
        draw_color(k ? BLUE : DARK_GREEN);
        draw_box(x + 1, y + 2, in, h - 4);
        draw_color(BLACK);
        draw_frame(x, y + 1, w, h - 2);
    }
}
