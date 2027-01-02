# TaskMan for SpriNTtoMac

The task manager for [SpriNTtoMac](https://github.com/FrankBRetro/SpriNTtoMac), with an interface made with SpIDE from the [spasm](https://github.com/FrankBRetro/spasm)
project. It also runs under SpriNT on an Atari, MultiTOS, FreeMiNT and MagiC. It is a program of its own: the TaskMan in the folder above, which is smaller, is as it was, and shares no code with this one.

![The five windows](docs/processes.png)

It works as the other TaskMan does, with the same five windows:

- **Task Manager**: the programs, with *CPU* and *Memory*. A click on a column's head sorts by it. *Find* shows only the names with that text in them.
- The page *Files and Network* tells what each program has read and written since it was started, what came from the network and went to it, how many files it has open and what it waits for.
  *Kind*, on the page *CPU*, is the processor that the program is made for: 68030, or ARM64 for one in the Mac's own code. The memory of those, which is the Mac's, is in their figure too.
  These figures come from SpriNTtoMac (`U:\KERN\<number>\IO`); other systems have a dash there.
- **CPU** and **CPU History**: how busy the processors are, now and before. Red is the kernel, blue are the programs. With room enough there is a graph for each of the Mac's processors
  that SpriNT uses.
- **Memory** and **Memory History**: how much is in use.
- Closing a window only hides it, and the *View* menu shows it again, or all of them. The program remembers which are open and where.

![Priority](docs/priority.png)

- **Threads** are listed below their program, with their own state, share, time and priority; the program shows the sum. *runs, 3* is the number of the processor, as in the graphs. *View > Threads* (^T) leaves
  them out. The priority can be set for a single thread; *Stop* and *Kill* always mean the whole program.
- **Stop** asks the picked programs to end, **Kill** ends them after a question, the arrows give them more or less of the processor. Several can be picked, with Shift or Control.
- **Process > Priority...** sets it by name, in the four classes of SpriNT's scheduler, the SpriNTer: *Real time*, *Display*, *Normal* and *Low*, or as any number from -20 to 20.
  All threads of the program get it. Under MiNT and MultiTOS these are only numbers, and the list shows them as such.
- *Hold the display* stops the clock, so that one can read. When the window is an icon, its title still tells the load.
- Everything works with the keyboard, and *Window > Theme...* has the looks of other systems. 
- **Window > Background** says how much of this program's windows is solid on SpriNTtoMac: 90, 80, 65 or 50 %, or all of it. The lists and graphs are see-through too then; text and
  curves stay solid. *As set* takes what SpriNTtoMac or *Theme...* says for all programs, as before. It is kept in `TASKMAN.INF`.

All figures come from SpriNT's texts below `U:\KERN` and its list of processes and threads: nothing is read out of the kernel's memory.

**Under MultiTOS, FreeMiNT and MagiC** the programs come from `U:\PROC` (`OTHERS.C`). There are no threads to show. MiNT's times, states and priorities are in its process records. MagiC has
neither times nor priorities: with MShell's `MCPU.PRG` running the shares are measured, else that column has a dash.

## Build

    make          TASKMAN.PRG, with spcc and spasm from ../../spasm
    make test     on the simulated Atari, with a made-up U:\KERN

## Scripts

The STREX port is `TASKMAN.1`, with the commands of the other TaskMan (`CPU`, `SAMPLE`, `MEM`, `TASKS`, `TASKCPU`, `RATE`, `WATCH`, `WATCHINFO`, `UNWATCH`), and `CPUS`, a line for each
processor, `THREADS name`, `STOP pid` and `KILL pid`. `MEM` gives KB here. The top of `PORT.C` has them all.

MIT licence, Copyright (c) 2026 Francis C Bullen: see `../LICENSE`.
