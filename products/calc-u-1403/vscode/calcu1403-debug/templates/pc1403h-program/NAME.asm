; {{name}}.asm -- a PC-1403H machine-code program (SC61860, sc61).
;
; F5 assembles it, sets up a PC-1403H with &8030-&882F kept free of BASIC
; (debug.pc1403h), loads it at &8030 and stops at START. After an edit,
; Build & Load (Cmd+Alt+L / Ctrl+Alt+L) does it again without leaving the
; session.
;
; It shows COUNT 1 and counts up to 9, one step per key pressed on the
; calculator, then returns to BASIC.

SHOWTEXT: EQU  $1D58         ; show internal RAM 10-27 on the LCD (24 characters)
WAITKEY:  EQU  $1494         ; wait for a key, the display on

          ORG  $8030

START:    LP   $10           ; the text buffer: 24 spaces
          LII  23
          LIA  $20
          FILM
          LIDP TEXT          ; the text at its left end
          LP   $10
          LII  TEXTEND-TEXT-1
          MVWD
          LIA  $31           ; the count, '1', in the last character
          LP   $27
          EXAM
COUNT:    CALL SHOWTEXT
          CALL WAITKEY
          LP   $27           ; the next digit, up to '9'
          LDM
          INCA
          EXAM
          LDM
          CPIA $3A
          JRCM COUNT
          RTN                ; BASIC's CALL selected ROM bank 0B; the far calls keep it

TEXT:     DB   "COUNT"
TEXTEND:
