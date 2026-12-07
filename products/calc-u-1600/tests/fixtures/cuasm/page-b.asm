; Two instructions in page B (4000H-7FFFH), for a listing whose bank
; qualifier the debugger checks against the page.
.cpu z80
.org 0x4000
start:	nop
	ret
