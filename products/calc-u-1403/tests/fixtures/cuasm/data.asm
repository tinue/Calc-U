; sc61's listing of data and equates: bytes past the fourth on lines of
; their own, an equate in the MAP LIST.
; Assembled with sc61 Rev 0.04: sc61 data.asm /b
        .cpu     sc61860
        .org    0xE030
TAB:    .db     1,2,3,4,5,6,7,8,9,10,11,12
        .dw     0x1234,0x5678
TXT:    .db     "HELLO WORLD"
X       =     0x40
ENTRY:  lia     X
	rtn
