; pc1600-program.asm -- a PC-1600 machine-code program (Z80, zasm).
;
; F5 assembles it, sets up a plain PC-1600 (debug.pc1600), loads it at
; C0C5H and stops at `start`. After an edit, Build & Load (Cmd+Alt+L /
; Ctrl+Alt+L) does it again without leaving the session.

#target bin

; The ROM's names come from PC1600.inc (Calc-U-SDK, machines/pc1600/include):
; those the NEW and OLD ROM share. Take every ROM or RAM name from there
; rather than defining it here; a banked routine's name is a far-call macro.
#include "PC1600.inc"

#code CODE, 0C0C5H

start:
        call CLS            ; clear the display
        ld   de, hello
        xor  a
        call PRTASTR        ; print the text at DE up to the byte in A
        ret

hello:  defm "Hello from pc1600-program"
        defb 0
