# TaskMan, FLoad, FPulse and Fprio

GEM system monitors for the Atari ST, STE, TT and Falcon running
**MultiTOS** or **FreeMiNT**.

## TaskMan

A task manager in the style of a modern activity monitor.

- **Task Manager window** with two tabs:
  - **CPU**: process name, PID, PPID, nice level, state, % CPU, CPU time and memory
  - **Memory**: memory, % of RAM, text/data/BSS sizes, ST or TT RAM, and memory protection mode
- Click a column header to sort, and click it again to reverse the order. The Sort menu offers the same choices.
- **Stop** (SIGTERM), **Kill** (SIGKILL) and **Nice...** for the selected process. Double-click a row to set its nice level.
- **CPU** and **Memory** meter windows, and scrolling **CPU History** (kernel and user time) and **Memory History** (used and free) graphs.
- Meters and graphs can be iconified. The icon keeps showing live data, and its title shows the current figure, e.g. "CPU 42%".
- **View > Hide AES** leaves the AES and the ALERT accessory out of the list and the totals, so you can see what everything else is using.
- **Light and dark themes.** The startup theme follows the system palette. In 2- to 256-colour modes TaskMan uses the system palette as it is and never changes it. Each colour is the nearest existing one that still contrasts with its background. True-colour modes get exact colours.
- Sample rate from 0.5 to 20 seconds (Rate menu). Any window can be hidden or shown from the View menu.

**Under SpriNT**, which has threads, each program's threads are listed below it, with their own state, nice level, % CPU and time; the program shows the sum. **View > Threads** leaves them out. Nice works on one thread or, for a program, on all of its threads; Stop and Kill always mean the whole program. The priority is shown as one of SpriNT's four classes, *Low*, *Normal*, *Display* and *Real time*. TaskMan finds out by itself: under MultiTOS, FreeMiNT and MagiC nothing is different.

All process information comes from `u:\proc`, so no `u:\kern` is needed. Kernel and user time come from each process's own accounting in the MiNT kernel.

Keys: `Ctrl+Q` quit, `Up`/`Down` select, `Delete` stop, `Tab` switch tab.

### STREX scripting (TaskMan 1.2)

TaskMan has a STREX port, `TASKMAN.1` (STREX is the Atari's ARexx), when
STREX's `REXXD.PRG` is running; without it, or with `STREX=OFF` in the
environment, TaskMan runs as before. Figures are percentages with one
decimal; under MagiC they come from the sampler, as in the windows.

| Command | RESULT |
|---|---|
| `CPU` | `"total programs kernel"` from the last sample |
| `SAMPLE` | takes a sample now; as `CPU` |
| `MEM` | `"used% freeST freeTT"` (free in bytes) |
| `TASKS` | `"pid name cpu;pid name cpu;..."` |
| `THREADS name\|pid` | `"tid name state cpu nice;..."`, the program itself first (its CPU with all threads); one entry without SpriNT |
| `TASKCPU name\|pid` | a program's CPU now (all its processes); rc 10 if not running |
| `RATE [ms]` | the sample period (100-10000 ms); RESULT the period |
| `WATCH name\|pid` | from now on, adds up a program's CPU and memory at every sample (four at a time) |
| `WATCHINFO name` | `"samples average peak all memavg mempeak memall mempeakall"`: the program's CPU average and peak, and all programs' CPU average (%); the program's memory, average and peak (KB); all memory in use, average and peak (%) |
| `UNWATCH name` | as `WATCHINFO`, then stops watching |
| `ICONIFY` | puts every window out of the way: the meters and graphs iconified (AES 4.1, MagiC, XaAES), the task list (and every window, where the AES can't iconify) closed |
| `UNICONIFY` | brings back just the windows `ICONIFY` put away |
| `VERSION`, `QUIT` | |

`strex/TMWATCH.REX` watches a program for a number of seconds; the STREX
SDK's `WORKFLOW.REX` hands TaskMan's figures to Fbench for its report.

## FLoad

A GEM take on X11 `xload`: a resizable window with a scrolling CPU graph and the load average drawn as a horizontal line.

- On FreeMiNT it reads `u:\kern\stat`, which gives a user/system split, and `Suptime()` for the load average.
- On MultiTOS, which has no `u:\kern`, it measures CPU use with a low-priority idle-meter thread. The line then shows 1, 5 and 15 minute averages of CPU busy time.
- The title bar shows which data sources were found.

Usage: `fload.app [-i seconds] [-n]`. `-n` turns off the idle meter.

## FPulse

**CPU** and **Memory** in one resizable window, in two views (View menu):

- **Bars** (the default): two vertical segmented bars side by side in square housings, CPU in blue with kernel (system) time in red at the bottom, and Memory in green, each with its percentage underneath.
- **VU Meters**: two analogue VU meters, each with a heading such as "CPU 70%", a thin red second needle on the CPU meter for kernel time, a scale from 0 to 100 with a red zone from 80, and a detail line showing the user/system split or memory used out of the total. They sit side by side, or stacked when the window is taller than it is wide.
- The window opens in the bottom-right corner of the screen showing only the meters. Click it to bring up the title bar and gadgets for moving or resizing; they hide again when another window takes the focus. Turn this off with View > Hide Window Bars.
- **View > Hide AES** (on by default) counts the CPU time of the AES and the ALERT accessory as idle, so the meter shows what your programs are using.
- The Rate menu offers the same sample times as TaskMan, from 0.5 to 20 seconds.
- Colours follow the system palette (light or dark), as in TaskMan.
- The desk menu entry is **FPULSE**.

## Fprio

A small list of the five busiest programs with their share of the processor, for the corner of the screen. It looks every three seconds, which takes about 5 % of an 8 MHz ST. A click on it opens a menu with the same programs. Each has a submenu:

- its **nice level**, from *First* (-10) over *Normal* (0) to *When all is idle* (20), with a tick at the present one
  - under SpriNT its **class** instead, as the SpriNTer, SpriNT's scheduler, has them: *Real time*, *Display*, *Normal*, *Low*
- **Pause** and **Go on**
- **Quit**: a GEM program is asked to end, others get SIGTERM
- **Kill**, after a question

The kernel and the AES are not in the list. Under SpriNT a program counts with all of its threads, and the share is of all processors. The menu is also there with Space or Return, and `Ctrl+Q` quits. "Live window" in the menu, or the key `L`, turns the list into a small processor icon, and back. The icon **does nothing until you click it**: no timer, no sampling; then it looks for half a second first. Its place, and whether it is the list, are kept in `FPRIO.INF`.

It needs an AES with pop-up menus (MultiTOS 4.1, SpriNT) and a MiNT kernel; MagiC does not tell how much time a program has used.

## MagiC

All three programs also support **MagiC**, following the MagiC 6 developer documentation. MagiC has a `u:\proc` directory but keeps no CPU time or priority per process. So under MagiC the monitors measure CPU use by sampling, 200 times a second, which process is running. They use the same method as MSHELL's `ps` and `top`:

- **With MSHELL's `MCPU.PRG` installed** (resident, for example from the AUTO folder): the monitors read its counts through the `MCPU` cookie and install nothing themselves.
- **Otherwise:** they install their own sampler (`magsamp.h`, XBRA id `FMON`) on the 200 Hz system timer. It is shared by TaskMan, FPulse and FLoad and removed when the last of them quits. It lives in memory MagiC never frees, so a killed monitor can't leave the timer pointing at freed memory.
- **Idle:** in both cases, a tick counts as idle when MagiC's dispatcher has nothing to run (the AES ready list `act_appl` is empty). Otherwise it belongs to the running process (`act_pd`). This also works on MagicOnLinux, whose idle loop never executes STOP.

What each program shows:

- **TaskMan** lists every process with its PID, parent PID (from the basepage), memory, text/data/BSS sizes and a sampled **% CPU**. The totals are marked "sampled". Stop and Kill work. Nice is greyed out (MagiC has no priorities), and CPU time and state show "-".
- **FPulse** shows sampled CPU (user in blue, kernel in red) and memory.
- **FLoad** graphs sampled CPU, with averages of CPU busy as its load line.

If the timer can't be sampled, TaskMan and FPulse show CPU as **n/a**, and FLoad graphs memory in use instead.

On MultiTOS and FreeMiNT nothing changes: they keep using the kernel's own accounting.

## Download

Ready-built 68000 programs are in [`bin/`](bin):

- [`bin/taskman.app`](bin/taskman.app): TaskMan
- [`bin/fload.app`](bin/fload.app): FLoad
- [`bin/fpulse.app`](bin/fpulse.app): FPulse
- [`bin/fprio.app`](bin/fprio.app): Fprio

They run on the ST, STE, TT and Falcon under MultiTOS, FreeMiNT or
MagiC. Copy them to your system and run them. They are built with
libcmini; [`bin/THIRD-PARTY.txt`](bin/THIRD-PARTY.txt) lists the
libraries they contain and their licences.

## Building

You need the `m68k-atari-mint` cross toolchain (gcc and gemlib) and
[libcmini](https://github.com/freemint/libcmini), a small C library for
GEM programs. Built with libcmini, each program needs about a quarter of
the memory it does with MiNTLib.

Install libcmini once, in a `libcmini` folder next to this one (for
example `~/work/vibe/libcmini` beside `~/work/vibe/TASKMAN`):

```sh
cd ..                   # the folder that holds TASKMAN
git clone https://github.com/freemint/libcmini.git libcmini-src
cd libcmini-src
make
make PREFIX=$(cd .. && pwd)/libcmini install
```

Then, in this folder:

```sh
make                    # all three programs, 68000 code
make taskman            # TaskMan only
make fload              # FLoad only (built in FLOAD/)
make fpulse             # FPulse only (built in FPULSE/)
make fprio              # Fprio only (built in FPRIO/)
make CPU=-m68020-60     # 68020-68060
make CPU=-mcpu=5475     # FireBee / ColdFire
make LIBCMINI=/opt/libcmini   # libcmini installed somewhere else
make LIBCMINI=          # build with MiNTLib instead
```

If libcmini isn't found, the build uses MiNTLib and says so. Run
`make clean` after switching between them. With the ELF toolchain,
`make CROSS=m68k-atari-mintelf-` also drops unused functions. `build.mk`
lists all the build options.

## Licence

The code was written with an AI model, Anthropic's Claude, directed and tested by Francis C Bullen.

MIT. See [LICENSE](LICENSE).

The built programs in `bin/` also contain libcmini (LGPL 2.1), gemlib
(public domain) and the GCC runtime library. See
[bin/THIRD-PARTY.txt](bin/THIRD-PARTY.txt) for their licences and where
to get their source.
