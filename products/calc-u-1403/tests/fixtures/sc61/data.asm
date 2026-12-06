; sc61's listing of data and equates: bytes past the fourth on lines of
; their own, an equate in the MAP LIST.
; Assembled with sc61 Rev 0.04: sc61 data.asm /b

        ORG     $E030
TAB:    DB      1,2,3,4,5,6,7,8,9,10,11,12
        DW      $1234,$5678
TXT:    DB      "HELLO WORLD"
X       EQU     $40
ENTRY:  LIA     X
	RTN
