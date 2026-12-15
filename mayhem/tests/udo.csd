<CsoundSynthesizer>
<CsOptions>
-n -d
</CsOptions>
<CsInstruments>
sr = 8000
ksmps = 10
nchnls = 1
0dbfs = 1
opcode twice, i, i
  ix xin
  xout ix * 2
endop
opcode fact, i, i
  in xin
  ir = 1
  if in > 1 then
    ir = in * fact(in - 1)
  endif
  xout ir
endop
instr 1
  prints "UDO %d %d\n", twice(21), fact(5)
endin
</CsInstruments>
<CsScore>
i1 0 0.01
</CsScore>
</CsoundSynthesizer>
