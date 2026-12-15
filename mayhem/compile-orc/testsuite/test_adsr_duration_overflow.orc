
sr = 8192
ksmps = 16
nchnls = 1
0dbfs = 1

instr 1
  ; At kr = 512, this attack lasts 2^31 control cycles.
  ; Float represents that count exactly, but a signed 32-bit integer cannot.
  envelope:k adsr 4194304, .1, .5, .1
endin
