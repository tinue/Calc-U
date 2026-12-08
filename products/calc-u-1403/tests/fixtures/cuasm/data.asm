; Data and equates: a line of more than four bytes, words, a text and an
; equate, then the ENTRY the debugger starts at.
; Assembled with: cuasm --raw --debug data.asm
        .cpu     sc61860
        .org    0xE030
TAB:    .db     1,2,3,4,5,6,7,8,9,10,11,12
        .dw     0x1234,0x5678
TXT:    .db     "HELLO WORLD"
X       =     0x40
ENTRY:  lia     X
	rtn
