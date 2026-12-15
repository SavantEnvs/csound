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
  iArr[] fillarray 5, 3, 9, 1
  iS[] sorta iArr
  i1 sumarray iArr
  i2 maxarray iArr
  prints "ARR %d %d %d %d %d\n", iS[0], iS[3], i1, i2, lenarray(iArr)
endin
</CsInstruments>
<CsScore>
i1 0 0.01
</CsScore>
</CsoundSynthesizer>
