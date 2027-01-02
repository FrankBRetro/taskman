/* The page "Performance": meters, graphs and figures on one page. Copyright (c) 2027 Francis C Bullen. SPDX-License-Identifier: MIT (see LICENSE) */
#include "TASKMAN.H"
#include <draw.h>

int kernel_times = 1, show_details = 1, show_figures = 1;
static int th;                                  /* how high a line of text is */

enum { STEP = 2, GAP = 6 };

/* a frame with its title in the upper line; what is inside comes back in the last four */
static void group(const char *title, int x, int y, int w, int h, int *ix, int *iy, int *iw, int *ih)
{
    int top = y + th / 2, t = draw_text_width(title), i;
    for (i = draw_colours() > 4 ? 1 : 0; i >= 0; i--)           /* a line that is cut into the grey: light below the dark one */
    {
        draw_color(i ? WHITE : draw_colours() > 4 ? DARK_GREY : BLACK);
        draw_line(x + i, top + i, x + i, y + h - 2 + i);
        draw_line(x + i, y + h - 2 + i, x + w - 2 + i, y + h - 2 + i);
        draw_line(x + w - 2 + i, y + h - 2 + i, x + w - 2 + i, top + i);
        draw_line(x + i, top + i, x + 5, top + i);
        if (t + 16 < w)
        {
            draw_line(x + t + 11, top + i, x + w - 2 + i, top + i);
        }
    }
    draw_color(BLACK);
    draw_text(x + 8, y, title);
    *ix = x + 8;
    *iy = y + th + 2;
    *iw = w - 16;
    *ih = h - th - 8;
}

/* One or two curves on a dark ground with a net, the newest sample at the right. The net goes along with them */
static void curves(int x, int y, int w, int h, const short *all, const short *more, const short *kernel, int color)
{
    int i, k, n = (w - 2) / STEP, xy[128], m, which, before;
    if (w < 8 || h < 8)
    {
        return;
    }
    draw_color(BLACK);
    draw_box(x, y, w, h);
    draw_color(draw_colours() > 4 ? DARK_GREEN : WHITE);
    for (i = 1; i < 4 && draw_colours() > 4; i++)
    {
        draw_line(x, y + h * i / 4, x + w - 1, y + h * i / 4);
    }
    for (i = w - 1 - at * STEP % 24; i > 0 && draw_colours() > 4; i -= 24)
    {
        draw_line(x + i, y, x + i, y + h - 1);
    }
    n = n > samples ? samples : n;
    for (which = kernel ? 0 : 1; which < 2; which++)
    {
        draw_color(draw_colours() < 8 ? WHITE : which ? color : RED);
        for (i = m = 0, before = -1; i < n; i++)
        {
            long v;
            k = (at - 1 - i + 2 * PAST) % PAST;
            v = which ? all[k] + (more ? more[k] : 0) : kernel[k];
            v = v > 1000 ? 1000 : v;
            v = y + h - 2 - v * (h - 3) / 1000;
            if (m > 2 && v == before && xy[m - 3] == v)         /* a level part is one line */
            {
                xy[m - 2] = x + w - 2 - i * STEP;
                continue;
            }
            xy[m++] = x + w - 2 - i * STEP;
            xy[m++] = before = (int)v;
            if (m == 126)
            {
                draw_lines(m / 2, xy);
                xy[0] = xy[m - 2];
                xy[1] = xy[m - 1];
                m = 2;
            }
        }
        if (m > 2)
        {
            draw_lines(m / 2, xy);
        }
    }
}

static void meter(const char *title, int x, int y, int w, int h, int low, int all, int second, int color, const char *below)
{
    int ix, iy, iw, ih, n;
    group(title, x, y, w, h, &ix, &iy, &iw, &ih);
    draw_color(BLACK);
    draw_box(ix, iy, iw, ih);
    n = (ih - th - 8) / 4;
    if (n > 2)
    {
        int wide = iw - 16 > 40 ? 40 : iw - 16;
        if (second >= 0)                        /* two columns: the second one is blue */
        {
            lamps(ix + (iw - wide) / 2, iy + 1 + n * 4, wide / 2 - 1, n, low, all, color);
            lamps(ix + (iw - wide) / 2 + wide / 2 + 1, iy + 1 + n * 4, wide / 2 - 1, n, 0, second, CYAN);
        }
        else
        {
            lamps(ix + (iw - wide) / 2, iy + 1 + n * 4, wide, n, low, all, color);
        }
    }
    draw_color(draw_colours() > 4 ? GREEN : WHITE);
    draw_text(ix + (iw - draw_text_width(below)) / 2, iy + ih - th - 1, below);
}

/* figures with what they are: as many lines as fit */
static void line(const char *what, const char *much, int x, int *y, int w, int end)
{
    if (*y + th <= end)
    {
        draw_text(x, *y, what);
        draw_text(x + w - draw_text_width(much), *y, much);
    }
    *y += th + 1;
}

static void count(const char *what, long v, int x, int *y, int w, int end)
{
    char b[16];
    sprintf(b, "%ld", v);
    line(what, b, x, y, w, end);
}

static void histories(int x, int y, int w, int h)
{
    int ix, iy, iw, ih, i, columns = ncpus <= 4 ? ncpus : best_columns(w, h), rows;
    group("CPU usage, as time goes by", x, y, w, h, &ix, &iy, &iw, &ih);
    columns = columns * 24 > iw ? 1 : columns;
    rows = (ncpus + columns - 1) / columns;
    for (i = 0; i < ncpus; i++)
    {
        int cw = iw / columns, ch = ih / rows;
        if (cpus[i].past_user)
        {
            curves(ix + i % columns * cw, iy + i / columns * ch, cw - (columns > 1 ? 3 : 0), ch - (rows > 1 ? 3 : 0), cpus[i].past_user, cpus[i].past_sys, kernel_times ? cpus[i].past_sys : NULL, GREEN);
        }
    }
}

void on_perf_draw(FORM *f, CONTROL *c)
{
    GRECT r;
    int ix, iy, iw, ih, i, y, side, high, low, n = 0, threads = 0, groups, w, x, lines;
    char b[40], t[12];
    static long peak;
    (void)f;
    ctl_rect(c, &r);
    th = draw_text_height();
    for (i = 0; i < nprocs; i++)
    {
        n += !procs[i].owner;
        threads += procs[i].owner ? 1 : procs[i].threads > 1 ? 0 : 1;
    }
    for (i = 0; i < nprocs; i++)                /* the first thread of those that have more */
    {
        threads += !procs[i].owner && procs[i].threads > 1;
    }
    peak = mem_all - mem_free + nat_all - nat_free > peak ? mem_all - mem_free + nat_all - nat_free : peak;

    lines = show_details || nat_all ? 5 : show_figures && nfigures > 3 ? nfigures : 3;
    low = (lines + 1) * (th + 1) + 12;
    low = r.h - low < 2 * (3 * th + 20) ? 0 : low;      /* no room for the figures: only the graphs */
    high = (r.h - low - 4) / 2;
    side = 11 * draw_text_width("0");
    side = side > r.w / 4 ? r.w / 4 : side;

    permille(all_user + all_sys, t);
    sprintf(b, "%s%%", t);
    meter("CPU", 2, 0, side, high - 2, kernel_times ? all_sys : 0, all_user + all_sys, -1, GREEN, b);
    histories(side + GAP, 0, r.w - side - GAP - 2, high - 2);
    sprintf(b, mem_all > 9999 ? "%ld MB" : "%ld KB", (mem_all - mem_free + nat_all - nat_free) / (mem_all > 9999 ? 1024 : 1));
    meter("Memory", 2, high, side, high - 2, 0, past_mem[(at + PAST - 1) % PAST], nat_all ? past_nat[(at + PAST - 1) % PAST] : -1, GREEN, b);
    if (nat_all)                                /* what programs for the 68030 share, and what native ones have beside it */
    {
        w = (r.w - side - GAP - 2) / 2;
        group("32-bit programs: memory", side + GAP, high, w - GAP, high - 2, &ix, &iy, &iw, &ih);
        curves(ix, iy, iw, ih, past_mem, NULL, NULL, GREEN);
        group("64-bit programs: memory", side + GAP + w, high, w, high - 2, &ix, &iy, &iw, &ih);
        curves(ix, iy, iw, ih, past_nat, NULL, NULL, CYAN);
    }
    else
    {
        group("Memory in use, as time goes by", side + GAP, high, r.w - side - GAP - 2, high - 2, &ix, &iy, &iw, &ih);
        curves(ix, iy, iw, ih, past_mem, NULL, NULL, GREEN);
    }
    if (!low)
    {
        return;
    }

    groups = 2 + (show_details != 0) + (show_figures && nfigures);
    while (groups > 2 && (r.w - 4) / groups < 17 * draw_text_width("0"))
    {
        groups--;
    }
    w = (r.w - 2) / groups;
    x = 2;
    y = 2 * high;
    group("Totals", x, y, w - GAP, low, &ix, &iy, &iw, &ih);
    count("Programs", n, ix, &iy, iw, y + low);
    count("Threads", threads, ix, &iy, iw, y + low);
    count("Processors", ncpus, ix, &iy, iw, y + low);
    x += w;
    group("Memory (KB)", x, y, w - GAP, low, &ix, &iy, &iw, &ih);
    count(nat_all ? "32-bit" : "All", mem_all, ix, &iy, iw, y + low);
    count(nat_all ? " free" : "Free", mem_free, ix, &iy, iw, y + low);
    if (nat_all)
    {
        count("64-bit", nat_all, ix, &iy, iw, y + low);
        count(" free", nat_free, ix, &iy, iw, y + low);
    }
    count("Most used", peak, ix, &iy, iw, y + low);
    x += w;
    i = 2;
    if (show_details && i < groups)             /* its name in as many lines as it takes */
    {
        const char *s = processor;
        group("Processor", x, y, w - GAP, low, &ix, &iy, &iw, &ih);
        while (*s && iy + th <= y + low)
        {
            int k = 0, fits = 0;
            while (s[k])
            {
                for (k++; s[k] && s[k] != ' ' && s[k] != '\n'; k++)
                {
                }
                if (fits && draw_textn_width(s, k) > iw)
                {
                    break;
                }
                fits = k;
                if (s[k] == '\n')
                {
                    break;
                }
            }
            while (draw_textn_width(s, fits) > iw && fits > 1)
            {
                fits--;
            }
            draw_textn(ix, iy, s, fits);
            iy += th + 1;
            for (s += fits; *s == ' ' || *s == '\n'; s++)
            {
            }
        }
        x += w;
        i++;
    }
    if (show_figures && nfigures && i < groups)
    {
        group("Kernel", x, y, w - GAP, low, &ix, &iy, &iw, &ih);
        for (i = 0; i < nfigures; i++)
        {
            line(figures[i][0], figures[i][1], ix, &iy, iw, y + low);
        }
    }
}
