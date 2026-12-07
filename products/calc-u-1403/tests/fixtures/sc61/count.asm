; count.asm -- a PC-1403H machine-code program (SC61860, sc61).
;
; F5 assembles it, sets up a PC-1403H with &8030-&882F kept free of BASIC
; (debug.pc1403h), loads it at &8030 and stops at START. After an edit,
; Build & Load (Cmd+Alt+L / Ctrl+Alt+L) does it again without leaving the
; session.
;
; It shows COUNT 1 and counts up to 9, one step per key pressed on the
; calculator, then returns to BASIC.
;
; The ROM's names come from PC1403.inc (Calc-U-SDK, machines/pc1403/include):
; the routines, the system RAM and the CPU's internal RAM. Take every ROM or
; RAM name from there rather than defining it here.

          INCLUDE (PC1403.inc)

          ORG  $8030

START:    LP   XREG          ; the text buffer, internal RAM 10-27: 24 spaces
          LII  23
          LIA  $20
          FILM
          LIDP TEXT          ; the text at its left end
          LP   XREG
          LII  TEXTEND-TEXT-1
          MVWD
          LIA  $31           ; the count, '1', in the last character
          LP   XREG+23
          EXAM
COUNT:    CALL PROMPT_LCD    ; show internal RAM 10-27 on the LCD
          CALL WAIT_KEY_DISP ; wait for a key, the display on
          LP   XREG+23       ; the next digit, up to '9'
          LDM
          INCA
          EXAM
          LDM
          CPIA $3A
          JRCM COUNT
          RTN                ; BASIC's CALL selected ROM bank 0B; the far calls keep it

TEXT:     DB   "COUNT"
TEXTEND:
