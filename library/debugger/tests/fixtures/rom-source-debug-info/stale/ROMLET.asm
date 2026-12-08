; ROMLET: a 16-byte SC61860 ROM in the form of the ROM sources, for rom_source_tests.cpp.
; Image: ROMLET.bin  (16 bytes at 0000), MD5 cf030207f21d51b645cc59b75cccb629
; Assembler: cuasm (Calc-U-Asm): cuasm --debug ROMLET.asm
; Edited after its .dbg.json was written: one line more, the MD5 of the text no longer the debug info's.
        .cpu     sc61860
LCD_STAT         = 0x303C   ; a constant: no symbol
        .org 0x0000
RESET:
	wait  0xE0                    ; 0000  4EE0       settle
	lia   0x01                    ; 0002  0201
	lip   0x5F                    ; 0004  125F
	exam                          ; 0006  DB
	outc                          ; 0007  DF
LOOP:
	test  0x40                    ; 0008  6B40
	jrzm  LOOP                    ; 000A  3903
TABLE:
	.db   0x55,0xAA,0x01,0x02     ; 000C  .U..
