; The SC61860 models' DAP test program for steps through the ROM's bank
; switching (tests/dap/): a far call of B08:LINE_CLEAR through its stub
; FAR_LINE_CLEAR at 1D46, then back to BASIC.
; Assembled with: cuasm --raw --debug farcall.asm
        .cpu     sc61860
        .org    0xE030

START:  call    0x1D46          ; far call: bank switch, then B08:5A4E
        rtn
