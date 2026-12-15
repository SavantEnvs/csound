

sr = 44100
ksmps = 32
nchnls = 2
0dbfs  = 1

instr 1

k1 expon 440, p3/10, 880        ;begin gliss and continue
  printk .1, k1                ;prints frequency every tenth of a second
if k1 < sr/2  kgoto contin      ;until Nyquist detected
  turnoff                      ;then quits

contin:
 asig oscil 1, k1, 1
      outs asig, asig

endin

