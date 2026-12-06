; Two instructions in page B (4000H-7FFFH), for a listing whose bank
; qualifier the debugger checks against the page.
#target bin
#code CODE, 0x4000
start:	nop
	ret
