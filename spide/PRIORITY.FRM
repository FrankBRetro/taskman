; SpIDE form
form prio "Priority" dialog 360 216 modal
label who 16 16 328 16 ""
radio l0 16 48 104 16 "Real time" tag=0 click=on_prio_level hint="Before everybody else"
radio l1 128 48 104 16 "Urgent" tag=1 click=on_prio_level
radio l2 240 48 104 16 "Display" tag=2 click=on_prio_level hint="For animation and sound: comes in time after a pause, too"
radio l3 16 72 104 16 "Normal" tag=3 click=on_prio_level
radio l4 128 72 104 16 "Low" tag=4 click=on_prio_level
radio l5 240 72 104 16 "Idle" tag=5 click=on_prio_level hint="Only when nobody else wants to run"
slider value 16 108 272 16 "-20 20" change=on_prio_slide
label number 304 108 40 16 "0"
label help 16 136 328 16 "Left: more of the processor. Right: less."
button ok 80 180 96 16 "OK" default close
button cancel 192 180 96 16 "Cancel" cancel
