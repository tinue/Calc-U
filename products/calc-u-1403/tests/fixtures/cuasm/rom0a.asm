; A stand-in for a listing of the PC-1403's ROM bank 0A: its RTN at 5D97,
; which bank 0B has at the same address.
; Assembled with sc61 Rev 0.04: sc61 rom0a.asm /b
        .cpu     sc61860
        .org    0x5D97

R0A_RTN:
        rtn
