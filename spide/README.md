# TaskMan for SpriNTtoMac

The task manager for [SpriNTtoMac](https://github.com/FrankBRetro/SpriNTtoMac), with an interface made with SpIDE from the [spasm](https://github.com/FrankBRetro/spasm)
project. It is a program of its own: the TaskMan in the folder above, for MultiTOS, FreeMiNT and MagiC, is as it was, and shares no code with this one.

![Processes](docs/processes.png)

![Processors](docs/processors.png)

- **Processes**: name, number, parent, state, share of one processor, time, memory and priority. A click on a column's head sorts by it. *Find* shows only the names with that text in
  them.
- **Processors**: a graph for each of the Mac's processors that SpriNT uses. Red is the kernel, blue are the programs.
- **Memory**: how much is in use, and who has the most.
- **Stop** asks the picked programs to end, **Kill** ends them after a question, the arrows give them more or less of the processor. Several can be picked, with Shift or Control.
- **Program > Priority...** sets it by name, as SpriNT's process menu does: *Real time*, *Urgent*, *Display*, *Normal*, *Low* and *Idle*, or any number from -20 to 20. All threads
  of the program get it. Numbers without a name are shown with their sign, such as +5.
- *Hold the display* stops the clock, so that one can read. When the window is an icon, its title still tells the load.
- Everything works with the keyboard, and *Window > Theme...* has the looks of other systems. Its windows are see-through as far as SpriNTtoMac or the user says.

All figures come from SpriNT's texts below `U:\KERN`: nothing is read out of the kernel's memory. Without SpriNT the program only says so.

## Build

    make          TASKMAN.PRG, with spcc and spasm from ../../spasm
    make test     on the simulated Atari, with a made-up U:\KERN

## Scripts

The STREX port is `TASKMAN.1`, with the commands of the other TaskMan (`CPU`, `SAMPLE`, `MEM`, `TASKS`, `TASKCPU`, `RATE`, `WATCH`, `WATCHINFO`, `UNWATCH`), and `CPUS`, a line for each
processor, `STOP pid` and `KILL pid`. `MEM` gives KB here. The top of `PORT.C` has them all.

MIT licence, Copyright (c) 2026 Francis C Bullen: see `../LICENSE`.
