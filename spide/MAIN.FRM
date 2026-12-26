; SpIDE form
form main "TaskMan" window 616 328 sizable remember open=on_open done=on_main_done key=on_key
toolbar bar 0 0 616 24 "=STOP.IMG ~Ask the program to end\n=DELETE.IMG ~End it at once\n-\n=UP.IMG ~More of the processor for it\n=DOWN.IMG ~Less of the processor for it\n-\n=PAUSE.IMG ~Hold the display!" across=stretch click=on_bar
tabs page 8 30 600 268 "Processes\nProcessors\nMemory" change=on_page across=stretch down=stretch
label l1 20 58 40 16 "Find:" page=1
edit find 64 58 160 16 "" max=20 page=1 change=on_find hint="Only programs with this in their name"
check system 248 58 176 16 "Without the system" page=1 click=on_system hint="Leaves out the kernel, the AES and what belongs to them"
table list 16 80 584 210 "Name:12\nPID:5>\nParent:6>\nState:8\nCPU %:6>\nTime:9\nKB:7>\nPriority:9" page=1 across=stretch down=stretch change=on_list
canvas cpu 16 58 584 232 "" page=2 draw=on_cpu_draw across=stretch down=stretch hint="Red: the kernel. Blue: programs. The newest is on the right"
canvas mem 16 58 584 104 "" page=3 draw=on_mem_draw across=stretch down=share hint="Memory in use, the newest on the right"
canvas who 16 168 584 122 "" page=3 draw=on_who_draw across=stretch down=share hint="Who has the most of it"
label line 8 304 600 16 "" across=stretch down=bottom
