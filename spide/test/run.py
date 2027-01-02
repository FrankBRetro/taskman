"""TaskMan for SpriNTtoMac on the simulated Atari of the spasm project, with a made-up U:\\KERN: run.py SPASM TASKMAN.PRG [test...]"""
import glob, os, shutil, struct, subprocess, sys, tempfile, unittest
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fake

SPASM, PRG = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
NAME = os.path.basename(PRG)
WORK = tempfile.mkdtemp(prefix='gem')
EMU = os.path.join(WORK, 'emu68')


class App(unittest.TestCase):
    def setUp(self):
        self.d = tempfile.mkdtemp(dir=WORK)
        os.mkdir(os.path.join(self.d, 'CLIPBRD'))
        shutil.copy(PRG, os.path.join(self.d, NAME))

    def put(self, n, s):
        p = os.path.join(self.d, n)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f:
            f.write(s if isinstance(s, bytes) else s.replace('\n', '\r\n').encode('latin-1'))

    def get(self, n, how='latin-1'):
        with open(os.path.join(self.d, n), 'rb') as f:
            s = f.read()
        return s.decode(how).replace('\r\n', '\n') if how else s

    def there(self, n):
        return os.path.exists(os.path.join(self.d, n))

    def run_(self, script, *args, multi=True, limit=9000, **env):
        self.put('../s', script)
        e = dict(os.environ, EMU_LONG='1', **{k: str(v) for k, v in env.items()})
        if multi:
            e.update(EMU_MULTI='1', EMU_MINT='1')
        r = subprocess.run([EMU, '-max', str(limit), '-gem', '../s', NAME, *args], cwd=self.d, env=e, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
        out = r.stdout.decode('latin-1')
        for p in glob.glob(os.path.join(self.d, '*.ppm')):
            if os.environ.get('SHOTS'):
                shutil.copy(p, os.path.join(os.environ['SHOTS'], self._testMethodName + '-' + os.path.basename(p)))
            os.remove(p)
        self.assertEqual(r.returncode, 0, out)
        self.assertNotIn('left open', out)
        return out

    MODES = {}, {'EMU_MONO': 1}, {'EMU_FONT': '8x8'}, {'EMU_FONT': '10x20'}


class Tests(App):
    def setUp(self):
        super().setUp()
        fake.write(self.d)
        fake.write(os.path.join(self.d, 'NEXT'), 1)

    NEXT = 'host cp -r NEXT/KERN/. KERN\nidle 2\n'      # what the kernel says a moment later

    def test_io(self):                          # files and network, the kind of processor
        self.run_('expect ARM64\nmenu View|Files and Network Tab\nidle\nexpect 1241\nexpect a file\nabsent runs, 3\nshot io.ppm\nmenu View|CPU Tab\nidle\nexpect ARM64\nkey ^Q\n')

    def test_native(self):                      # two kinds of memory, as on SpriNTtoMac: a bar, a graph and a figure for each
        fake.write(self.d, native=6000000)
        self.run_('expect 32-bit: 683 MB free\nexpect 64-bit: 5859 MB free\nexpect 64-bit: 285 of 6144\nmenu View|Memory Tab\nidle\nexpect 2500000\nexpect EDWORD\nexpect 284 MB of 6144 MB\nshot m.ppm\nmenu Sort|By Memory\nidle\nshot n.ppm\nmenu View|Performance Tab\nidle\nexpect 64-bit programs\nshot p.ppm\nkey ^Q\n')

    def test_performance(self):                 # the last page: figures, and nothing can be stopped from there; the menu takes parts of it away
        self.put('KERN/CPUINFO', 'vendor: GenuineIntel\nmodel: Intel(R) Core(TM) i5-9500T CPU @ 2.20GHz\nmhz: 2208\nbits: 64\nflags: fpu sse2 avx\n')
        self.put('KERN/SCHED', 'switches: 1000\n')
        self.run_('expect FFRACT\nclicktext FFRACT\nmenu View|Performance Tab\nidle\nclick 629 30\nidle\nexpect Most used\nexpect i5-9500T\nexpect 2208 MHz\nexpect Switches/s\n' + self.NEXT + 'shot p.ppm\nkey ^K\nidle\nabsent cannot save\nmenu View|Processor Details\nidle\nabsent i5-9500T\nmenu View|Kernel Figures\nidle\nabsent Switches/s\nmenu View|CPU Tab\nidle\nexpect FFRACT\nkey ^Q\n')
        self.run_('menu View|Performance Tab\nidle\nclick 629 30\nidle\nexpect Most used\nabsent i5-9500T\nkey ^Q\n')

    def test_list(self):                        # the share of one processor, sorting, a filter, without the system
        self.run_('expect FFRACT\nexpect 8 processors, 0.0\n' + self.NEXT.replace('idle 2\n', 'until 91.0\n') + 'shot a.ppm\nkey D\nkey O\nidle\nexpect DOZE\nabsent FFRACT\nkey Esc\nidle\nexpect FFRACT\nexpect (kernel)\nkey ^H\nidle\nabsent (kernel)\nabsent AESSYS\nexpect EMUDESK\nkey ^Q\n')
        self.run_('expect FFRACT\nabsent (kernel)\nkey ^Q\n')

    def test_programs(self):                    # they come and go; one is asked to end, one is killed, one gets more of the processor
        out = self.run_('expect FFRACT\nmenu Sort|By Memory\nidle\nclicktext MSHELL\nkey ^S\nclicktext DOZE\nkey ^K\nexpect Kill DOZE (15) and\nclicktext Yes\nidle\nkey ^U\nkey ^D\nhost rm -r KERN/9\nidle 2\nabsent FFRACT\nexpect 7 programs\nkey ^Q\n')
        for x in 'PKILL 12 15', 'PKILL 12 9', 'PKILL 15 9', 'PRENICE 15 -1', 'PRENICE 15 1':
            self.assertIn(x, out)

    def test_priority(self):                    # SpriNT's classes by name, for another kernel other words; or a number with its sign; every thread gets it
        ask = 'menu Sort|By Memory\nidle\nexpect +5\nexpect -2\nexpect %s\nclicktext FFRACT\nkey ^R\nidle\nexpect FFRACT (9), now %s+5\nclicktext %s\nidle\nexpect +20\nclicktext OK\nidle\nkey ^Q\n'
        out = self.run_(ask % ('0', '', 'When all is idle'))
        self.assertEqual([x for x in out.split('\n') if 'PRENICE' in x], ['PRENICE 9 15'])
        self.put('SPRLIST', self.listed())
        out = self.run_(ask % ('Normal', 'Normal ', 'Low'))
        self.assertEqual([x for x in out.split('\n') if 'PRENICE' in x], ['PRENICE 9 15', 'PRENICE 31 12'])
        out = self.run_('menu Sort|By Memory\nidle\nexpect +5\nclicktext FFRACT\nkey ^R\nidle\nclicktext Low\nidle\nclicktext Cancel\nidle\nkey ^Q\n')
        self.assertNotIn('PRENICE', out)

    @staticmethod
    def listed(turn=0):                         # what SpriNT's spr_list() gives: each process, with its threads after it
        more = {9: [(31, 'FFRACT', 'S', 700, 10, 8, -1), (32, 'FFRACT', 'R', 60000, 20, 20, 2)], 15: [(41, 'Sound', 'S', 100, 0, -20, -1)]}
        def one(pid, tgid, parent, state, cpu, user, system, kb, name, nice): return struct.pack('>hhhcbLLL16shhhh', pid, tgid, parent, state.encode(), cpu, user, system, kb * 1024, name.encode(), nice, 0, 0, 0)
        out = b''
        for pid, name, state, parent, user, system, nice, kb in fake.PROCS:
            busy = 100 if state == 'R' and pid else 0
            out += one(pid, pid, parent, state, 1 if busy else -1, user + turn * busy, system, kb, name, nice)
            for tid, n, st, u, y, ni, cpu in more.get(pid, []):
                out += one(tid, pid, parent, st, cpu, u + turn * (150 if st == 'R' else 0), y, 0, n, ni)
        return out

    def test_threads(self):                     # below their process, whatever the list is sorted by; a process has the time of all of them
        self.put('SPRLIST', self.listed())
        self.put('LATER', self.listed(1))
        later = 'host cp LATER SPRLIST\nhost cp -r NEXT/KERN/. KERN\nuntil 125.0\n'
        out = self.run_('expect 8 programs, 11 threads\nexpect    thread\n' + later + 'expect runs, 3\nexpect 75.0\nshot t.ppm\nmenu Sort|By Name\nidle\nexpect    Sound\nexpect Real time\nshot n.ppm\nclicktext    Sound\nidle\nkey ^R\nidle\nexpect Sound, thread 41, now Real time\nclicktext Low\nidle\nclicktext OK\nidle\n'
                        'key ^K\nexpect Kill DOZE (15)\nclicktext Yes\nidle\nkey ^T\nidle\nabsent Sound\nabsent runs, 3\nexpect FFRACT\nkey ^Q\n')
        self.assertEqual([x for x in out.split('\n') if 'PRENICE' in x or 'PKILL' in x], ['PRENICE 41 40', 'PKILL 15 9'])
        self.run_('expect 8 programs, 11 threads\nabsent runs, 3\nmenu View|Threads\nidle\nexpect runs, 3\nmenu View|Memory Tab\nidle\nabsent runs, 3\nkey ^Q\n')
        self.run_('expect FFRACT\nrexx 0 THREADS FFRACT\nresult 9 FFRACT R 2 0.0 5\nresult 32 FFRACT R 3 0.0 20\nrexx 0 THREADS 15\nresult 41 Sound S 0 0.0 -20\nrexx 10 THREADS NOBODY\nrexx 0 QUIT\n', EMU_REXX=1)

    def test_windows(self):                     # five windows, one with a graph for each of the 8 processors, as the other TaskMan has them; one that is closed comes back from the menu. On every kind of screen
        for env in self.MODES + ({'EMU_COLOURS': 256},):
            with self.subTest(**env):
                if self.there('TASKMAN.INF'):
                    os.remove(os.path.join(self.d, 'TASKMAN.INF'))
                self.run_(('' if '10x20' in env.values() else 'expect FFRACT\n') + 'expect Task Manager\nexpect CPU History\nexpect Memory History\n' + self.NEXT + 'expect free of 1038\nshot b.ppm\nkey F3\nidle\nabsent CPU History\nkey F1\nidle\nabsent FFRACT\n'
                          'menu View|Memory Tab\nidle\nexpect % RAM\nshot c.ppm\nmenu View|Show All\nidle\nexpect Task Manager\nmenu View|CPU Tab\nidle\n' + ('' if '10x20' in env.values() else 'expect Priority\n') + 'key ^Q\n', **env)

    def test_sort(self):
        self.run_('expect FFRACT\nmenu Sort|By Name\nidle\nmenu Sort|Descending\nidle\nshot s.ppm\nmenu View|Memory Tab\nidle\nmenu Sort|By Memory\nidle\nclicktext DOZE\nkey ^R\nidle\nexpect DOZE (15)\nclicktext Cancel\nkey ^Q\n')

    def test_background(self):                  # how solid the windows are: for this program alone, kept for the next time; greyed where there is no such thing
        mac = dict(EMU_COLOURS=256, EMU_GLASS=100)
        out = self.run_('expect FFRACT\nmenu Window|Background 65\nidle\nshot g.ppm\nkey ^Q\n', **mac)
        self.assertIn('GLASS 65 1', out)
        self.assertRegex(self.get('TASKMAN.INF'), r'solid\D+65')
        self.assertNotIn('glass', self.get('../THEME.INF') if self.there('../THEME.INF') else '')
        out = self.run_('expect FFRACT\nidle\nmenu Window|Background as set\nidle\nkey ^Q\n', **mac)
        self.assertLess(out.index('GLASS 65 1'), out.rindex('GLASS 100 1'))
        self.assertNotIn('GLASS 65', self.run_('expect FFRACT\nidle\nkey ^Q\n', **mac))
        self.assertNotIn('GLASS 65', self.run_('expect FFRACT\nidle\nkey ^Q\n'))

    def test_hold(self):
        self.run_('expect FFRACT\nkey ^P\nhost rm -r KERN/9\nidle 3\nexpect FFRACT\nkey ^P\nidle 2\nabsent FFRACT\nmenu Rate|10 sec\nkey ^Q\n')
        self.assertIn('10000', self.get('TASKMAN.INF'))

    def test_port(self):
        self.run_('expect FFRACT\nrexx 0 WATCH DOZE\nhost cp -r NEXT/KERN/. KERN\nrexx 0 SAMPLE\nrexx 0 CPUS\nresult 85.0 75.0 10.0\nrexx 0 MEM\nresult 35.0 691000 1062912\nrexx 0 TASKCPU DOZE\nresult =91.0\nrexx 10 TASKCPU NOBODY\nrexx 0 TASKS\nresult 9 FFRACT 91.0\n'
                  'rexx 0 RATE 2000\nrexx 0 RATE\nresult =2000\nrexx 10 RATE 5\nrexx 0 UNWATCH DOZE\nresult 91.0\nrexx 10 WATCHINFO DOZE\nrexx 10 KILL 99\nrexx 0 STOP 12\nrexx 0 ICONIFY\nidle\nabsent FFRACT\nrexx 0 UNICONIFY\nidle\nexpect FFRACT\nrexx 0 QUIT\n', EMU_REXX=1)

    def test_no_sprint(self):
        shutil.rmtree(os.path.join(self.d, 'KERN'))
        self.run_('expect it takes SpriNT, MiNT or MagiC\nkey ^Q\n')


if __name__ == '__main__':
    subprocess.run(['cc', '-O2', '-w', '-o', EMU, *glob.glob(SPASM + '/tests/emu/*.c'), '-lm'], check=True)
    names = [a if '.' in a else 'Tests.' + a for a in sys.argv[3:]]
    del sys.argv[1:]
    try:
        r = unittest.TextTestRunner(verbosity=1).run(unittest.defaultTestLoader.loadTestsFromNames(names or ['Tests'], sys.modules['__main__']))
    finally:
        shutil.rmtree(WORK, True)
    sys.exit(not r.wasSuccessful())
