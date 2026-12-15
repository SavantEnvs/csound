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
  S1 strcat "foo", "bar"
  S2 strsub S1, 1, 4
  i1 strlen S1
  S3 sprintf "%s-%d-%.2f", S2, i1, 1.5
  prints "STR %s\n", S3
endin
</CsInstruments>
<CsScore>
i1 0 0.01
</CsScore>
</CsoundSynthesizer>
