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
  prints "SCO %d %.2f %.2f\n", p4, p2, p3
endin
</CsInstruments>
<CsScore>
#define DUR #0.5#
i1 1 $DUR 3
i1 0 $DUR. 1
{ 2 N
i1 [2 + $N] 0.25 [10 + $N]
}
e
</CsScore>
</CsoundSynthesizer>
