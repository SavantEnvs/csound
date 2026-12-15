<CsoundSynthesizer>
<CsOptions>
-n -d
</CsOptions>
<CsInstruments>
sr = 8000
ksmps = 10
nchnls = 1
0dbfs = 1
giT ftgen 1, 0, 8, -2, 10, 20, 30, 40, 50, 60, 70, 80
giS ftgen 2, 0, 1024, 10, 1
instr 1
  i1 table 3, 1
  i2 tablei 2.5, 1
  i3 ftlen 1
  i4 table 256, 2
  prints "GEN %d %d %d %.4f\n", i1, i2, i3, i4
endin
</CsInstruments>
<CsScore>
i1 0 0.01
</CsScore>
</CsoundSynthesizer>
