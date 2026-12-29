; SpIDE form
form prio "Priority" dialog 360 216 modal
label who 16 16 328 16 ""
radio l0 16 48 152 16 "Real time" tag=0 click=on_prio_level hint="On time whatever the others do, even while one draws or reads a disk"
radio l1 184 48 152 16 "Display" tag=1 click=on_prio_level hint="What one looks at: before the others. The program in front has it by itself"
radio l2 16 72 152 16 "Normal" tag=2 click=on_prio_level hint="Everybody in turn"
radio l3 184 72 152 16 "Low" tag=3 click=on_prio_level hint="Only when nobody else wants to run"
slider value 16 108 272 16 "-20 20" change=on_prio_slide
label number 304 108 40 16 "0"
label help 16 136 328 16 "Left: more of the processor. Right: less."
button ok 80 180 96 16 "OK" default close
button cancel 192 180 96 16 "Cancel" cancel
