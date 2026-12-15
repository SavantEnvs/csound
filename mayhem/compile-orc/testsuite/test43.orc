
;
sr=44100
ksmps=10
nchnls=1

        sr = 44100
        ksmps = 100
        nchnls = 1

        instr  1
           a1   oscil     p4, p5, 100
           a2   lowpass2  a1, p3, 200
                out       a2+a1
        endin
        instr  2, foo, 3
           a1   oscil     p4, p5, 100
           a2   lowpass2  a1, p3, 230
                out       a2+a1
        endin

