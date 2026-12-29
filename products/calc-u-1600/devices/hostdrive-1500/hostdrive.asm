; hostdrive.asm -- the ROM of the PC-1500 host drive module (hostdrive.cpp):
; CSAVE, CLOAD and HDIR on a folder of the computer. LH5801, cuasm:
; tools/build_hostdrive_1500_rom.sh in products/calc-u-1600.
;
; The ROM is a keyword module (help/09-keyword-modules.md) in the page 8800H,
; PV low, with the name HOST. CSAVE and CLOAD have the tokens of the tape
; commands (F095H, F089H). The system ROM looks such tokens up in the table
; chosen with OPN first; INIT chooses this one at each reset, OPN gives them
; back to the CE-150, OPN "HOST" takes them again.
;
; The module does the file work itself. The ROM hands over a request in the
; window 8000-87FFH: parameters, then the request's number into W_CMD.
; W_STAT is FFH until it is done, then 0 or the number of the error. A file
; goes over in blocks of up to 256 bytes at W_DATA: W_MORE is 0 when no block
; is left, W_COUNT is the length of the next one less 1. Files are read whole
; when they are opened and written whole when they are closed, so nothing can
; fail between the blocks.
;
; Errors: 1 syntax, 22 no room or end below start, 26 not in RESERVE mode, or
; CLOAD of a program inside a program, 61 a file of the other kind; and with
; the PC-1600's numbers: 152 no such file, 157 bad name, 160 no folder chosen,
; 162 the computer cannot read or write the file.

            .cpu     lh5801
            .include "PC1500.inc"

W_CMD       =       0x8000
W_STAT      =       0x8001
W_MODE      =       0x8002      ; b1 M, b5 save
W_MORE      =       0x8003
W_COUNT     =       0x8004
W_NLEN      =       0x8005      ; the name's length
W_START     =       0x8006      ; words, high byte first
W_LEN       =       0x8008      ; length - 1
W_ENTRY     =       0x800A      ; FFFFH: none
W_ADDR      =       0x800C      ; CLOAD M: the address given, FFFFH: none
W_Y         =       0x800E      ; the statement pointer
W_NAME      =       0x8010      ; up to 80 characters
W_TEXT      =       0x8080      ; HDIR: a line for the display, ends with 00
W_DATA      =       0x8100

C_OPEN      =       1           ; read the file W_NAME
C_CREATE    =       2           ; start the file W_NAME
C_NEXT      =       3           ; the block at W_DATA is taken, or filled
C_CLOSE     =       4           ; write the file
C_DIR       =       5           ; read the folder W_NAME, its first line
C_DOWN      =       6           ; the next line; W_MORE 0: there was none
C_UP        =       7

; ── The header ────────────────────────────────────────────────────────

            .org    0x8800
            .db     0x55, 0x48  ; keyword module; its table number (none for PRINT #-n)
            .db     "HOST", 0x0D

            .org    0x880A
            jmp     INIT
            jmp     ERR27       ; INPUT # for this table
            jmp     ERR27       ; PRINT # for this table

            .org    0x881D
            .db     0xC4, 0xAF, 0xFF    ; TRACE: the system ROM's own

            .org    0x8820
            .dw     0, 0                ; A, B
            .dw     KW_CLOAD+2          ; C
            .dw     0, 0, 0, 0          ; D-G
            .dw     KW_HDIR+2           ; H
            .dw     0, 0, 0, 0, 0, 0, 0, 0, 0           ; I-Q
            .dw     0, 0, 0, 0, 0, 0, 0, 0, 0           ; R-Z

; A keyword's attributes stand in the next entry's first byte: C typed and in
; a program, D the same and the last with its letter.
            .org    0x8854
KW_CLOAD:   .db     0xC5
            .db     "CLOAD"
            .dw     0xF089, CLOAD
            .db     0xC5
            .db     "CSAVE"
            .dw     0xF095, CSAVE
KW_HDIR:    .db     0xD4
            .db     "HDIR"
            .dw     0xE180, HDIR
            .db     0xD0, 0, 0, 0

; The code of this table for OPN: page / 2, b7 = PV.
INIT:       ldi     a,0x44
            sta     (OPN_TBL)
            rtn

ERR27:      ldi     uh,27
            vej     0xE0

; ── CSAVE, CLOAD: [M] "name" ... ──────────────────────────────────────

CLOAD:      ldi     a,0x00
            bch     FILE
CSAVE:      ldi     a,0x20
FILE:       sta     (W_MODE)
            vej     0xC2
            .db     0x4D, FILE_PRG-$-2  ; "M"
            ori     (W_MODE),0x02
            bch     FILE_NAME
FILE_PRG:   vej     0xC6
            ldi     uh,26
            bii     (0x764F),0x10       ; RESERVE mode
            vzr     0xE0
            bii     (W_MODE),0x20
            bzr     FILE_NAME
            ldi     uh,26               ; CLOAD: only typed in
            vej     0xD8
            vzr     0xE0
FILE_NAME:  sjp     GETNAME
            bcr     SYNTAX
            bii     (W_MODE),0x02
            bzr     FILE_M
            vej     0xC8
            .db     SYNTAX-$-1
            sjp     KEEP_Y
            bii     (W_MODE),0x20
            bzs     LOADPRG

; CSAVE of the program: from its start to the byte before the end mark.
            sjp     STATUS_2_UREG
            bcr     DONE                ; there is none
            lda     xh
            sta     (W_START)
            lda     xl
            sta     (W_START+1)
            vej     0xF6
            .dw     W_LEN
            ldi     uh,0xFF
            ldi     ul,0xFF
            vej     0xF6
            .dw     W_ENTRY
SAVE:       ldi     a,C_CREATE
            sjp     REQUEST
            lda     (W_START)
            sta     xh
            lda     (W_START+1)
            sta     xl
SAVE_BLOCK: lda     (W_MORE)
            bzs     SAVE_END
            ldi     yh,hi(W_DATA)
            ldi     yl,lo(W_DATA)
            sjp     COPY
            bch     SAVE_BLOCK
SAVE_END:   ldi     a,C_CLOSE
            sjp     REQUEST
DONE:       lda     (W_Y)
            sta     yh
            lda     (W_Y+1)
            sta     yl
            dec     y                   ; back to the end of the statement
            vej     0xE2

SYNTAX:     vej     0xE4

; CLOAD of a program, as the CE-158 does it: the bytes, the end mark behind
; them, the pointers, and the arrays go that are in the way.
LOADPRG:    ldi     a,C_OPEN
            sjp     REQUEST
            sjp     FREE_FROM_PRG_ST    ; X = start, U = last RAM address - X
            bcr     NOROOM
            lda     xh
            sta     (W_START)
            lda     xl
            sta     (W_START+1)
            rec                         ; one byte more: the end mark
            lda     ul
            sbc     (W_LEN+1)
            lda     uh
            sbc     (W_LEN)
            bcr     NOROOM
            sjp     LOAD
            ldx     y
            ori     (x),0xFF
            vej     0xCA
            .db     lo(BASPRG_END_H)
            sjp     0xD09E
            vej     0xF4
            .dw     W_START
            vej     0xF6
            .dw     BASPRG_EDT_H
            bch     DONE

NOROOM:     ldi     uh,22
            jmp     FAIL

; The M forms: ";" and the addresses.
FILE_M:     bii     (W_MODE),0x20
            bzs     LOAD_M
            vej     0xC2
            .db     0x3B, SYNTAX_M-$-2
            vej     0xDE
            .db     ERROR_M-$-1
            vej     0xD0
            .db     0x00, ERROR_M-$-2
            vej     0xF6
            .dw     W_START
            vej     0xC2
            .db     0x2C, SYNTAX_M-$-2
            vej     0xDE
            .db     ERROR_M-$-1
            vej     0xD0
            .db     0x00, ERROR_M-$-2
            lda     (W_START)
            sta     xh
            lda     (W_START+1)
            sta     xl
            sjp     U_MINUS_X           ; end - start, C = 0: ERROR 22
            vcr     0xE0
            vej     0xF6
            .dw     W_LEN
            vej     0xC8
            .db     SAVE_ENTRY-$-1
            ldi     uh,0xFF             ; no entry address
            ldi     ul,0xFF
            bch     SAVE_M
SAVE_ENTRY: vej     0xC4
            .db     0x2C, SYNTAX_M-$-2
            vej     0xDE
            .db     ERROR_M-$-1
            vej     0xD0
            .db     0x00, ERROR_M-$-2
            vej     0xF6                ; before (C8), which reads into U
            .dw     W_ENTRY
            vej     0xC8
            .db     SYNTAX_M-$-1
            bch     SAVE_M_1
SAVE_M:     vej     0xF6
            .dw     W_ENTRY
SAVE_M_1:   sjp     KEEP_Y
            jmp     SAVE

SYNTAX_M:   vej     0xE4
ERROR_M:    vej     0xE0

LOAD_M:     vej     0xC8
            .db     LOAD_ADDR-$-1
            ldi     uh,0xFF
            ldi     ul,0xFF
            bch     LOAD_M_1
LOAD_ADDR:  vej     0xC4
            .db     0x3B, SYNTAX_M2-$-2
            vej     0xDE
            .db     ERROR_M2-$-1
            vej     0xD0
            .db     0x00, ERROR_M2-$-2
            vej     0xF6
            .dw     W_ADDR
            vej     0xC8
            .db     SYNTAX_M2-$-1
            bch     LOAD_M_2
LOAD_M_1:   vej     0xF6
            .dw     W_ADDR
LOAD_M_2:   sjp     KEEP_Y
            ldi     a,C_OPEN
            sjp     REQUEST
            lda     (W_ADDR)
            and     (W_ADDR+1)
            cpi     a,0xFF
            bzs     LOAD_M_3            ; none: to the file's address
            vej     0xF4
            .dw     W_ADDR
            vej     0xF6
            .dw     W_START
            sjp     LOAD
            jmp     DONE
LOAD_M_3:   sjp     LOAD
            lda     (W_ENTRY)
            and     (W_ENTRY+1)
            cpi     a,0xFF
            bzr     LOAD_RUN
            jmp     DONE
LOAD_RUN:   lda     (W_Y)
            sta     yh
            lda     (W_Y+1)
            sta     yl
            vej     0xF4
            .dw     W_ENTRY
            ldx     u
            stx     p                   ; start it, by a jump as the CE-150 does

SYNTAX_M2:  vej     0xE4
ERROR_M2:   vej     0xE0

; ── HDIR ["folder"] ───────────────────────────────────────────────────
; One entry on the display; down and ENTER go on, up goes back; ENTER on the
; last one, CL and BREAK end.

HDIR:       vej     0xC8
            .db     HDIR_NAME-$-1
            ldi     a,0
            sta     (W_NLEN)
            bch     HDIR_1
HDIR_NAME:  vej     0xC6
            sjp     GETNAME
            bcr     SYNTAX_M2
            vej     0xC8
            .db     HDIR_SYN-$-1
HDIR_1:     sjp     KEEP_Y
            ldi     a,C_DIR
HDIR_SHOW:  sjp     REQUEST
            ldi     xh,hi(W_TEXT)
            ldi     xl,lo(W_TEXT)
            sjp     TXT_2_LCD
HDIR_KEY:   sjp     WAIT_4_KB
            bcs     HDIR_BREAK
            cpi     a,0x0A              ; down
            bzs     HDIR_DOWN
            cpi     a,0x0B              ; up
            bzs     HDIR_UP
            cpi     a,0x18              ; CL
            bzs     HDIR_END
            cpi     a,0x0D              ; ENTER
            bzr     HDIR_KEY
            ldi     a,C_DOWN
            sjp     REQUEST
            lda     (W_MORE)
            bzs     HDIR_END
            bch     HDIR_TEXT
HDIR_DOWN:  ldi     a,C_DOWN
            bch     HDIR_SHOW
HDIR_UP:    ldi     a,C_UP
            bch     HDIR_SHOW
HDIR_TEXT:  ldi     xh,hi(W_TEXT)
            ldi     xl,lo(W_TEXT)
            sjp     TXT_2_LCD
            bch     HDIR_KEY
HDIR_BREAK: ani     #(PC1500_IF_REG),0xFD       ; BREAK ends the list, not the program
HDIR_END:   ldi     xh,hi(W_DATA)       ; an empty line
            ldi     xl,lo(W_DATA)
            ani     (W_DATA),0
            sjp     TXT_2_LCD
            jmp     DONE
HDIR_SYN:   vej     0xE4

; ── Subroutines ───────────────────────────────────────────────────────

; GETNAME: the string at Y into W_NAME, W_NLEN; Y behind it. C = 0: there is
; no string, or an empty one.
GETNAME:    vmj     0x36
            bcr     GN_RET
            psh     y
            vej     0xDC                ; X -> text, A = length
            sta     (W_NLEN)
            cpi     a,0
            bzs     GN_EMPTY
            dec     a
            sta     ul
            ldi     yh,hi(W_NAME)
            ldi     yl,lo(W_NAME)
GN_COPY:    tin
            lop     ul,GN_COPY
            pop     y
            sec
GN_RET:     rtn
GN_EMPTY:   pop     y
            rec
            rtn

KEEP_Y:     lda     yh
            sta     (W_Y)
            lda     yl
            sta     (W_Y+1)
            rtn

; REQUEST: A = the request; returns when it is done, or raises its error.
REQUEST:    sta     (W_CMD)
RQ_WAIT:    lda     (W_STAT)
            cpi     a,0xFF
            bzs     RQ_WAIT
            sta     uh
            cpi     a,0
            bzr     FAIL
            rtn

; FAIL: ERROR UH, at the statement's end.
FAIL:       lda     (W_Y)
            sta     yh
            lda     (W_Y+1)
            sta     yl
            vej     0xE0

; LOAD: the blocks to W_START on; Y = behind the last byte.
LOAD:       lda     (W_START)
            sta     yh
            lda     (W_START+1)
            sta     yl
LOAD_BLOCK: lda     (W_MORE)
            bzs     GN_RET
            ldi     xh,hi(W_DATA)
            ldi     xl,lo(W_DATA)
            sjp     COPY
            bch     LOAD_BLOCK

; COPY: W_COUNT + 1 bytes from X to Y, then the next block.
COPY:       lda     (W_COUNT)
            sta     ul
CP_LOOP:    tin
            lop     ul,CP_LOOP
            ldi     a,C_NEXT
            bch     REQUEST

            .org    0x9FFF
            .db     0xFF
