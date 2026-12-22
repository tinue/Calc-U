; The SC61860 models' DAP test program (tests/dap/): a CALL to step over and
; out of, and two calls of 5D97, an RTN in ROM banks 0A and 0B alike: a
; breakpoint there bound to bank 0A stops only on the second one.
; Assembled with: cuasm --raw --debug dapdemo.asm
        .cpu     sc61860
        .org    0xE030

START:  lia     5
        call    SUB             ; step over / step in
        lidp    0x3C00
        lia     0x0B
        std                     ; bank 0B at 4000-7FFF, as CALL leaves it
        call    0x5D97          ; an RTN: no stop while bank 0B
        lidp    0x3C00
        lia     0x0A
        std                     ; bank 0A
        call    0x5D97          ; an RTN: the breakpoint bound to bank 0A
        lidp    0x3C00
        lia     0x0B
        std                     ; BASIC wants bank 0B back
        rtn

SUB:    inca
        inca
        lidp    DATA
        std
        rtn

DATA:   .db     0
