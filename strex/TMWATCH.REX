/* TMWATCH.REX - watches a program's CPU use with TaskMan for a while.
     RX TMWATCH EDWORD 30          (name or PID, seconds; default 10)  */
parse arg who secs .
if who = '' then do; say 'RX TMWATCH program [seconds]'; exit 5; end
if secs = '' then secs = 10
options results
options failat 11
address 'TASKMAN.1'
'RATE'; old = result
'RATE 500'                          /* two samples a second */
'WATCH' who
if rc > 0 then do; say 'TaskMan has no CPU figures here.'; exit 5; end
say 'Watching' who 'for' secs 'seconds...'
call delay secs * 50
'UNWATCH' who
parse var result n avg peak all .
say who':' n 'samples, average' avg'%, peak' peak'% (all programs' all'%)'
'RATE' old
