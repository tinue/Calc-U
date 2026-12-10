; X+1 into X: called with X, as memtest is; no .entry, so the debugger
; only loads it. Its .breakpoint stops once at START.
            .cpu        lh5801
            .machine    pc1500a
            .org        0x7C01
            .usage      "X=[a number]: CALL &{START},X"
            .breakpoint START
START:      lda         xl
            inc         a
            sta         xl
            sec                 ; carry set: BASIC writes X back to the variable
            rtn
