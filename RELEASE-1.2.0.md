# TaskMan 1.2.0

Everything new since 1.1, the last release.

## STREX port

- A STREX port, `TASKMAN.1`: `CPU`, `SAMPLE`, `MEM`, `TASKS`, `TASKCPU`,
  `RATE`, and `WATCH` / `WATCHINFO` / `UNWATCH` to follow a program's CPU
  and memory use over a workflow (average and peak, for the program and
  for all the memory in use).
- `ICONIFY` / `UNICONIFY`: a script can tuck TaskMan's windows away while
  it runs.
- Needs STREX's `REXXD.PRG`; without it there is no port.
- `STREX\TMWATCH.REX`: an example.

## TaskMan, FLoad and FPulse

- An About box with the version: "(c) 2026 Francis C Bullen - MIT licence".
- Set Nice Level: a slider from Nasty (-20) to Nice (20).
- Dialogs in the AES's 3D look where it has one.
- Much less memory: built with libcmini and a 16K stack, TaskMan loads in
  about 59K plus its stack (was about 205K plus 64K); FPulse 49K, FLoad 41K.
  `LIBCMINI.TXT` and `THIRDPTY.TXT` give the libraries' licences.
