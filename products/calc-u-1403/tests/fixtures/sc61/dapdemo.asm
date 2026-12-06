; Calc-U-1403's DAP test program (tests/dap/): a CALL to step over and
; out of, and two calls of 5D97, an RTN in ROM banks 0A and 0B alike: a
; breakpoint there bound to bank 0A stops only on the second one.
; Assembled with sc61 Rev 0.04: sc61 dapdemo.asm /b

        ORG     $E030

START:  LIA     5
        CALL    SUB             ; step over / step in
        LIDP    $3C00
        LIA     $0B
        STD                     ; bank 0B at 4000-7FFF, as CALL leaves it
        CALL    $5D97           ; an RTN: no stop while bank 0B
        LIDP    $3C00
        LIA     $0A
        STD                     ; bank 0A
        CALL    $5D97           ; an RTN: the breakpoint bound to bank 0A
        LIDP    $3C00
        LIA     $0B
        STD                     ; BASIC wants bank 0B back
        RTN

SUB:    INCA
        INCA
        LIDP    DATA
        STD
        RTN

DATA:   DB      0
