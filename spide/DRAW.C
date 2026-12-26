/* The graphs. Copyright (c) 2026 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "TASKMAN.H"
#include <draw.h>
#include <chart.h>

enum { STEP = 2 };                              /* how wide a sample is */

/* the last samples, the newest on the right: low, and high on top of it */
static void graph(int x, int y, int w, int h, const short *low, const short *high, int low_color, int high_color)
{
    int i, n = (w - 2) / STEP;
    draw_color(WHITE);
    draw_box(x, y, w, h);
    draw_color(LIGHT_GREY);
    for (i = 1; i < 4; i++)
    {
        draw_line(x, y + h * i / 4, x + w - 1, y + h * i / 4);
    }
    n = n > samples ? samples : n;
    for (i = 0; i < n; i++)
    {
        int k = (at - 1 - i + 2 * PAST) % PAST, left = x + w - 1 - (i + 1) * STEP, a = (long)low[k] * (h - 2) / 1000, b = high ? (long)high[k] * (h - 2) / 1000 : 0;
        if (a)
        {
            draw_color(low_color);
            draw_box(left, y + h - 1 - a, STEP, a);
        }
        if (b)
        {
            draw_color(high_color);
            draw_box(left, y + h - 1 - a - b, STEP, b);
        }
    }
    draw_color(BLACK);
    draw_frame(x, y, w, h);
}

void on_cpu_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    int i, columns, rows, w, h, text = draw_text_height() + 2;
    char b[40], t[12];
    (void)f;
    ctl_rect(c, &r);
    columns = ncpus < 2 ? 1 : ncpus > 8 && r.w > 700 ? 4 : 2;
    rows = (ncpus + columns - 1) / columns;
    w = (r.w - 4) / columns;
    h = (r.h - 4) / rows;
    for (i = 0; i < ncpus; i++)
    {
        int x = 4 + i % columns * w, y = 2 + i / columns * h;
        CPU *p = &cpus[i];
        if (!p->past_user)
        {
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
    sprintf(b, "%ld MB free of %ld", mem_free / 1024, mem_all / 1024);
    draw_text(4, 2, b);
    graph(4, 2 + text, r.w - 10, r.h - text - 8, past_mem, NULL, DARK_GREEN, 0);
}

static char *in_kb(long v, int brief, char *b)
{
    (void)brief;
    if (v >= 10240)
    {
        sprintf(b, "%ld MB", v / 1024);
    }
    else
    {
        sprintf(b, "%ld KB", v);
    }
    return b;
}

/* the eight that have the most */
void on_who_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    CHARTITEM item[8];
    int n = 0, i, k, most;
    (void)f;
    ctl_rect(c, &r);
    most = r.h / (draw_text_height() + 6);
    most = most > 8 ? 8 : most < 1 ? 1 : most;
    for (i = 0; i < nprocs; i++)
    {
        long kb = procs[i].mem / 1024;
        if (hide_system && is_system(&procs[i]))
        {
            continue;
        }
        for (k = n; k > 0 && item[k - 1].value < kb; k--)
        {
            if (k < most)
            {
                item[k] = item[k - 1];
            }
        }
        if (k < most)
        {
            item[k].name = procs[i].pid ? procs[i].name : "(kernel)";
            item[k].value = kb;
            item[k].mark = 0;
            item[k].color = DARK_GREEN;
            item[k].pattern = 0;
            n += n < most;
        }
    }
    chart_bars(NULL, r.w - 2, r.h - 2, item, n, in_kb);
}
