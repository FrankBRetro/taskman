"""A made-up U:\\KERN, as SpriNT has it"""
import os
PROCS = [(0, 'SPRINT', 'R', 0, 100, 4000, 0, 600), (1, 'AESSYS', 'S', 0, 900, 2100, 0, 1400), (4, 'EMUDESK', 'S', 1, 300, 120, 0, 420), (7, 'EDWORD', 'S', 4, 12000, 900, 0, 3800),
         (9, 'FFRACT', 'R', 4, 90000, 40, 5, 2100), (12, 'MSHELL', 'S', 4, 700, 380, 0, 900), (13, 'MSH', 'D', 12, 40, 30, 0, 260), (15, 'DOZE', 'R', 4, 40000, 1200, -2, 9200)]
def stat(p, user, system):
    pid, name, state, parent, _, _, nice, kb = p
    return '%d (%s) %s %d %d %d 0 -1 0 0 0 0 0 %d %d 0 0 %d %d 1 0 100 %d %d\n' % (pid, name, state, parent, pid, pid, user, system, 20 + nice, nice, kb * 1024, kb // 4)
def write(d, turn=0, n=8, procs=PROCS, native=0):
    k = os.path.join(d, 'KERN'); os.makedirs(k, exist_ok=True)
    put = lambda f, s: open(os.path.join(k, f), 'w').write(s)
    put('CPUS', ''.join('cpu%d %d %d %d\n' % (i, 1000 + turn * (150 - 18 * i), 400 + turn * (20 if not i else 2), 9000 + turn * (30 + 18 * i + (18 if i else 0))) for i in range(n)))
    put('MEMINFO', 'MemTotal: 1062912 kB\nMemFree:  %d kB\n' % (700000 - 9000 * turn) + ('NativeTotal: 6291456 kB\nNativeFree:  %d kB\n' % (native - 100000 * turn) if native else '')); put('LOADAVG', '1.42 0.90 0.31 3/8 15\n')
    for p in procs:
        q = os.path.join(k, str(p[0])); os.makedirs(q, exist_ok=True)
        with open(os.path.join(q, 'IO'), 'w') as f: f.write('Cpu:\t%s\nRead:\t%d kB\nReads:\t9\nWritten:\t%d kB\nWrites:\t3\nNetIn:\t0 kB\nNetOut:\t%d kB\nFiles:\t%d\nThreads:\t1\nMem:\t800 kB\nNative:\t%d kB\nWaits:\t%s\n' % ('ARM64' if p[0] == 7 else '68030', 1234 + p[0], 70 + p[0], turn * 5, p[0] % 4, 2500000 if native and p[0] == 7 else 0, 'no' if p[2] == 'R' else 'a file'))
        with open(os.path.join(q, 'STAT'), 'w') as f: f.write(stat(p, p[4] + turn * (180 if p[2] == 'R' and p[0] else 3), p[5] + turn * 2))
