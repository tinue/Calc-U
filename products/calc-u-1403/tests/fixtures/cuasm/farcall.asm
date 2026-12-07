; Calc-U-1403's DAP test program for steps through the ROM's bank
; switching (tests/dap/): a far call of B08:LINE_CLEAR through its stub
; FAR_LINE_CLEAR at 1D46, then back to BASIC.
; Assembled with sc61 Rev 0.04: sc61 farcall.asm /b
        .cpu     sc61860
        .org    0xE030

START:  call    0x1D46          ; far call: bank switch, then B08:5A4E
        rtn
