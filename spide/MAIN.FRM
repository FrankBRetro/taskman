; SpIDE form
form main "Task Manager" window 616 214 sizable remember done=on_window_done key=on_key
toolbar bar 0 0 208 24 "=STOP.IMG ~Ask the program to end\n=DELETE.IMG ~End it at once\n-\n=UP.IMG ~More of the processor for it\n=DOWN.IMG ~Less of the processor for it\n-\n=PAUSE.IMG ~Hold the display!" click=on_bar
label l1 220 6 40 16 "Find:"
edit find 264 6 144 16 "" max=20 change=on_find hint="Only programs with this in their name"
check system 424 6 176 16 "Without the system" click=on_system hint="Leaves out the kernel, the AES and what belongs to them"
tabs page 8 28 600 160 "CPU\nMemory\nFiles and Network\nPerformance" change=on_page across=stretch down=stretch
table list 16 54 584 128 "Name:11\nPID:4>\nState:9\nCPU %:6>\nTime:9\nKB:6>\nPriority:12\nKind:6" page=1 across=stretch down=stretch change=on_list
table memlist 16 54 584 92 "Name:12\nPID:5>\nMemory KB:10>\n64-bit KB:10>\n% RAM:6>\nState:9\nParent:7>" page=2 across=stretch down=stretch change=on_list
canvas bars 16 150 584 34 "" page=2 small across=stretch down=bottom draw=on_bars_draw
table iolist 16 54 584 128 "Name:11\nPID:4>\nRead KB:8>\nWrote KB:8>\nNet in:6>\nNet out:7>\nFiles:5>\nWaits for:15" page=3 across=stretch down=stretch change=on_list
canvas perf 16 54 584 128 "" draw=on_perf_draw page=4 small across=stretch down=stretch
label line 8 192 600 16 "" across=stretch down=bottom
