<CsoundSynthesizer>
<CsOptions>
-n -d
</CsOptions>
<CsInstruments>
sr = 8000
ksmps = 10
nchnls = 1
0dbfs = 1
instr 1
  i1 = 2 + 3 * 4
  i2 = (7 % 4) ^ 2
  i3 = int(17 / 5)
  prints "ARITH %d %d %d\n", i1, i2, i3
endin
</CsInstruments>
<CsScore>
i1 0 0.01
</CsScore>
</CsoundSynthesizer>
