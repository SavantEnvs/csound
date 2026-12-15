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
  k1 line 0, p3, 1
  kc init 0
  kc += 1
  if timeinstk() == 80 then
    printks "PERF %d %.3f\n", 0, kc, k1
  endif
endin
</CsInstruments>
<CsScore>
i1 0 0.1
</CsScore>
</CsoundSynthesizer>
