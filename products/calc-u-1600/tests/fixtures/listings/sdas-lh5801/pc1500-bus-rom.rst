                              1 ; pc1500-bus-rom.asm -- RENUM for the PC-1500: a ROM extension (LH5801,
                              2 ; sdaslh5801) that adds a BASIC command, plugged in at &8800 by
                              3 ; debug.pc1500a's bus-rom:.
                              4 ;
                              5 ; Debugging it: F5 assembles the ROM, starts the machine with it, enters
                              6 ; debug.pc1500a's sample program and types its `command:` (RENUM 100,,10).
                              7 ; Set a breakpoint first, on RENUM, RENSCAN, RENFIX or RENNUMBER, or on
                              8 ; any line below. Build & Load (Cmd+Alt+L / Ctrl+Alt+L) rebuilds it and
                              9 ; sets the machine up again. `boot: debug` in debug.pc1500a stops at INIT
                             10 ; instead, the code the firmware calls at power-on.
                             11 ;
                             12 ;   RENUM [new][,[old][,step]]
                             13 ;
                             14 ; renumbers the program in memory, as the PC-1600's built-in RENUM does:
                             15 ; the lines from line `old` on (default: the first line) get the numbers
                             16 ; new, new+step, ... (defaults 10 and 10), and every GOTO, GOSUB, THEN,
                             17 ; ON...GOTO/GOSUB and RESTORE that names one of them follows. RENUM works
                             18 ; in RUN and PRO mode; inside a program it is ERROR 1. On any error the
                             19 ; program is left as it was:
                             20 ;   ERROR 19  new or step is 0 or above 65279, or the new numbers would
                             21 ;             reach the line before `old`
                             22 ;   ERROR 11  line `old` doesn't exist
                             23 ;   ERROR 30  the last new number would be above 65279
                             24 ;   ERROR 13  the longer line numbers don't fit in memory
                             25 ;   ERROR 11 IN n  line n jumps to a line that doesn't exist
                             26 ;   ERROR 1 IN n   line n jumps to a computed line (GOTO A, GOTO 100+X)
                             27 ; RENUM refuses a merged program (MERGE) with ERROR 1.
                             28 ;
                             29 ; How the firmware finds the command
                             30 ; ----------------------------------
                             31 ; At power-on and for every word it doesn't know, the PC-1500 ROM looks at
                             32 ; the 2 KB pages &8000-&B800, with PV low and high, for a keyword module
                             33 ; (ROM A04: TOK_TABL_SRCH E4A8, the name lookup at F9C7, TOK_PROCESS FA89):
                             34 ;   +00   55H, the module's sentinel
                             35 ;   +0A   code the ROM calls at power-on (RESET_19 E10B), ending in RTN
                             36 ;   +20   an index: one word per letter A-Z, the address of the 2nd letter
                             37 ;         of the first keyword with that letter, or 0
                             38 ;   +54   the keyword table, entries of
                             39 ;         marker, name, code (2 bytes), address (2 bytes)
                             40 ;         - the marker's low nibble is the name's length, 0 ends the table;
                             41 ;         - its high nibble describes the keyword BEFORE it (as in the
                             42 ;           ROM's own table at C054, CNIB macro): bit 4 = last keyword
                             43 ;           with that letter, bits 6-5 = where it may run: 00 typed only
                             44 ;           (the routine's first byte is then a mask of the allowed
                             45 ;           modes, ANDed with 764FH: 40H RUN, 20H PRO, 10H RESERVE, and
                             46 ;           execution starts after it), 01 in a program only, 1x both;
                             47 ;         - the code's high byte E0H-EFH names the page: 80H+(code&7)*8,
                             48 ;           PV high for E8H-EFH; a low byte of 80H or more is a statement.
                             49 ; When the command runs, Y points just past its token at the rest of the
                             50 ; statement, and the routine ends with VEJ (E2), the ROM's "next statement".
                             51 ;
                             52 ; How RENUM works
                             53 ; ---------------
                             54 ; The algorithm follows the PC-1600's RENUM (ROM P1-B3B, K_RENUM 45BDH):
                             55 ; check the arguments, collect the references, renumber, fix the
                             56 ; references. The PC-1600 keeps a line reference in binary and patches it
                             57 ; in place; the PC-1500 keeps it as decimal digits, so a reference can get
                             58 ; longer or shorter and the rest of the program moves. Hence two passes
                             59 ; over the references:
                             60 ;   1. RENSCAN (dry run): find every reference and its target, report the
                             61 ;      first bad one, add up how much the program grows;
                             62 ;   2. RENFIX: rewrite the references, moving the program as needed;
                             63 ; then RENNUMBER writes the new line numbers. The references are fixed
                             64 ; while the lines still have their old numbers, so finding a target is a
                             65 ; plain search; no table is needed.
                             66 ;
                             67 ; A program line is: line number (2 bytes, high first), length (the bytes
                             68 ; that follow, up to and including the 0DH), the tokenized text, 0DH. The
                             69 ; program ends with FFH, at BASPRG_END_H.
                             70 
                             71 ; ── ROM and RAM names: PC1500.inc (Calc-U-SDK, machines/pc1500/include),
                             72 ;    those with the same address in A01, A03 and A04. Take every ROM or
                             73 ;    RAM name from there rather than defining it here.
                             74 
                             75             .include "PC1500.inc"
                              1 ; PC1500.inc: generated by tools/export-inc-lh5801.py -- do not edit.
                              2 ; sdas (sdaslh5801) syntax: .include it, then use the names; values are absolute addresses.
                              3 ; PC-1500 / PC-1500A system ROM (C000H-FFFFH): the names with the same address in A01, A03
                              4 ; and A04.
                              5 ; Include exactly one of PC1500.inc (all revisions) or PC1500-A01/-A03/-A04.inc (one revision):
                              6 ; each per-revision file repeats the common names and adds that revision's own.
                              7 ;
                              8 ; Covers (MD5 of each ROM dump; the sources carry the same MD5 in their header):
                              9 ;   A01   PC-1500-ROM/dumps/a01/PC-1500-A01.BIN  MD5 fbc55a9a8743e619b7709721ff5bcbff
                             10 ;   A03   PC-1500-ROM/dumps/a03/PC-1500-A03.BIN  MD5 4bcf78a6d3d32e2a0349eb2d28987b8d
                             11 ;   A04   PC-1500-ROM/dumps/a04/PC-1500-A04.BIN  MD5 8ebec8b0ef358645df14807c31df7d06
                             12 ; A name marked [TAG] is defined only in that ROM's source; unmarked names are in all of them.
                             13 
                             14 ; ---- ROM entry points (SJP / JMP NAME) ----
                             15 
                     FFFFC001    16 SA_XREG_2RAM         .equ 0xC001   ; (CA) Transfers X-Reg to memory page 78XX (low byte of the address in D1)
                     FFFFC00E    17 SAVEVARPTR           .equ 0xC00E   ; (DA) Variable address from U-Reg and length from AR-X to the current-variable pointer (7883-7885)
                     FFFFC011    18 SAVEVARPTR_1         .equ 0xC011   ; Store address from U-Reg and Accumulator.
                     FFFFC400    19 BASIC_INT            .equ 0xC400   ; (E2) BASIC interpreter: Y-Reg points to command or line end
                     FFFFC401    20 BASIC_INT_1          .equ 0xC401   ; (40) Process command in U-Reg
                     FFFFC458    21 BCMD_LET             .equ 0xC458   ; BASIC command LET
                     FFFFC4AF    22 TRCROUTINE           .equ 0xC4AF   ; Trace routine
                     FFFFC4B6    23 BCMD_STOP            .equ 0xC4B6   ; BASIC command STOP
                     FFFFC50D    24 BCMD_END             .equ 0xC50D   ; Basic Command END
                     FFFFC515    25 BCMD_GOTO            .equ 0xC515   ; Basic Command GOTO
                     FFFFC529    26 DEFKEY_EVAL          .equ 0xC529   ; Evaluation of DEF keys (label addressing)
                     FFFFC5B4    27 BCMD_IF              .equ 0xC5B4   ; Basic Command IF
                     FFFFC5E0    28 BCMD_ON              .equ 0xC5E0   ; Basic-Command ON
                     FFFFC64E    29 BCMD_GOSUB           .equ 0xC64E   ; Basic Command GOSUB
                     FFFFC676    30 BCMD_REM             .equ 0xC676   ; Basic Command REM
                     FFFFC67C    31 BCMD_USING           .equ 0xC67C   ; Basic Command USING
                     FFFFC684    32 BCMD_DATA            .equ 0xC684   ; Basic Command DATA / ARUN / AREAD
                     FFFFC68C    33 BCMD_TRON            .equ 0xC68C   ; Basic Command TRON
                     FFFFC693    34 BCMD_TROFF           .equ 0xC693   ; Basic Command TROFF
                     FFFFC697    35 BCMD_DEGREE          .equ 0xC697   ; Basic Command DEGREE
                     FFFFC6A4    36 BCMD_RADIAN          .equ 0xC6A4   ; Basic Command RADIAN
                     FFFFC6A8    37 BCMD_GRAD            .equ 0xC6A8   ; Basic Command GRAD
                     FFFFC6AC    38 BCMD_RETURN          .equ 0xC6AC   ; Basic Command RETURN
                     FFFFC704    39 BCMD_NEXT            .equ 0xC704   ; Basic Command NEXT
                     FFFFC711    40 BCMD_FOR             .equ 0xC711   ; Basic Command FOR
                     FFFFC777    41 BCMD_POKE            .equ 0xC777   ; Basic Command POKE
                     FFFFC7A2    42 BCMD_RESTORE         .equ 0xC7A2   ; Basic Command RESTORE
                     FFFFC7B8    43 BCMD_READ            .equ 0xC7B8   ; Basic Command READ
                     FFFFC85F    44 BCMD_CLEAR           .equ 0xC85F   ; Basic Command CLEAR
                     FFFFC863    45 BCMD_CALL            .equ 0xC863   ; Basic Command CALL
                     FFFFC8FA    46 BCMD_INPUT           .equ 0xC8FA   ; Basic Command INPUT
                     FFFFC968    47 BCMD_LOCK            .equ 0xC968   ; Basic Command LOCK
                     FFFFC96A    48 BCMD_UNLOCK          .equ 0xC96A   ; Basic Command UNLOCK
                     FFFFC988    49 BCMD_DIM             .equ 0xC988   ; Basic Command DIM
                     FFFFC9E4    50 COLD_START           .equ 0xC9E4   ; Editor Cold Start
                     FFFFCA55    51 BTN_SHCL             .equ 0xCA55   ; SHIFT CL button (Clear All)
                     FFFFCA58    52 WARM_START           .equ 0xCA58   ; (42) Editor Warm
                     FFFFCA7A    53 EDITOR               .equ 0xCA7A   ; (44) Editor (display is retained)
                     FFFFCA80    54 EDITOR_ENTRY         .equ 0xCA80   ; (46) Editor Jump
                     FFFFCB61    55 BTN_RCL              .equ 0xCB61   ; RCL button
                     FFFFCB69    56 RSV_CHNG             .equ 0xCB69   ; Switching the RESERVE layers
                     FFFFCB9C    57 BTN_SHMODE           .equ 0xCB9C   ; SHIFT MODE button
                     FFFFCBA0    58 BTN_MODE             .equ 0xCBA0   ; MODE button
                     FFFFCBC7    59 BTN_INS              .equ 0xCBC7   ; INS Button
                     FFFFCBCF    60 BTN_DEL              .equ 0xCBCF   ; DEL Button
                     FFFFCBE4    61 BTN_RIGHT            .equ 0xCBE4   ; Cursor Right Button
                     FFFFCC1D    62 PRG_ENTER            .equ 0xCC1D   ; Programmatic "ENTER" by "@"
                     FFFFCC22    63 BTN_LEFT             .equ 0xCC22   ; Cursor Left Button
                     FFFFCC38    64 BTN_UP               .equ 0xCC38   ; Cursor Up Button
                     FFFFCC48    65 BTN_DOWN             .equ 0xCC48   ; Cursor Down Button
                     FFFFCC86    66 FIND_LINE            .equ 0xCC86   ; Finds address of the 1st program byte of a line number
                     FFFFCC8B    67 FIND_LINE_1          .equ 0xCC8B   ; Searches for line number.
                     FFFFCCC1    68 BTN_ENTER            .equ 0xCCC1   ; Enter Button
                     FFFFCCDE    69 INIT_IBUF_R          .equ 0xCCDE   ; Initializes "right boundary" of the input buffer with CR (0D)
                     FFFFCD6A    70 UNLOCK               .equ 0xCD6A   ; Unlock, cancles LOCK
                     FFFFCD71    71 BTN_OFF              .equ 0xCD71   ; Switch off the computer with the OFF button
                     FFFFCD89    72 ERR1                 .equ 0xCD89   ; (E4) Output Error 1 and return to the editor
                     FFFFCD8B    73 ERRN                 .equ 0xCD8B   ; (E0) Output error from UH
                     FFFFCDE6    74 INS2INBUF            .equ 0xCDE6   ; INSERT - Pass characters/tokens from U-Reg to input buffer
                     FFFFCE10    75 CHAR2INBUF           .equ 0xCE10   ; Character input in Input Buffer
                     FFFFCE38    76 DELFRMINBUF          .equ 0xCE38   ; DELETE (a character in the input buffer)
                     FFFFCE4A    77 DEFEVAL              .equ 0xCE4A   ; Evaluate programmed button; Clears input buffer.
                     FFFFCE87    78 RES_KEY_CODE         .equ 0xCE87   ; Determines the associated reserve key code for the function key
                     FFFFCE9F    79 RSRV_MEM_START       .equ 0xCE9F   ; (38) Determines reserve memory start address +8
                     FFFFCEAF    80 RSRV_TXT             .equ 0xCEAF   ; Determines the start address of the text that explains the reserve assignment for the set reserve key level I, II, or III.
                     FFFFCEC4    81 RESKEY_SRCH          .equ 0xCEC4   ; Searches reserve key code in reserve memory (from XH56)
                     FFFFCED0    82 TXFR_RSV_KEY         .equ 0xCED0   ; Change reserve key assignment
                     FFFFCF0B    83 TXFR_RSV_TXT         .equ 0xCF0B   ; Transfers text declaring reserve button level to reserve memory area
                     FFFFCF27    84 PRGLINE_TDI          .equ 0xCF27   ; Transfer, delete, insert line from Input buffer
                     FFFFCFCC    85 INIT_SYS_ADDR        .equ 0xCFCC   ; Initializes system addresses and turn off TRACE_PARAM
                     FFFFCFD0    86 INIT_SYS_ADDR_1      .equ 0xCFD0   ; Initialization of system addresses.
                     FFFFCFF7    87 INIT_SYS_ADDR_4      .equ 0xCFF7   ; Initializes FOR / GOSUB pointers. Sets the error flag.
                     FFFFCFFB    88 INIT_SYS_ADDR_5      .equ 0xCFFB   ; (3A) Initializes the BASIC stack, the keyboard and the input status
                     FFFFD00D    89 INIT_SYS_ADDR_6      .equ 0xD00D   ; Initialization of the program pointers.
                     FFFFD011    90 INPUT_EDITED         .equ 0xD011   ; Checks whether the inputs for an INPUT command are edited
                     FFFFD021    91 INBUF_CLR            .equ 0xD021   ; Clears the rest of the input buffer with "0D"
                     FFFFD02B    92 INBUF_CLR_1          .equ 0xD02B   ; Clear input buffers with "0D" and initializes Input buffer pointers
                     FFFFD030    93 INBUF_CLR_2          .equ 0xD030   ; Clears the input buffer and sets V-Reg to the beginning of the input buffer.
                     FFFFD034    94 INBUF_CLR_3          .equ 0xD034   ; Clears input buffer.
                     FFFFD03E    95 SYSMSG               .equ 0xD03E   ; (2A) Transfer system messages from memory page C3xx
                     FFFFD046    96 SYSMSG_1             .equ 0xD046   ; Transfers system messages.
                     FFFFD049    97 SYSMSG_3             .equ 0xD049   ; Transfers UL bytes from X-Reg to Y-Reg
                     FFFFD04C    98 VAR_ON_BSTK          .equ 0xD04C   ; Searches for variable on Basic stack, if not found C=0.
                     FFFFD065    99 POP_BSTK             .equ 0xD065   ; (06) Gets address from Basic-Stack to U-Reg
                     FFFFD071   100 PSH_BSTK             .equ 0xD071   ; (32) Save U-Reg on Basic Stack
                     FFFFD080   101 DEL_STD_VARS         .equ 0xD080   ; Delete variable (standard and dimensioned variable)
                     FFFFD091   102 DEL_DIM_VAR          .equ 0xD091   ; Delete dimensioned variables
                     FFFFD09C   103 DEL_DIM_VAR_1        .equ 0xD09C   ; Delete dimensioned variable if program and variable memory overlap
                     FFFFD0AA   104 DEL_DIM_VAR_2        .equ 0xD0AA   ; Delete standard variables (176 bytes) from XH 50.
                     FFFFD0AE   105 DEL_DIM_VAR_3        .equ 0xD0AE   ; Delete UL+1 bytes from X-Reg
                     FFFFD0B4   106 PRG_SEARCH           .equ 0xD0B4   ; Initializes pointer for search program
                     FFFFD0BC   107 PRG_SEARCH_1         .equ 0xD0BC   ; Loads address pointed to by X-Reg 2-bytes (line number) after search pointer
                     FFFFD0D2   108 COMPARE_BCD          .equ 0xD0D2   ; Compare BCD numbers in AR-X & AR-Y according to operand in Accumulator Set
                     FFFFD0F9   109 COMPARE_STR          .equ 0xD0F9   ; Comparison of two strings according to operator in the accumulator
                     FFFFD14C   110 COMPARE_STR_7        .equ 0xD14C   ; Passes number pointed to by Y-Reg to AR-X.
                     FFFFD14F   111 BCD_Y2ARX            .equ 0xD14F   ; BCD value pointed to by Y-Reg passed to AR-X. Jump if error.
                     FFFFD225   112 SEARCH_LINE_ADDR     .equ 0xD225   ; Finds address of line number which contains address to which X-Reg points and transfers this value to search pointers (78A6 f.).
                     FFFFD229   113 SEARCH_LINE_ADDR_1   .equ 0xD229   ; Finds the address of the program line pointed to by Y-Reg from the address pointed to by X-Reg. (like D225)
                     FFFFD246   114 ERR_LINE_2_INBUF     .equ 0xD246   ; Transfer line where error occurred to input buffer
                     FFFFD24E   115 PROC_LINE_2_INBUF    .equ 0xD24E   ; Transfer line of the instruction to be processed to input buffer
                     FFFFD26F   116 FIRST_LINE_2_INBUF   .equ 0xD26F   ; Transfers 1st line of program to input buffer
                     FFFFD277   117 LAST_LINE_2_INBUF    .equ 0xD277   ; Transfers last line of program to input buffer
                     FFFFD2B3   118 LINE_2_INBUF         .equ 0xD2B3   ; Transfers next line to Input buffer
                     FFFFD2D0   119 LINE_2_INBUF_4       .equ 0xD2D0   ; Transfer output line to which X-Reg points to Input buffer
                     FFFFD2D3   120 LINE_ADDR_SEARCH     .equ 0xD2D3   ; Searches for line address according to search pointer
                     FFFFD2E0   121 LINE_SEARCH          .equ 0xD2E0   ; Searches for line number according to U-Reg from merge start
                     FFFFD2E6   122 LINE_SEARCH_1        .equ 0xD2E6   ; (1A) Searches for the line number in U-Reg
                     FFFFD2EA   123 LINE_SEARCH_2        .equ 0xD2EA   ; Searches line number according to U-Reg from beginning of program memory
                     FFFFD2EC   124 LINE_SEARCH_3        .equ 0xD2EC   ; Searches for program line from U-Reg from X-Reg
                     FFFFD371   125 RES_VAR_SPACE        .equ 0xD371   ; Reserves space for simple variables
                     FFFFD386   126 RES_VAR_SPACE_2      .equ 0xD386   ; Reserves space for variables
                     FFFFD3C4   127 DELU_FROMX           .equ 0xD3C4   ; Deletes U-bytes from X-Reg
                     FFFFD3D5   128 DEC_2_HEX            .equ 0xD3D5   ; Conversion decimal to hexadecimal
                     FFFFD407   129 GET_VAR_NAME         .equ 0xD407   ; Retrieves the encoded name of variable pointed to by Y-Reg
                     FFFFD40D   130 GET_VAR_NAME_1       .equ 0xD40D   ; Find encoded variable name whose 1st letter is in UL and 2nd letter in Y-Reg.
                     FFFFD45D   131 GET_VAR_ADDR         .equ 0xD45D   ; (CE) Gets the address of the variable whose name is pointed to by Y-Reg
                     FFFFD461   132 GET_VAR_ADDR_1       .equ 0xD461   ; (0E) Find address of the variable whose name is stored in U-Reg
                     FFFFD52A   133 DEFAULT_VAR          .equ 0xD52A   ; Determines indexed default variable
                     FFFFD5F9   134 ARX_2_INT            .equ 0xD5F9   ; (D0) Convert AR-X to integer and load to U-Reg. D1 specifies the area.
                     FFFFD6C0   135 CALC_EXPR            .equ 0xD6C0   ; (2E) Calculates formula expression and transfers result to AR-X.
                     FFFFD6DF   136 CALC_EXPR_3          .equ 0xD6DF   ; (DE) Calculates formula pointed to by Y-Reg and transfers the result to AR-X.
                     FFFFD7CA   137 GET_VAR_INDEX        .equ 0xD7CA   ; Find index of variable
                     FFFFD925   138 STR_CONCAT           .equ 0xD925   ; Concatenate two strings
                     FFFFD993   139 BCMD_PEEK            .equ 0xD993   ; Basic commands PEEK#/PEEK
                     FFFFD99E   140 BCMD_NOT             .equ 0xD99E   ; Basic command NOT
                     FFFFD9AA   141 BCMD_INKY            .equ 0xD9AA   ; Basic INKEY$ command
                     FFFFD9B1   142 BCMD_CHR             .equ 0xD9B1   ; Basic CHR$ Command
                     FFFFD9CF   143 BCMD_STR             .equ 0xD9CF   ; Basic STRS command
                     FFFFD9D7   144 BCMD_LEN             .equ 0xD9D7   ; Basic VAL command
                     FFFFD9DD   145 BCMD_LEN_1           .equ 0xD9DD   ; Basic LEN / ASC Command
                     FFFFD9E7   146 ARUINT2ARX           .equ 0xD9E7   ; Transfers U-Reg as an integer to AR-X in the format '82 UH UL '.
                     FFFFD9F3   147 BCMD_RLM_STR         .equ 0xD9F3   ; Basic RIGHT$ / LEFT$ / MID$ Commands
                     FFFFDA44   148 BCMD_STATUS          .equ 0xDA44   ; Basic STATUS Command
                     FFFFDA5D   149 BCMD_MEM             .equ 0xDA5D   ; Basic MEM Command
                     FFFFDA71   150 MULT_16x16           .equ 0xDA71   ; (50) 16 * 16 Bit Multiplication (U-Reg * Y-Reg)
                     FFFFDA98   151 SEARCH_OP_TBL        .equ 0xDA98   ; Searches operator table by value in accumulator
                     FFFFDAA8   152 TWOSCOMP             .equ 0xDAA8   ; Forms a two's complement of U-Reg
                     FFFFDAB2   153 EVAL_USING           .equ 0xDAB2   ; Y-Reg points to a string with USING parameters. Evaluation and transfer to the using pointers.
                     FFFFDAB4   154 EVAL_USING_1         .equ 0xDAB4   ; Read USING parameters and update in memory. Jump in case of error.
                     FFFFDB87   155 IS_ARX_BCD           .equ 0xDB87   ; (26) Checks AR-X for BCD format and branches
                     FFFFDB95   156 ARX_IN_STRBUF        .equ 0xDB95   ; Checks whether the address in the AR-X is within the string buffer.
                     FFFFDBB1   157 IS_VAR_1DIM          .equ 0xDBB1   ; (28) Checks in $788C to see if the variable was one-dimensional.
                     FFFFDBB3   158 S_VAR_1DIM_1         .equ 0xDBB3   ; Checks whether the variable's number of dimensions equals A; if not, error 12 and branch to D1
                     FFFFDBBC   159 ADDR_2_UREG          .equ 0xDBBC   ; (F4) Loads U-Reg with address from main memory
                     FFFFDBD3   160 UREG_FRM_BSTK        .equ 0xDBD3   ; Gets U-Reg from basic stack
                     FFFFDBE0   161 UREG_2_BSTK          .equ 0xDBE0   ; Save U-Reg on the basic stack. Loads error code 0E to UH in case of stack overflow. If o.k. C = 0.
                     FFFFDBF5   162 ARX_2_BSTK           .equ 0xDBF5   ; Transfer AR-X to Basic Stack
                     FFFFDC0C   163 ARX_FRM_MEM          .equ 0xDC0C   ; Transfers AR-X to the memory X-Reg points to (8 bytes)
                     FFFFDC16   164 ARX_FRM_BSTK         .equ 0xDC16   ; (30) Get AR-X from Basic Stack
                     FFFFDC20   165 ARX_FRM_BSTK_1       .equ 0xDC20   ; Stores 8 bytes from address X-Reg to AR-X.
                     FFFFDCA6   166 FUNC_2_ARX           .equ 0xDCA6   ; (2C) Passes function result to AR-X. $DCA6
                     FFFFDCB6   167 CHAR_MEM_N_RANGE_    .equ 0xDCB6   ; (02) Is next character in main memory in specific ASCII code range
                     FFFFDCB7   168 CHAR_IN_RANGE        .equ 0xDCB7   ; (00) Checks whether character in U-Reg in specific ASCII code range
                     FFFFDCC5   169 CHECK_AT_END         .equ 0xDCC5   ; (C8) Branch if not end of command sequence or end of line
                     FFFFDCC6   170 CHECK_AT_END_U       .equ 0xDCC6   ; (04) Like (C8), but the character is already in U-Reg
                     FFFFDCD4   171 CHECK_CHAR_TOKEN     .equ 0xDCD4   ; (C2) Checks for the presence of a specific character or token.
                     FFFFDCD5   172 CHECK_CHAR_TOKEN_1   .equ 0xDCD5   ; (C4) Checks tokens/characters in U-Reg with data bytes If !=, branch.
                     FFFFDCE9   173 RTN_2_MAIN           .equ 0xDCE9   ; (4C) Return to a main program (after the last data byte)
                     FFFFDCED   174 RTN_2_MAIN_Y         .equ 0xDCED   ; (4E) Return to main program (after data byte).
                     FFFFDCF9   175 RTN_2_MAIN_4         .equ 0xDCF9   ; (48) Return to a main program (relative jump)
                     FFFFDCFD   176 RTN_2_DA             .equ 0xDCFD   ; (4A) Return to distance address. Restore Y-Reg $DCFD
                     FFFFDD08   177 LOAD_NEXT            .equ 0xDD08   ; (C0) Load next character/token into U-REG
                     FFFFDD13   178 DEC_YREG             .equ 0xDD13   ; (C6) Decrements Y-Reg for tokens in U-Reg by 2-bytes, or by 1-byte for characters. Correct program pointer
                     FFFFDD1A   179 CONV_ARX_IF_INT      .equ 0xDD1A   ; (D2) Convert AR-X with subroutine DD2D (10) if it is integer value.
                     FFFFDD2D   180 CONV_UREG            .equ 0xDD2D   ; (10) Convert U-Reg according to data bytes 00: Save U-Reg to AR-X in BCD format. (0-65535) 40: Save to (Y-Reg) in ASCII
                     FFFFDD2F   181 CONV_UREG_1          .equ 0xDD2F   ; Like subroutine (10) $DD2D
                     FFFFDDB5   182 UREG_2_MEM           .equ 0xDDB5   ; (F6) U-Reg transferred to main memory
                     FFFFDDC8   183 LOAD_XREG            .equ 0xDDC8   ; (CC) Load X-Reg with 16-bit value from memory page 78XX
                     FFFFDDD9   184 ARX_2_VAR            .equ 0xDDD9   ; (08) Transfers result from AR-X to a fixed variable or clock module
                     FFFFDE5E   185 VAR_2_ARX            .equ 0xDE5E   ; (0A) Variable, whose address is in AR-X, is transferred numerically to AR-X, if string: determine length
                     FFFFDE82   186 BCMD_TIME            .equ 0xDE82   ; Basic command TIME
                     FFFFDE97   187 CREATE_CSI           .equ 0xDE97   ; (0C) Gets length of the string from U-Reg and creates CSI in AR-X.
                     FFFFDEAF   188 CREATE_CSI_4         .equ 0xDEAF   ; (24) Creates CSI in AR-X
                     FFFFDEBC   189 CSI_ARX_2_XREG       .equ 0xDEBC   ; (DC) Loads CSI from AR-X address to X-Reg length to UL and accumulator
                     FFFFDEBE   190 CSI_ARX_2_XREG_1     .equ 0xDEBE   ; Transfers from address 7A UL, 16-bit address to X-Reg and length to UL.
                     FFFFDEC7   191 PRG_PNT_FRM_BSTK     .equ 0xDEC7   ; Get program pointer from basic stack
                     FFFFDED1   192 PRG_PNT_FRM_BSTK_1   .equ 0xDED1   ; (D6) Loads address pointer from memory to AR-Y:
                     FFFFDEE3   193 PROC_STAT_2_MEM      .equ 0xDEE3   ; (D4) Save the pointer of the current processing status to memory
                     FFFFDEFC   194 INST_2_BSTK          .equ 0xDEFC   ; Write address, line #, and start address of nth instruction to BSTK
                     FFFFDEFE   195 INST_2_BSTK_1        .equ 0xDEFE   ; Address, line number, program start of current instruction on BSTK
                     FFFFDF06   196 XFER_3_ADDR          .equ 0xDF06   ; Transfers 3 addresses (program pointer) within memory map Relocate 6 bytes starting from address 78UL to 78XL.
                     FFFFDF0F   197 STRING_2_CSI         .equ 0xDF0F   ; (36) Create CSI in AR-X for string. C=0 if no string found
                     FFFFDF23   198 SWITCH_CASE          .equ 0xDF23   ; (34) Syntax check and multiple branching Multiple branching after character test
                     FFFFDF3B   199 CHECK_CALC_MODE      .equ 0xDF3B   ; (D8) Checks calculator mode $DF3B
                     FFFFDF42   200 CHECK_QUOTES         .equ 0xDF42   ; Syntax check: Checks if the string enclosed in "..." max 80 characters.
                     FFFFDF44   201 CHECK_QUOTES_1       .equ 0xDF44   ; As above, check whether the string is enclosed by "...". If not UL=FF.
                     FFFFDF63   202 IS_STRING            .equ 0xDF63   ; (22) If string constant follows in main memory, save CSI to AR-X $DF63
                     FFFFDF72   203 FIND_NEXT_LINE       .equ 0xDF72   ; (20) Find next beginning of line from (Y-Reg)
                     FFFFDF80   204 UPDATE_PRG_PARAM     .equ 0xDF80   ; (18) Updates program parameters for next instruction
                     FFFFDF93   205 PRG_SA_2_XREG        .equ 0xDF93   ; (12) Loads program start address to X-Reg
                     FFFFDFA0   206 STR_2_STRBUF         .equ 0xDFA0   ; Inserts a string, the address of which is stored in AR-X, into the string buffer. Jump if overflow to D1. Update buffer pointers.
                     FFFFDFA1   207 STR_2_STRBUF_1       .equ 0xDFA1   ; Inserts String pointed to by X-Res into String buffer. Jump if overflow.
                     FFFFDFB4   208 STRBUF_2FULL         .equ 0xDFB4   ; Checks whether the string buffer can still hold the number of characters contained in the accumulator. If not, C=1.
                     FFFFDFC4   209 STRBUF_2_ARX         .equ 0xDFC4   ; Save String buff pointers to X-Reg and AR-X. Updating pointer with YL
                     FFFFDFC5   210 STRBUF_2_ARX_1       .equ 0xDFC5   ; Loads AR-X with a pointer to the string buffer.
                     FFFFDFE2   211 U_MINUS_X            .equ 0xDFE2   ; U-Reg=U-Reg-X-Reg. If overflow occurs C=0 and UH=16
                     FFFFDFEE   212 MEM_IN_UREG          .equ 0xDFEE   ; Calculates the free memory space "MEM" in U-Reg
                     FFFFDFF3   213 STATUS_2_UREG        .equ 0xDFF3   ; U-Reg = STATUS 1-2. Program start after X-Reg; length according to U.
                     FFFFDFF5   214 STATUS_2_UREG_1      .equ 0xDFF5   ; (16) U-Reg = U-Reg - X-Reg. Determines the difference between the X-Reg and the end of the program memory (STATUS 1-2).
                     FFFFDFFA   215 STATUS_1M2_UREG      .equ 0xDFFA   ; (14) U-Reg = STATUS 1-2 . Loads X with program start, U with length.
                     FFFFE000   216 RESET                .equ 0xE000   ; Reset routine
                     FFFFE153   217 IO_INT               .equ 0xE153   ; Initializes I/O module with table from E168.
                     FFFFE171   218 ISR_HANDLER          .equ 0xE171   ; (F8) Maskable interrupt routine
                     FFFFE22B   219 NMI_HANDLER          .equ 0xE22B   ; (FC) Non-Maskable Interrupt
                     FFFFE22C   220 TIMER_ISR            .equ 0xE22C   ; (FA) Timer Interrupt
                     FFFFE234   221 PVBANK               .equ 0xE234   ; (A0) PV-banking according to status of Bit 0 in $7900. If 0, PV=1.
                     FFFFE23D   222 WAITNOKEYS           .equ 0xE23D   ; Waits until no more keys are pressed
                     FFFFE243   223 WAIT_4_KB            .equ 0xE243   ; Entering a Character Using the Keyboard (Page 324:Keyboard Status)
                     FFFFE33F   224 AUTO_OFF             .equ 0xE33F   ; Auto-Power-Off Routine
                     FFFFE418   225 ISKEY                .equ 0xE418   ; Checks whether key is pressed. If not, Z=1.
                     FFFFE41A   226 ISKEY_1              .equ 0xE41A   ; Keyboard query. If no key is pressed Z=0.
                     FFFFE42C   227 KEY_2_ASCII          .equ 0xE42C   ; Keyboard query: ASCII code in accumulator. If no key pressed: C=1.
                     FFFFE451   228 CHK_BRK              .equ 0xE451   ; (A6) Checks if Break was pressed. If so, Z=0; if no Z=1.
                     FFFFE457   229 BCMD_OPN             .equ 0xE457   ; Basic command OPN
                     FFFFE4A0   230 STR_COMP             .equ 0xE4A0   ; (9E) Comparison of two strings
                     FFFFE4A8   231 TOK_TABL_SRCH        .equ 0xE4A8   ; (BE) Searches 1st token table below C000 If CE-158 or CE-150 connected C = 1. With CE-150 UH =2, CE-158 UH = 1.
                     FFFFE4B7   232 TOK_TABL_SRCH_3      .equ 0xE4B7   ; (BC) $E4B7 Searches for the next lower token table (8000-BFFF) based on the address area pointed to by X-Reg.
                     FFFFE4CE   233 TOK_TABL_SRCH_7      .equ 0xE4CE   ; Searches for token table whose number is in UL
                     FFFFE4E7   234 BCMD_INPUTNUM        .equ 0xE4E7   ; INPUT# - Routine
                     FFFFE4EB   235 BCMD_PRINT           .equ 0xE4EB   ; Basic-Command PRINT
                     FFFFE52B   236 WRITE_2_CLOCK        .equ 0xE52B   ; Writes to clock chip
                     FFFFE573   237 TIMER_MODE           .equ 0xE573   ; (5A) Timer-mode-select routine. PD 1990AC timer module is switched to its various operating modes via its inputs C0, C1, C2, which are fed via I/O ports PC3, PC4 and PC5 (#F008).
                     FFFFE59A   238 ARX_2_TIME           .equ 0xE59A   ; Transfers TIME from AR-X to clock module
                     FFFFE5B4   239 TIME2ARX             .equ 0xE5B4   ; Reads clock chip to AR-X
                     FFFFE5BF   240 BCMD_BEEP            .equ 0xE5BF   ; Basic command BEEP
                     FFFFE655   241 BEEP_ON_OFF          .equ 0xE655   ; (A2) Beep-On/Off
                     FFFFE669   242 BEEP_STD             .equ 0xE669   ; Standard Beep
                     FFFFE66F   243 BEEP                 .equ 0xE66F   ; Beep with duration in X-Reg and pitch in UL
                     FFFFE6A5   244 BCMD_PAUSE           .equ 0xE6A5   ; Basic command PAUSE
                     FFFFE7AC   245 BCMD_GPRINT          .equ 0xE7AC   ; Basic command GPRINT
                     FFFFE83E   246 BCMD_GCURSOR         .equ 0xE83E   ; Basic command GCURSOR
                     FFFFE846   247 BCMD_CURSOR          .equ 0xE846   ; Basic command CURSOR
                     FFFFE865   248 BCMD_CLS             .equ 0xE865   ; Basic Command CLS
                     FFFFE86A   249 BCMD_WAIT            .equ 0xE86A   ; Basic Command WAIT
                     FFFFE88C   250 TIME_DELAY           .equ 0xE88C   ; Time delay by 15.625 ms * U-Reg
                     FFFFE8CA   251 PRGM_DISP            .equ 0xE8CA   ; Display Program
                     FFFFE9EB   252 STATUS_CHK           .equ 0xE9EB   ; Checks display and input status. Checks computer status.
                     FFFFEA78   253 USING_FORMAT         .equ 0xEA78   ; (96) Using formatting. If error C=1.
                     FFFFEB40   254 ARX_2_ASCII          .equ 0xEB40   ; (86) Converts AR-X to ASCII according to USING parameters
                     FFFFEC2F   255 TRUNC_DEC            .equ 0xEC2F   ; Truncates trailing zeros of the decimal places (Y points behind the last digit kept) from the ASCII number string below 7A28 in the Y-Reg. (Truncation of the decimal places).
                     FFFFEC3C   256 ARX_9DEC_CHK         .equ 0xEC3C   ; Checks whether the value in AR-X can be completely represented with 9 decimal places. If not, C=1.
                     FFFFEC5C   257 STR_2_OUTBUF         .equ 0xEC5C   ; (94) Transfers string whose address is in the X-Reg (lengh in UL) to free area of the output buffer. If error C=1.
                     FFFFEC6C   258 ARX_2_BCD            .equ 0xEC6C   ; If AR-X contains numeric value, convert if needed, integer to BCD:
                     FFFFEC74   259 BCD_2_ASCII_OUTBUF   .equ 0xEC74   ; (98) Converts AR-X from BCD to ASCII and transfers to Output buffer
                     FFFFEC82   260 XREG_STR_2_OUTBUF    .equ 0xEC82   ; Transfers string pointed to by X-Reg into output buffer. Then writes
                     FFFFEC9C   261 CLR_NO_CURSOR        .equ 0xEC9C   ; Clears LCD if cursor is not allowed and sets matrix pointer to 00
                     FFFFECAE   262 INIT_CURS            .equ 0xECAE   ; Deletes cursor flag and matrix pointer
                     FFFFECB2   263 INIT_MTRX            .equ 0xECB2
                     FFFFECB7   264 ARX_2_OUTBUF         .equ 0xECB7   ; (97) Transfers value to output buffer
                     FFFFECD6   265 ARX_2_OUTBUF_5       .equ 0xECD6   ; Transfer AR-X formatted to Output Buffer
                     FFFFECE3   266 XFER_2_OUTBUF        .equ 0xECE3   ; Xfer value (string/numeric) to OUTBUF and resets OUTBUF pointer.
                     FFFFECEB   267 USING_PARAM          .equ 0xECEB   ; (9A) Executes using command pointed to by Y-Reg. If an error occurs C=1.
                     FFFFECFA   268 OUTBUF_2_LCD         .equ 0xECFA   ; Output of 26 characters of the output buffer
                     FFFFED00   269 OUTBUF_2_LCD_1       .equ 0xED00   ; (92) Output text on LCD. U-Reg contains start address; A the length.
                     FFFFED3B   270 XREG_2_LCD           .equ 0xED3B   ; Outputs text from U-Reg on LCD, # characters in XL. The output is independent of the value of the matrix pointer. Its old value is then restored.
                     FFFFED4D   271 CHAR_OUT             .equ 0xED4D   ; Output a character at the next matrix column
                     FFFFED57   272 CHAR_OUT_1           .equ 0xED57   ; Output of the character in accumulator at next matrix column.
                     FFFFED5B   273 CHAR_OUT_2           .equ 0xED5B   ; (8A) Output of ASCII character in accumulator starting at matrix column address pointed to by X-Reg. Second character set is recognized.
                     FFFFED7D   274 CHAR_2_HEX           .equ 0xED7D   ; Converts characters in the accumulator to HEX nibble
                     FFFFED95   275 ASCII_2_HEX          .equ 0xED95   ; Convert 2 ASCII characters to a hex byte
                     FFFFEDAB   276 MTRX_IN_RANGE        .equ 0xEDAB   ; (90) Checks whether the matrix pointer is still in the permissible range 0-155. Set C=1 if not.
                     FFFFEDB1   277 MTRX_INC             .equ 0xEDB1   ; (8E) Increases matrix pointer if still in the permissible range 0-155 C=1 if not.
                     FFFFEDC1   278 LCD_CACHE            .equ 0xEDC1   ; Saves the LCD display to 7B10-7BFF
                     FFFFEDD8   279 LCD_RESTORE          .equ 0xEDD8   ; Retrieve LCD display from $7B10-$7BFF
                     FFFFEDEF   280 GPRINT_OUT           .equ 0xEDEF   ; Outputs the accumulator as a hex value at the next matrix column
                     FFFFEDF6   281 GPRINT_OUT_1         .equ 0xEDF6   ; (88) Output of accumulator as "GPRINT" value on LCD
                     FFFFEE1F   282 XREG_2_MATRIX_COL    .equ 0xEE1F   ; (8C) Calculate in X-Reg matrix column address from pointer in $7875
                     FFFFEE22   283 XREG_2_MATRIX_COL_1  .equ 0xEE22   ; Calculated from the accumulator matrix column address in the X-Reg.
                     FFFFEE48   284 CHAR_2_ADDR          .equ 0xEE48   ; Retrieves the address in character set table for characters in the accumulator. 2nd Character set is taken into account.
                     FFFFEE71   285 LCD_CLR              .equ 0xEE71   ; (F2) Clears the LCD display
                     FFFFEE78   286 LCD_CLR_1            .equ 0xEE78   ; Clears area from (UH00)-(UH4D)
                     FFFFEE80   287 SAVE_LCD_CURS        .equ 0xEE80   ; Saves the cursor parameters (787C-787F to 786C-786F) and marks the display as saved
                     FFFFEE99   288 RESTORE_LCD_CURS     .equ 0xEE99   ; Transfer back cursor parameters and display.
                     FFFFEEB0   289 LCD_CHARS_OPEN       .equ 0xEEB0   ; Determines from A number of characters that can be displayed.
                     FFFFEECB   290 BCMD_POINT           .equ 0xEECB   ; Basic command POINT
                     FFFFEF00   291 CURSOR_OFF           .equ 0xEF00   ; (84) Turns off the blinking cursor.
                     FFFFEF05   292 USING_2_STK          .equ 0xEF05   ; Saves USING parameters on processor stack ($7895-$7897)
                     FFFFEF1B   293 ARX_2_STRNG          .equ 0xEF1B   ; Convert AR-X to string
                     FFFFEF35   294 STK_2_USING          .equ 0xEF35   ; Gets USING parameters from stack
                     FFFFEF44   295 TXT_2_LCD            .equ 0xEF44   ; Outputs text on LCD display
                     FFFFEF5B   296 TXT_2_LCD_2          .equ 0xEF5B   ; Text output on LCD from (AR-Y)
                     FFFFEF67   297 PREP_LCD_OUT         .equ 0xEF67   ; Prepare the LCD output
                     FFFFEF81   298 OUTBUF_CLR           .equ 0xEF81   ; Clears output buffer
                     FFFFEFB6   299 SUBTR                .equ 0xEFB6   ; Subtraction: AR-X = ARX - AR-Y
                     FFFFEFBA   300 ADDIT                .equ 0xEFBA   ; (F0) Addition: AR-X = AR-X + AR-Y
                     FFFFF019   301 SQUARE               .equ 0xF019   ; AR-X = AR-X * AR-X
                     FFFFF01A   302 MULTIPLY             .equ 0xF01A   ; (7E) Multiplication: AR-X = AR-X* AR-Y
                     FFFFF067   303 ADD_N_AR             .equ 0xF067   ; Adds the mantissas of those AR to the AR-X that are preselected by the value in the accumulator. If bit# is set 7:AR-W, 6:AR-V, 5:AR-U, 4:AR-Y, 3:AR-Z are added.
                     FFFFF080   304 RECIPRICAL           .equ 0xF080   ; (6E) Reciprocal of AR-X AR-X=1/AR-X (if error C=1).
                     FFFFF084   305 DIVISION             .equ 0xF084   ; (58) Division: AR-X = AR-X / AR- Y
                     FFFFF0E9   306 SQR_ROOT             .equ 0xF0E9   ; AR-X = SQR (AR-X)
                     FFFFF161   307 BCMD_LN              .equ 0xF161   ; Basic command LN
                     FFFFF165   308 BCMD_LOG             .equ 0xF165   ; Basic command LOG
                     FFFFF1CB   309 BCMD_EXP             .equ 0xF1CB   ; Basic command EXP
                     FFFFF1D4   310 EXPONENT             .equ 0xF1D4   ; AR-X = 10 to the power of AR-X
                     FFFFF391   311 BCMD_COS             .equ 0xF391   ; Basic command COS
                     FFFFF39E   312 BCMD_TAN             .equ 0xF39E   ; Basic command TAN
                     FFFFF3A2   313 BCMD_SIN             .equ 0xF3A2   ; Basic command SIN
                     FFFFF492   314 BCMD_ACS             .equ 0xF492   ; Basic command ACS
                     FFFFF496   315 BCMD_ATN             .equ 0xF496   ; Basic command ATN
                     FFFFF49A   316 BCMD_ASN             .equ 0xF49A   ; Basic command ASN
                     FFFFF531   317 BCMD_DEG             .equ 0xF531   ; Basic command DEG
                     FFFFF564   318 BCMD_DMS             .equ 0xF564   ; Basic command DMS
                     FFFFF597   319 BCMD_ABS             .equ 0xF597   ; Basic command ABS
                     FFFFF59D   320 BCMD_SGN             .equ 0xF59D   ; Basic command SGN
                     FFFFF5B5   321 BCMD_PI              .equ 0xF5B5   ; Basic command PI, Loads PI to AR-Y.
                     FFFFF5BE   322 BCMD_INT             .equ 0xF5BE   ; Basic command INT
                     FFFFF5DD   323 BCMD_RND             .equ 0xF5DD   ; Basic command RND
                     FFFFF5EB   324 RAND_GEN             .equ 0xF5EB   ; Create random number in AR-X
                     FFFFF61B   325 RAND_GEN_5           .equ 0xF61B   ; (5C) Generates RANDOM number and updates RND pointer
                     FFFFF63C   326 RAND_GEN_7           .equ 0xF63C   ; Sets the 11th and 12th digit (byte 7) of the result to 00
                     FFFFF641   327 BCMD_RANDOM          .equ 0xF641   ; Basic command RANDOM
                     FFFFF65D   328 ARX_2_BCD_ABS        .equ 0xF65D   ; Converts AR-X into BCD form. AR-X to A. (absolute value).
                     FFFFF661   329 ARX_2_BCD_ABS_1      .equ 0xF661   ; (E8) $F661 Converts AR-X to BCD form. Value already in A. (absolute value)
                     FFFFF663   330 ARX_2_BCD_ABS_2      .equ 0xF663   ; (52) $F663 Converts AR-X to BCD form
                     FFFFF6A9   331 RND_2DEC_PLACES      .equ 0xF6A9   ; Limit result to 2 decimal places
                     FFFFF6B4   332 XFER_DEC_ARX2ARY     .equ 0xF6B4   ; Transfers decimal places from AR-X to AR-Y, whereby their position from AR-X is retained.
                     FFFFF6E6   333 SIGN_TEST            .equ 0xF6E6   ; (7C) Determines the sign of the result and puts it on the stack
                     FFFFF6FB   334 LDA_SGN_ARX          .equ 0xF6FB   ; (6C) Loads signs from AR-X into Accumulator, clears signs from AR-X.
                     FFFFF701   335 XFER_ARY_2_ARS       .equ 0xF701   ; Transfers AR-Y to AR-S
                     FFFFF707   336 XFER_ARX_2_ARS       .equ 0xF707   ; (80) Transfers AR-X to AR-S
                     FFFFF70D   337 XFER_ARX_2_ARY       .equ 0xF70D   ; (E6) Transfers AR-X to AR-Y
                     FFFFF715   338 XFER_ARS_2_ARY       .equ 0xF715   ; (68) Transfers AR-S to AR-Y
                     FFFFF71B   339 XFER_SM_ARY2ARX      .equ 0xF71B   ; Transfers sign and mantissa from AR-Y to AR-X
                     FFFFF71F   340 XFER_SM_ARZ2ARX      .equ 0xF71F   ; Transfers sign and mantissa from AR-Z to AR-X
                     FFFFF725   341 XFER_SM_ARY2ARZ      .equ 0xF725   ; Transfers sign and mantissa from AR-Y to AR-Z
                     FFFFF729   342 XFER_SM_ARX2ARY      .equ 0xF729   ; (82) The sign and mantissa of BCD value in AR-X transferred to AR-Y.
                     FFFFF72F   343 XFER_SM_ARX2ARZ      .equ 0xF72F   ; (78) Transfers sign and mantissa from AR-X to AR-Z
                     FFFFF733   344 XREG_2_YREG          .equ 0xF733   ; Block shift: 7 bytes from (X-Reg) to (Y-Reg)
                     FFFFF737   345 XFER_ARS_2_ARX       .equ 0xF737   ; Transfer AR-S to AR-X.
                     FFFFF73D   346 XFER_ARY_2_ARX       .equ 0xF73D   ; Transfers AR-Y to AR-X
                     FFFFF747   347 CLR_SM_ARY           .equ 0xF747   ; (70) Clears the sign and mantissa of AR-Y
                     FFFFF74B   348 CLR_SM_ARZ           .equ 0xF74B   ; Clears the sign and mantissa of AR-Z
                     FFFFF74F   349 CLR_SM_ARW           .equ 0xF74F   ; Clears sign and mantissa of AR-W
                     FFFFF753   350 CLR_ARY              .equ 0xF753   ; Clears arithmetic register AR-Y (8 bytes from 7A10)
                     FFFFF757   351 CLR_ARITHMETIC_REGS  .equ 0xF757   ; Clears arithmetic registers
                     FFFFF75B   352 CLR_ARITHMETIC_REGS_1 .equ 0xF75B   ; Clears 8 bytes from (X-Reg).
                     FFFFF75F   353 CLR_ARITHMETIC_REGS_2 .equ 0xF75F   ; (76) Clears sign and mantissa in AR-X
                     FFFFF761   354 CLR_ARITHMETIC_REGS_3 .equ 0xF761   ; Clear 7 bytes from (X-Reg).
                     FFFFF763   355 CLR_N_XREG           .equ 0xF763   ; (BA) Delete UL+1 bytes from (X-Reg)
                     FFFFF769   356 ARW_SHR_4BITS        .equ 0xF769   ; AR-W shift one nibble to the right (/10)
                     FFFFF76D   357 ARZ_SHR_4BITS        .equ 0xF76D   ; Push AR-Z right one nibble (/10)
                     FFFFF771   358 ARY_SHR_4BITS        .equ 0xF771   ; Shifts AR-Y one nibble to the right (/10)
                     FFFFF775   359 ARX_SHR_4BITS        .equ 0xF775   ; (74) Push AR-X one nibble to the right (/10)
                     FFFFF777   360 X_REG_SHR_4BITS      .equ 0xF777   ; Shift 7 bytes from (X-Reg) one nibble to the right (/10)
                     FFFFF78C   361 ARS_SHL_4BITS        .equ 0xF78C   ; Push AR-S left one nibble (*10)
                     FFFFF794   362 ARW_SHL_4BITS        .equ 0xF794   ; Push AR-W one nibble to the left (*10)
                     FFFFF798   363 ARZ_SHL_4BITS        .equ 0xF798   ; Push AR-Z left one nibble (*10)
                     FFFFF79C   364 ARX_SHL_4BITS        .equ 0xF79C   ; (EA) Push AR-X left one nibble (*10)
                     FFFFF7A7   365 RND2ARX              .equ 0xF7A7   ; (5E) Transfer random number from RND pointer to AR-X
                     FFFFF7B0   366 SET_HB_XYREGS        .equ 0xF7B0   ; (54) Make pointer to arithmetic register
                     FFFFF7B5   367 SWAP_ARX_ARS         .equ 0xF7B5   ; (64) Swaps AR-X with AR-S
                     FFFFF7B9   368 SWAP_ARX_ARY         .equ 0xF7B9   ; (66) Swaps AR-X with AR-Y
                     FFFFF7BF   369 SWAP_BYTES           .equ 0xF7BF   ; Swaps UL+1 bytes between (X-Reg) and (Y-Reg)
                     FFFFF7C8   370 ADD_ARU_ARX          .equ 0xF7C8   ; Add AR-U to AR-X
                     FFFFF7CC   371 ADD_SM_ARX_ARX       .equ 0xF7CC   ; (EE) Add the sign and mantissa of AR-X and AR-Y store them in AR-X.
                     FFFFF7CE   372 ADD_SM_ARY_ARX       .equ 0xF7CE   ; (72) Adds the mantissa of the AR-Y to the AR-X.
                     FFFFF7D9   373 ARX_MINUS_ARV        .equ 0xF7D9   ; AR-X = AR-X-AR-V.
                     FFFFF7DD   374 ARX_MINUS_ARV_1      .equ 0xF7DD   ; (7A) AR-X = AR-X-AR-V.
                     FFFFF7DF   375 ARX_MINUS_ARV_2      .equ 0xF7DF   ; Subtract from AR-X the AR pointed to by Y-Reg on entry.
                     FFFFF7E1   376 ARX_MINUS_ARV_3      .equ 0xF7E1   ; From the arithmetic register pointed to by X-Reg, subtract AR pointed to by Y-Reg.
                     FFFFF7EB   377 ARX_MINUS_ARV_5      .equ 0xF7EB   ; Calculates the decimal to AR-X in AR-X.
                     FFFFF805   378 ARX_MINUS_ARV_8      .equ 0xF805   ; Accumulator contains the number of places by which the AR pointed to by the X-Reg is shifted to the right
                     FFFFF85A   379 ARX_MINUS_ARV_20     .equ 0xF85A   ; Loads auxiliary constants to AR-Y according to the evaluation of the display according to 'RAD' or 'DEG'.
                     FFFFF87B   380 ARX_MINUS_ARV_26     .equ 0xF87B   ; Transfers auxiliary constants to AR-Y.
                     FFFFF883   381 ARX_MINUS_ARV_28     .equ 0xF883   ; Loads AR-Y with auxiliary constant.
                     FFFFF887   382 ARX_MINUS_ARV_29     .equ 0xF887   ; Loads AR-Y with auxiliary constant.
                     FFFFF88B   383 XFER_06_2_ARY        .equ 0xF88B   ; (62) Transfers 0.6 to AR-Y (FF 00 60 ...).
                     FFFFF88F   384 XFER_1_2_ARY         .equ 0xF88F   ; (6A) Transfers numerical value 1 to AR-Y.
                     FFFFF89C   385 ARX_POW_ARY          .equ 0xF89C   ; AR-X=AR-X to the power of AR-Y.
                     FFFFF92B   386 ARX_INT_2_BCD        .equ 0xF92B   ; Convert AR-X from integer to BCD format.
                     FFFFF957   387 TOK_INBUF            .equ 0xF957   ; Tokenizer program Converts subsets of ASCII character strings into tokens, provided these could be fount in the token tables. The input buffer is
                     FFFFF959   388 TOK_INBUF_1          .equ 0xF959   ; Tokenizer (string flag already in UH).
                     FFFFF97B   389 TOK_INBUF_5          .equ 0xF97B   ; Convert input line into tokens and use formula interpreter
                     FFFFF9C7   390 TOK_INBUF_14         .equ 0xF9C7   ; Searches the token tables for the word in the input buffer (tokenizer)
                     FFFFFA58   391 DEC_OPN              .equ 0xFA58   ; Steps the OPN_TBL value in A to the next lower token table (2K steps)
                     FFFFFA65   392 SET_PV               .equ 0xFA65   ; Sets PV bit and PV byte according to Carry bit 0 or 1.
                     FFFFFA74   393 TOKEN_CHECK          .equ 0xFA74   ; (3C) Checks whether a certain token table (whose right-shifted high-byte address is in the accumulator, exists. If not, C=0.
                     FFFFFA75   394 TOKEN_CHECK_1        .equ 0xFA75   ; Checks whether there is a corresponding token table for a token.
                     FFFFFA89   395 TOK_PROCESS          .equ 0xFA89   ; (1C) Processes tokens corresponding to data bytes
                     FFFFFB2A   396 PV_BANK              .equ 0xFB2A   ; (1E) Performs PV banking according to PV byte $79D0.
                     FFFFFB38   397 PV_BANK_2            .equ 0xFB38   ; Execution of functions and trace.
                     FFFFFB9D   398 TRACE                .equ 0xFB9D   ; (3E) Determine and run through the trace routine.
                     FFFFFBCB   399 STRXFR               .equ 0xFBCB   ; Transfer string to output buffer or output to string buffer
                            400 
                            401 ; ---- RAM (LDA (NAME), STA (NAME), ...) ----
                            402 
                     785D   403 KATAFLAGS            .equ 0x785D   ; Katakana displayed flags
                     785E   404 KATACHAR             .equ 0x785E   ; Address of Katakana character codes (H)
                     7860   405 ST_ROM_MOD           .equ 0x7860
                     7863   406 RAM_ST_H             .equ 0x7863   ; Start of RAM pointer (H)
                     7864   407 RAM_END_H            .equ 0x7864   ; End of RAM pointer (H)
                     7865   408 BASPRG_ST_H          .equ 0x7865   ; Start of Basic program in RAM (H)
                     7867   409 BASPRG_END_H         .equ 0x7867   ; End of Basic program in RAM (H)
                     7869   410 BASPRG_EDT_H         .equ 0x7869   ; Start of Basic program edit (H)
                     786B   411 BEEP_PTR             .equ 0x786B   ; BEEP and RMT flags
                     7871   412 WAIT_CFG             .equ 0x7871   ; WAIT setting
                     7872   413 WAIT_CTR_H           .equ 0x7872   ; WAIT time counter (H)
                     7874   414 CURSOR_ENA           .equ 0x7874   ; Flags: 01=Cursor enabled, 80=display currently saved 7B10-7BAB
                     7875   415 CURSOR_PTR           .equ 0x7875   ; CURSOR POINTER (current display column number)
                     7876   416 CHARPOS_LCD          .equ 0x7876   ; Character position number in display, with INPUT statement
                     7878   417 BEEP_FREQ            .equ 0x7878   ; BEEP frequency
                     7879   418 CASS_FLAG            .equ 0x7879   ; Cassette Operation Parameter (tape interface flag)
                     787C   419 CURSOR_BLNK          .equ 0x787C   ; Flags: 01=blink cursor enabled, 80=a character is now blinked
                     787D   420 BLNKD_CHAR_CODE      .equ 0x787D   ; Code of character blinked
                     787E   421 CURS_POS_NBUF_H      .equ 0x787E   ; Position of blink cursor in buffer (H)
                     787F   422 CURS_POS_NBUF_L      .equ 0x787F   ; Position of blink cursor in buffer (L)
                     7880   423 DISPARAM             .equ 0x7880   ; Display Parameter: determines display at READY
                     7882   424 STK_PTR_GSB_FOR      .equ 0x7882   ; Stack pointer for GOSUB and FOR
                     7883   425 CURVARADD_H          .equ 0x7883   ; Current variable address (H)
                     7884   426 CURVARADD_L          .equ 0x7884   ; Current variable address (L)
                     7885   427 CURVARTYPE           .equ 0x7885   ; Current variable type
                     7886   428 LASTVARADD_H         .equ 0x7886   ; Last variable address (H)
                     788A   429 BREAKPARAM           .equ 0x788A   ; BREAK flag parameter
                     788B   430 INBUFPTR_L           .equ 0x788B   ; Input Buffer pointer (L)
                     788C   431 NUMARGS              .equ 0x788C   ; Number of function input arguments, array dim 1/2
                     788D   432 TRACE_ON             .equ 0x788D   ; TRACE ON/OFF pointer: 00=OFF, >0=ON
                     788E   433 TRACE_PARAM          .equ 0x788E   ; TRACE Parameter
                     7890   434 FORNXT_STK_PTR       .equ 0x7890   ; FOR/NEXT stack pointer (L)
                     7891   435 GOSB_STK_PTR_L       .equ 0x7891   ; GOSUB stack pointer (L)
                     7892   436 BAS_DATA_STK_L       .equ 0x7892   ; BASIC DATA STACK pointer (L)
                     7893   437 BAS_PENOP_STK_L      .equ 0x7893   ; BASIC PENDING OP STACK pointer (L)
                     7894   438 STR_BUF_PTR_L        .equ 0x7894   ; String Buffer Pointer (L)
                     7895   439 USINGF               .equ 0x7895   ; USING F/F (format, decimal, comma, etc.)
                     7896   440 USINGM               .equ 0x7896   ; USING M integer part
                     7897   441 USING_CHR            .equ 0x7897   ; USING & character string
                     7898   442 USINGMD              .equ 0x7898   ; USING m decimal part
                     7899   443 VAR_START_H          .equ 0x7899   ; START OF VARIABLES in main memory (H)
                     789A   444 VAR_START_L          .equ 0x789A   ; START OF VARIABLES in main memory (L)
                     789B   445 ERL                  .equ 0x789B   ; ERL, Error code
                     789C   446 CURR_LINE_H          .equ 0x789C   ; Current line number (H)
                     789D   447 CURR_LINE_L          .equ 0x789D   ; Current line number (L)
                     789E   448 CURR_TOP_H           .equ 0x789E   ; Beginning address of current program (H)
                     78A0   449 PREV_ADD_H           .equ 0x78A0   ; Previous address (of preceeding line) (H)
                     78A2   450 PREV_LINE_H          .equ 0x78A2   ; Previous line number (H)
                     78A4   451 PREV_TOP_H           .equ 0x78A4   ; Begginning of program containing previous line (H)
                     78A6   452 SRCH_ADD_H           .equ 0x78A6   ; Address of linefound during search (H)
                     78A7   453 SRCH_ADD_L           .equ 0x78A7   ; Address of linefound during search (L)
                     78A8   454 SRCH_LINE_H          .equ 0x78A8   ; Line number found after search (H)
                     78A9   455 SRCH_LINE_L          .equ 0x78A9   ; Line number found after search (L)
                     78AA   456 SRCH_TOP_H           .equ 0x78AA   ; Beginning of program containing SEARCH line (H)
                     78AB   457 SRCH_TOP_L           .equ 0x78AB   ; Beginning of program containing SEARCH line (L)
                     78B2   458 ERR_ADD_H            .equ 0x78B2   ; Error address (H)
                     78B4   459 ERR_LINE_H           .equ 0x78B4   ; Error line number (H)
                     78B5   460 ERR_LINE_L           .equ 0x78B5   ; Error line number (L)
                     78B6   461 ERR_TOP_H            .equ 0x78B6   ; Beginning address of program containing ERROR line (H)
                     78B8   462 ON_ERR_ADD_H         .equ 0x78B8   ; Address jumped to when error occures (H)
                     78BE   463 DATA_PTR_H           .equ 0x78BE   ; Pointer for data statement (H)
                     79D0   464 PU_PV                .equ 0x79D0   ; PU/PV flag, ROM Bank: 00=ROM 1, 01=ROM 2
                     79D1   465 OPN_TBL              .equ 0x79D1   ; Token table of the OPN device, &F0xx tokens are looked up from here: (PV << 7) | (table address high byte >> 1). 60=C000 (LCD), 5C=B800 (CMT), 58=B000 (MGP), C4=LPRT, C0=COM
                     7A00   466 ARX                  .equ 0x7A00   ; Floating-Point accumulator
                     7A08   467 ARZ                  .equ 0x7A08   ; Scratch register (7A00-7A07)
                     7A10   468 ARY                  .equ 0x7A10   ; Second operand (7A10-7A17)
                     7A18   469 ARU                  .equ 0x7A18   ; Scratch register (7A18-7A1F)
                     7A20   470 ARV                  .equ 0x7A20   ; Scratch register (7A2-7A27)
                     7A30   471 ARS                  .equ 0x7A30   ; Temporary storage register (7A30-7A37)
                     7B09   472 KEY_REPEAT           .equ 0x7B09   ; Key repeat speed
                     7B0D   473 CURS_BLNK_CTR        .equ 0x7B0D   ; Cursor blink counter
                     7B0E   474 CURS_CTRL            .equ 0x7B0E   ; Cursor Control Parameter
                     7B0F   475 KEY_LAST             .equ 0x7B0F   ; Last pressed key code
                     7BB0   476 IN_BUF               .equ 0x7BB0   ; Input Buffer (7BB0-7BFF)
                            477 
                            478 ; ---- I/O, ME1 addresses (LDA #(NAME), STA #(NAME), ...) ----
                            479 
                     FFFFB00A   480 CE150_MSK_REG        .equ 0xB00A
                     FFFFB00B   481 CE150_IF_REG         .equ 0xB00B
                             76 
                     0092    77 TOK_GOTO    .equ    0x92        ; F1xxH tokens that take line numbers
                     0094    78 TOK_GOSUB   .equ    0x94
                     00A7    79 TOK_RESTORE .equ    0xA7
                     00AB    80 TOK_REM     .equ    0xAB
                     00AE    81 TOK_THEN    .equ    0xAE
                             82 
                             83 ; ── Work variables: the string buffer (7B10H-7B5FH), free while RENUM
                             84 ;    runs; 16-bit values high byte first, like the ROM's ───────────────
                             85 
                     7B10    86 W           .equ    0x7B10
                     7B10    87 R_NEW       .equ    W+0         ; first new line number
                     7B12    88 R_OLD       .equ    W+2         ; first line to renumber (0: the first)
                     7B14    89 R_STEP      .equ    W+4         ; increment
                     7B16    90 R_OADR      .equ    W+6         ; address of line `old`
                     7B18    91 R_PREV      .equ    W+8         ; number of the line before it (0: none)
                     7B1A    92 R_VAL       .equ    W+10        ; running new number
                     7B1C    93 R_LINE      .equ    W+12        ; line being scanned
                     7B1E    94 R_PTR       .equ    W+14        ; start of the reference's digits
                     7B20    95 R_END       .equ    W+16        ; just past them
                     7B22    96 R_GROW      .equ    W+18        ; how much the program grows (signed)
                     7B24    97 R_T         .equ    W+20        ; scratch word
                     7B26    98 R_Y         .equ    W+22        ; the statement pointer to return with
                     7B28    99 R_PASS      .equ    W+24        ; 0 dry run, 1 fix
                     7B29   100 R_INR       .equ    W+25        ; NEWNUM: in the renumbered range
                     7B2A   101 R_OVF       .equ    W+26        ; reference too big to be a line number
                     7B2B   102 R_OLEN      .equ    W+27        ; digits in the reference now
                     7B2C   103 R_NLEN      .equ    W+28        ; digits it will have
                     7B2D   104 R_DLT       .equ    W+29        ; R_NLEN - R_OLEN
                     7B2E   105 R_DGT       .equ    W+30        ; TODEC: current digit
                     7B2F   106 R_LEAD      .equ    W+31        ; TODEC: a digit has been written
                     7B30   107 R_CNT       .equ    W+32        ; TODEC: powers left
                     7B31   108 R_DIGIT     .equ    W+33        ; parse: digit being added
                     7B32   109 R_DIG       .equ    W+34        ; the new digits (5)
                            110 
                            111             .area   CODE (ABS)
                            112 
                            113 ; ── The module header ─────────────────────────────────────────────────
                            114 
   FFFF8800                     115             .org    0x8800
   FFFF8800 55                  116             .db     0x55        ; sentinel: a keyword module lives here
                            117 
   FFFF880A                     118             .org    0x880A
   FFFF880A 9A                  119 INIT:       rtn                 ; nothing to set up at power-on
                            120 
   FFFF8820                     121             .org    0x8820      ; the index, A-Z
   FFFF8820 00 00 00 00 00 00   122             .dw     0, 0, 0, 0, 0, 0, 0, 0, 0       ; A-I
        00 00 00 00 00 00
        00 00 00 00 00 00
   FFFF8832 00 00 00 00 00 00   123             .dw     0, 0, 0, 0, 0, 0, 0, 0          ; J-Q
        00 00 00 00 00 00
        00 00 00 00
   FFFF8842r88r56               124             .dw     KW_RENUM+2                      ; R: the E of RENUM
   FFFF8844 00 00 00 00 00 00   125             .dw     0, 0, 0, 0, 0, 0, 0, 0          ; S-Z
        00 00 00 00 00 00
        00 00 00 00
                            126 
   FFFF8854                     127             .org    0x8854      ; the keyword table
   FFFF8854 C5                  128 KW_RENUM:   .db     0xC5        ; length 5 (high nibble: no keyword before)
   FFFF8855 52 45 4E 55 4D      129             .ascii  "RENUM"
   FFFF885A E1 80               130             .dw     0xE180      ; code: page 8800H (E1), PV low; a statement
   FFFF885Cr88r5F               131             .dw     RENUM_MODES ; address
   FFFF885E 90                  132             .db     0x90        ; end of table; for RENUM: last R keyword,
                            133                                 ; typed only (bits 6-5 = 00)
                            134 
                            135 ; ── RENUM ─────────────────────────────────────────────────────────────
                            136 
   FFFF885F 60                  137 RENUM_MODES: .db    0x60        ; allowed in RUN and PRO mode; RENUM follows
                            138 
                            139 ; Arguments: [new][,[old][,step]], each an expression. The values go on
                            140 ; the stack; the work variables are only safe once no expression is
                            141 ; being evaluated.
   FFFF8860 68 00               142 RENUM:      ldi     uh,0
   FFFF8862 6A 0A               143             ldi     ul,10
   FFFF8864 BEr89rAE            144             sjp     GETNUM      ; new
   FFFF8867 FD A8               145             psh     u
   FFFF8869 68 00               146             ldi     uh,0
   FFFF886B 6A 00               147             ldi     ul,0
   FFFF886D 15                  148             lda     (y)
   FFFF886E B7 2C               149             cpi     a,0x2C      ; ','
   FFFF8870 89 04               150             bzr     ARG_OLD
   FFFF8872 54                  151             inc     y
   FFFF8873 BEr89rAE            152             sjp     GETNUM      ; old
   FFFF8876 FD A8               153 ARG_OLD:    psh     u
   FFFF8878 68 00               154             ldi     uh,0
   FFFF887A 6A 0A               155             ldi     ul,10
   FFFF887C 15                  156             lda     (y)
   FFFF887D B7 2C               157             cpi     a,0x2C
   FFFF887F 89 04               158             bzr     ARG_STEP
   FFFF8881 54                  159             inc     y
   FFFF8882 BEr89rAE            160             sjp     GETNUM      ; step
   FFFF8885 FD A8               161 ARG_STEP:   psh     u
   FFFF8887 15                  162             lda     (y)
   FFFF8888 B7 0D               163             cpi     a,0x0D      ; nothing may follow
   FFFF888A 8B 01               164             bzs     ARG_DONE
   FFFF888C E4                  165             vej     0xE4        ; ERROR 1
   FFFF888D FD 2A               166 ARG_DONE:   pop     u
   FFFF888F A4                  167             lda     uh
   FFFF8890 AE 7B 14            168             sta     (R_STEP)
   FFFF8893 24                  169             lda     ul
   FFFF8894 AE 7B 15            170             sta     (R_STEP+1)
   FFFF8897 FD 2A               171             pop     u
   FFFF8899 A4                  172             lda     uh
   FFFF889A AE 7B 12            173             sta     (R_OLD)
   FFFF889D 24                  174             lda     ul
   FFFF889E AE 7B 13            175             sta     (R_OLD+1)
   FFFF88A1 FD 2A               176             pop     u
   FFFF88A3 A4                  177             lda     uh
   FFFF88A4 AE 7B 10            178             sta     (R_NEW)
   FFFF88A7 24                  179             lda     ul
   FFFF88A8 AE 7B 11            180             sta     (R_NEW+1)
   FFFF88AB 94                  181             lda     yh
   FFFF88AC AE 7B 26            182             sta     (R_Y)
   FFFF88AF 14                  183             lda     yl
   FFFF88B0 AE 7B 27            184             sta     (R_Y+1)
                            185 
                            186 ; new and step: 1..65279
   FFFF88B3 68 13               187             ldi     uh,19
   FFFF88B5 A5 7B 10            188             lda     (R_NEW)
   FFFF88B8 B7 FF               189             cpi     a,0xFF
   FFFF88BA 8B 2E               190             bzs     ERROR
   FFFF88BC AB 7B 11            191             ora     (R_NEW+1)
   FFFF88BF 8B 29               192             bzs     ERROR
   FFFF88C1 A5 7B 14            193             lda     (R_STEP)
   FFFF88C4 B7 FF               194             cpi     a,0xFF
   FFFF88C6 8B 22               195             bzs     ERROR
   FFFF88C8 AB 7B 15            196             ora     (R_STEP+1)
   FFFF88CB 8B 1D               197             bzs     ERROR
                            198 
                            199 ; One program only: after a MERGE, BASPRG_EDT_H points at the last one.
   FFFF88CD 68 01               200             ldi     uh,1
   FFFF88CF A5 78 69            201             lda     (BASPRG_EDT_H)
   FFFF88D2 A7 78 65            202             cpa     (BASPRG_ST_H)
   FFFF88D5 89 13               203             bzr     ERROR
   FFFF88D7 A5 78 6A            204             lda     (BASPRG_EDT_H+1)
   FFFF88DA A7 78 66            205             cpa     (BASPRG_ST_H+1)
   FFFF88DD 89 0B               206             bzr     ERROR
                            207 
                            208 ; An empty program: nothing to do.
   FFFF88DF BEr89rBE            209             sjp     PRGSTART
   FFFF88E2 05                  210             lda     (x)
   FFFF88E3 B7 FF               211             cpi     a,0xFF
   FFFF88E5 89 04               212             bzr     FINDOLD
   FFFF88E7 BAr89rA5            213             jmp     FINISH
                            214 
   FFFF88EA E0                  215 ERROR:      vej     0xE0        ; ERROR UH
                            216 
                            217 ; Find line `old` (R_OADR) and the number of the line before it (R_PREV).
   FFFF88EB B5 00               218 FINDOLD:    ldi     a,0
   FFFF88ED AE 7B 18            219             sta     (R_PREV)
   FFFF88F0 AE 7B 19            220             sta     (R_PREV+1)
   FFFF88F3 A5 7B 12            221             lda     (R_OLD)
   FFFF88F6 AB 7B 13            222             ora     (R_OLD+1)
   FFFF88F9 8B 25               223             bzs     FO_FOUND    ; old = 0: the first line
   FFFF88FB 05                  224 FO_LOOP:    lda     (x)
   FFFF88FC B7 FF               225             cpi     a,0xFF
   FFFF88FE 8B 1C               226             bzs     FO_MISS
   FFFF8900 A7 7B 12            227             cpa     (R_OLD)
   FFFF8903 89 08               228             bzr     FO_NEXT
   FFFF8905 44                  229             inc     x
   FFFF8906 05                  230             lda     (x)
   FFFF8907 46                  231             dec     x
   FFFF8908 A7 7B 13            232             cpa     (R_OLD+1)
   FFFF890B 8B 13               233             bzs     FO_FOUND
   FFFF890D 05                  234 FO_NEXT:    lda     (x)
   FFFF890E AE 7B 18            235             sta     (R_PREV)
   FFFF8911 44                  236             inc     x
   FFFF8912 05                  237             lda     (x)
   FFFF8913 AE 7B 19            238             sta     (R_PREV+1)
   FFFF8916 46                  239             dec     x
   FFFF8917 BEr89rC7            240             sjp     NEXTLINE
   FFFF891A 9E 21               241             bch     FO_LOOP
   FFFF891C 68 0B               242 FO_MISS:    ldi     uh,11
   FFFF891E 9E 36               243             bch     ERROR
   FFFF8920 84                  244 FO_FOUND:   lda     xh
   FFFF8921 AE 7B 16            245             sta     (R_OADR)
   FFFF8924 04                  246             lda     xl
   FFFF8925 AE 7B 17            247             sta     (R_OADR+1)
                            248 
                            249 ; The new numbers must stay above the line before `old` ...
   FFFF8928 68 13               250             ldi     uh,19
   FFFF892A FB                  251             sec
   FFFF892B A5 7B 19            252             lda     (R_PREV+1)
   FFFF892E A1 7B 11            253             sbc     (R_NEW+1)
   FFFF8931 A5 7B 18            254             lda     (R_PREV)
   FFFF8934 A1 7B 10            255             sbc     (R_NEW)
   FFFF8937 93 4F               256             bcs     ERROR       ; prev >= new
                            257 
                            258 ; ... and below 65280.
   FFFF8939 68 1E               259             ldi     uh,30
   FFFF893B BEr89rCD            260             sjp     STARTVAL
   FFFF893E BEr89rC7            261 CR_LOOP:    sjp     NEXTLINE
   FFFF8941 05                  262             lda     (x)
   FFFF8942 B7 FF               263             cpi     a,0xFF
   FFFF8944 8B 0E               264             bzs     CR_DONE
   FFFF8946 BEr89rE2            265             sjp     STEPVAL
   FFFF8949 93 61               266             bcs     ERROR       ; carry out of 16 bits
   FFFF894B A5 7B 1A            267             lda     (R_VAL)
   FFFF894E B7 FF               268             cpi     a,0xFF
   FFFF8950 9B 68               269             bzs     ERROR
   FFFF8952 9E 16               270             bch     CR_LOOP
   FFFF8954                     271 CR_DONE:
                            272 
                            273 ; Pass 1, dry run: check every reference, add up the growth.
   FFFF8954 B5 00               274 RENSCAN:    ldi     a,0
   FFFF8956 AE 7B 28            275             sta     (R_PASS)
   FFFF8959 AE 7B 22            276             sta     (R_GROW)
   FFFF895C AE 7B 23            277             sta     (R_GROW+1)
   FFFF895F BEr89rF6            278             sjp     SCANREFS
                            279 
                            280 ; Room for the growth? Like the ROM's own line insert (PRGLINE_TDI CF27):
                            281 ; the new end must stay below RAM_END_H.
   FFFF8962 A5 7B 22            282             lda     (R_GROW)
   FFFF8965 BF 80               283             bii     a,0x80
   FFFF8967 89 16               284             bzr     MEM_OK      ; the program shrinks
   FFFF8969 F9                  285             rec
   FFFF896A A5 78 68            286             lda     (BASPRG_END_H+1)
   FFFF896D A3 7B 23            287             adc     (R_GROW+1)
   FFFF8970 A5 78 67            288             lda     (BASPRG_END_H)
   FFFF8973 A3 7B 22            289             adc     (R_GROW)
   FFFF8976 68 0D               290             ldi     uh,13
   FFFF8978 93 90               291             bcs     ERROR
   FFFF897A A7 78 64            292             cpa     (RAM_END_H)
   FFFF897D 93 95               293             bcs     ERROR
   FFFF897F                     294 MEM_OK:
                            295 
                            296 ; Pass 2: rewrite the references.
   FFFF897F B5 01               297 RENFIX:     ldi     a,1
   FFFF8981 AE 7B 28            298             sta     (R_PASS)
   FFFF8984 BEr89rF6            299             sjp     SCANREFS
                            300 
                            301 ; The new line numbers, from line `old` on.
   FFFF8987 BEr89rCD            302 RENNUMBER:  sjp     STARTVAL
   FFFF898A 05                  303 RN_LOOP:    lda     (x)
   FFFF898B B7 FF               304             cpi     a,0xFF
   FFFF898D 8B 10               305             bzs     RN_DONE
   FFFF898F A5 7B 1A            306             lda     (R_VAL)
   FFFF8992 41                  307             sin     x
   FFFF8993 A5 7B 1B            308             lda     (R_VAL+1)
   FFFF8996 41                  309             sin     x
   FFFF8997 BEr89rC9            310             sjp     NEXTLEN
   FFFF899A BEr89rE2            311             sjp     STEPVAL
   FFFF899D 9E 15               312             bch     RN_LOOP
   FFFF899F                     313 RN_DONE:
   FFFF899F BE D0 9C            314             sjp     DEL_DIM_VAR_1   ; as after a line edit
   FFFF89A2 BE CF D0            315             sjp     INIT_SYS_ADDR_1 ; nothing may point into the old program
                            316 
   FFFF89A5 A5 7B 26            317 FINISH:     lda     (R_Y)
   FFFF89A8 18                  318             sta     yh
   FFFF89A9 A5 7B 27            319             lda     (R_Y+1)
   FFFF89AC 1A                  320             sta     yl
   FFFF89AD E2                  321             vej     0xE2        ; end of statement
                            322 
                            323 ; ── Argument parsing ──────────────────────────────────────────────────
                            324 
                            325 ; GETNUM: U = the number at Y, or U unchanged (the default) if the
                            326 ; argument is left out (Y at ',' or the end).
   FFFF89AE 15                  327 GETNUM:     lda     (y)
   FFFF89AF B7 2C               328             cpi     a,0x2C
   FFFF89B1 8B 09               329             bzs     GN_RET
   FFFF89B3 B7 0D               330             cpi     a,0x0D
   FFFF89B5 8B 05               331             bzs     GN_RET
   FFFF89B7 DE                  332             vej     0xDE        ; evaluate the expression at Y
   FFFF89B8 04                  333             .db     GN_ERR-.-1
   FFFF89B9 D0                  334             vej     0xD0        ; to a 16-bit integer in U
   FFFF89BA 00                  335             .db     0x00
   FFFF89BB 01                  336             .db     GN_ERR-.-1
   FFFF89BC 9A                  337 GN_RET:     rtn
   FFFF89BD E0                  338 GN_ERR:     vej     0xE0
                            339 
                            340 ; ── Walking the program ───────────────────────────────────────────────
                            341 
                            342 ; PRGSTART: X = the first line.
   FFFF89BE A5 78 65            343 PRGSTART:   lda     (BASPRG_ST_H)
   FFFF89C1 08                  344             sta     xh
   FFFF89C2 A5 78 66            345             lda     (BASPRG_ST_H+1)
   FFFF89C5 0A                  346             sta     xl
   FFFF89C6 9A                  347             rtn
                            348 
                            349 ; NEXTLINE: X from a line's start to the next line's.
   FFFF89C7 44                  350 NEXTLINE:   inc     x
   FFFF89C8 44                  351             inc     x
                            352 ; NEXTLEN: the same from the line's length byte.
   FFFF89C9 45                  353 NEXTLEN:    lin     x
   FFFF89CA FD CA               354             adr     x
   FFFF89CC 9A                  355             rtn
                            356 
                            357 ; STARTVAL: X = line `old`, R_VAL = new.
   FFFF89CD A5 7B 16            358 STARTVAL:   lda     (R_OADR)
   FFFF89D0 08                  359             sta     xh
   FFFF89D1 A5 7B 17            360             lda     (R_OADR+1)
   FFFF89D4 0A                  361             sta     xl
   FFFF89D5 A5 7B 10            362             lda     (R_NEW)
   FFFF89D8 AE 7B 1A            363             sta     (R_VAL)
   FFFF89DB A5 7B 11            364             lda     (R_NEW+1)
   FFFF89DE AE 7B 1B            365             sta     (R_VAL+1)
   FFFF89E1 9A                  366             rtn
                            367 
                            368 ; STEPVAL: R_VAL += step; C = carry out.
   FFFF89E2 F9                  369 STEPVAL:    rec
   FFFF89E3 A5 7B 1B            370             lda     (R_VAL+1)
   FFFF89E6 A3 7B 15            371             adc     (R_STEP+1)
   FFFF89E9 AE 7B 1B            372             sta     (R_VAL+1)
   FFFF89EC A5 7B 1A            373             lda     (R_VAL)
   FFFF89EF A3 7B 14            374             adc     (R_STEP)
   FFFF89F2 AE 7B 1A            375             sta     (R_VAL)
   FFFF89F5 9A                  376             rtn
                            377 
                            378 ; ── Every line reference in the program (RENSCAN, RENFIX) ─────────────
                            379 
   FFFF89F6 BEr89rBE            380 SCANREFS:   sjp     PRGSTART
   FFFF89F9 05                  381 SC_LINE:    lda     (x)
   FFFF89FA B7 FF               382             cpi     a,0xFF
   FFFF89FC 89 01               383             bzr     SC_BODY
   FFFF89FE 9A                  384             rtn
   FFFF89FF 84                  385 SC_BODY:    lda     xh
   FFFF8A00 AE 7B 1C            386             sta     (R_LINE)
   FFFF8A03 04                  387             lda     xl
   FFFF8A04 AE 7B 1D            388             sta     (R_LINE+1)
   FFFF8A07 44                  389             inc     x
   FFFF8A08 44                  390             inc     x
   FFFF8A09 44                  391             inc     x
   FFFF8A0A 05                  392 SC_ELEM:    lda     (x)
   FFFF8A0B B7 0D               393             cpi     a,0x0D
   FFFF8A0D 8B 40               394             bzs     SC_NEXT
   FFFF8A0F B7 22               395             cpi     a,0x22      ; '"': skip the string
   FFFF8A11 89 05               396             bzr     SC_NOSTR
   FFFF8A13 BEr8Ar52            397             sjp     SKIPSTR
   FFFF8A16 9E 0E               398             bch     SC_ELEM
   FFFF8A18 B7 E0               399 SC_NOSTR:   cpi     a,0xE0
   FFFF8A1A 83 03               400             bcs     SC_TOKEN
   FFFF8A1C 44                  401             inc     x           ; a character
   FFFF8A1D 9E 15               402             bch     SC_ELEM
   FFFF8A1F 44                  403 SC_TOKEN:   inc     x
   FFFF8A20 B7 F1               404             cpi     a,0xF1      ; BASIC's own statements are F1xxH
   FFFF8A22 8B 03               405             bzs     SC_F1
   FFFF8A24 44                  406             inc     x           ; another token: skip its low byte
   FFFF8A25 9E 1D               407             bch     SC_ELEM
   FFFF8A27 45                  408 SC_F1:      lin     x           ; A = the token's low byte
   FFFF8A28 B7 AB               409             cpi     a,TOK_REM   ; REM: the rest of the line is text
   FFFF8A2A 8B 1B               410             bzs     SC_REM
   FFFF8A2C B7 92               411             cpi     a,TOK_GOTO
   FFFF8A2E 8B 12               412             bzs     SC_REFS
   FFFF8A30 B7 94               413             cpi     a,TOK_GOSUB
   FFFF8A32 8B 0E               414             bzs     SC_REFS
   FFFF8A34 B7 A7               415             cpi     a,TOK_RESTORE
   FFFF8A36 8B 0A               416             bzs     SC_REFS
   FFFF8A38 B7 AE               417             cpi     a,TOK_THEN  ; THEN 100, but not THEN PRINT
   FFFF8A3A 99 32               418             bzr     SC_ELEM
   FFFF8A3C 05                  419             lda     (x)
   FFFF8A3D BEr8Ar5E            420             sjp     ISDIGIT
   FFFF8A40 91 38               421             bcr     SC_ELEM
   FFFF8A42 BEr8Ar67            422 SC_REFS:    sjp     REFLIST
   FFFF8A45 9E 3D               423             bch     SC_ELEM
   FFFF8A47 05                  424 SC_REM:     lda     (x)
   FFFF8A48 B7 0D               425             cpi     a,0x0D
   FFFF8A4A 8B 03               426             bzs     SC_NEXT
   FFFF8A4C 44                  427             inc     x
   FFFF8A4D 9E 08               428             bch     SC_REM
   FFFF8A4F 44                  429 SC_NEXT:    inc     x           ; past the 0DH: the next line
   FFFF8A50 9E 59               430             bch     SC_LINE
                            431 
                            432 ; SKIPSTR: X from a '"' to just past the closing one (or to the 0DH).
   FFFF8A52 44                  433 SKIPSTR:    inc     x
   FFFF8A53 05                  434 SS_LOOP:    lda     (x)
   FFFF8A54 B7 0D               435             cpi     a,0x0D
   FFFF8A56 8B 05               436             bzs     SS_RET
   FFFF8A58 44                  437             inc     x
   FFFF8A59 B7 22               438             cpi     a,0x22
   FFFF8A5B 99 0A               439             bzr     SS_LOOP
   FFFF8A5D 9A                  440 SS_RET:     rtn
                            441 
                            442 ; ISDIGIT: C = 1 if A is '0'-'9'. A is kept.
   FFFF8A5E B7 3A               443 ISDIGIT:    cpi     a,0x3A
   FFFF8A60 83 03               444             bcs     ISD_NO
   FFFF8A62 B7 30               445             cpi     a,0x30
   FFFF8A64 9A                  446             rtn
   FFFF8A65 F9                  447 ISD_NO:     rec
   FFFF8A66 9A                  448             rtn
                            449 
                            450 ; REFLIST: the references after GOTO/GOSUB/RESTORE/THEN: a number or a
                            451 ; label ("A"), several for ON ... GOTO, or none (RESTORE).
   FFFF8A67 05                  452 REFLIST:    lda     (x)
   FFFF8A68 B7 22               453             cpi     a,0x22
   FFFF8A6A 89 05               454             bzr     RL_NUM
   FFFF8A6C BEr8Ar52            455             sjp     SKIPSTR     ; a label: leave it
   FFFF8A6F 8E 08               456             bch     RL_SEP
   FFFF8A71 BEr8Ar5E            457 RL_NUM:     sjp     ISDIGIT
   FFFF8A74 81 0B               458             bcr     RL_END      ; no number here
   FFFF8A76 BEr8Ar8F            459             sjp     DOREF
   FFFF8A79 05                  460 RL_SEP:     lda     (x)
   FFFF8A7A B7 2C               461             cpi     a,0x2C
   FFFF8A7C 89 03               462             bzr     RL_END
   FFFF8A7E 44                  463             inc     x
   FFFF8A7F 9E 1A               464             bch     REFLIST
   FFFF8A81 B7 0D               465 RL_END:     cpi     a,0x0D      ; the statement must end here
   FFFF8A83 8B 09               466             bzs     RL_RET
   FFFF8A85 B7 3A               467             cpi     a,0x3A      ; ':'
   FFFF8A87 8B 05               468             bzs     RL_RET
   FFFF8A89 68 01               469             ldi     uh,1        ; anything else is a computed line
   FFFF8A8B BAr8Cr97            470             jmp     ERR_IN
   FFFF8A8E 9A                  471 RL_RET:     rtn
                            472 
                            473 ; DOREF: the reference at X. Dry run: look it up, add the growth.
                            474 ; Fix: rewrite it. Returns X past it.
   FFFF8A8F 84                  475 DOREF:      lda     xh
   FFFF8A90 AE 7B 1E            476             sta     (R_PTR)
   FFFF8A93 04                  477             lda     xl
   FFFF8A94 AE 7B 1F            478             sta     (R_PTR+1)
   FFFF8A97 B5 00               479             ldi     a,0
   FFFF8A99 AE 7B 2A            480             sta     (R_OVF)
   FFFF8A9C AE 7B 2B            481             sta     (R_OLEN)
   FFFF8A9F 68 00               482             ldi     uh,0
   FFFF8AA1 6A 00               483             ldi     ul,0
   FFFF8AA3 05                  484 DR_DIGIT:   lda     (x)
   FFFF8AA4 BEr8Ar5E            485             sjp     ISDIGIT
   FFFF8AA7 81 12               486             bcr     DR_GOT
   FFFF8AA9 B9 0F               487             ani     a,0x0F
   FFFF8AAB AE 7B 31            488             sta     (R_DIGIT)
   FFFF8AAE BEr8Br16            489             sjp     MUL10ADD
   FFFF8AB1 44                  490             inc     x
   FFFF8AB2 A5 7B 2B            491             lda     (R_OLEN)
   FFFF8AB5 DD                  492             inc     a
   FFFF8AB6 AE 7B 2B            493             sta     (R_OLEN)
   FFFF8AB9 9E 18               494             bch     DR_DIGIT
   FFFF8ABB 84                  495 DR_GOT:     lda     xh
   FFFF8ABC AE 7B 20            496             sta     (R_END)
   FFFF8ABF 04                  497             lda     xl
   FFFF8AC0 AE 7B 21            498             sta     (R_END+1)
   FFFF8AC3 A5 7B 2A            499             lda     (R_OVF)
   FFFF8AC6 89 2A               500             bzr     DR_UNDEF
   FFFF8AC8 BEr8Br4F            501             sjp     NEWNUM
   FFFF8ACB 81 25               502             bcr     DR_UNDEF
   FFFF8ACD BEr8BrA0            503             sjp     TODEC
   FFFF8AD0 FB                  504             sec
   FFFF8AD1 A5 7B 2C            505             lda     (R_NLEN)
   FFFF8AD4 A1 7B 2B            506             sbc     (R_OLEN)
   FFFF8AD7 AE 7B 2D            507             sta     (R_DLT)
   FFFF8ADA A5 7B 28            508             lda     (R_PASS)
   FFFF8ADD 89 18               509             bzr     DR_FIX
   FFFF8ADF 48 7B               510             ldi     xh,>R_GROW  ; dry run: R_GROW += delta
   FFFF8AE1 4A 22               511             ldi     xl,<R_GROW
   FFFF8AE3 A5 7B 2D            512             lda     (R_DLT)
   FFFF8AE6 BEr8Cr84            513             sjp     ADDS16
   FFFF8AE9 A5 7B 20            514             lda     (R_END)
   FFFF8AEC 08                  515             sta     xh
   FFFF8AED A5 7B 21            516             lda     (R_END+1)
   FFFF8AF0 0A                  517             sta     xl
   FFFF8AF1 9A                  518             rtn
   FFFF8AF2 68 0B               519 DR_UNDEF:   ldi     uh,11
   FFFF8AF4 BAr8Cr97            520             jmp     ERR_IN
   FFFF8AF7 A5 7B 2D            521 DR_FIX:     lda     (R_DLT)
   FFFF8AFA 8B 03               522             bzs     DR_WRITE
   FFFF8AFC BEr8Cr05            523             sjp     MOVE
   FFFF8AFF A5 7B 1E            524 DR_WRITE:   lda     (R_PTR)     ; the new digits over the old
   FFFF8B02 18                  525             sta     yh
   FFFF8B03 A5 7B 1F            526             lda     (R_PTR+1)
   FFFF8B06 1A                  527             sta     yl
   FFFF8B07 48 7B               528             ldi     xh,>R_DIG
   FFFF8B09 4A 32               529             ldi     xl,<R_DIG
   FFFF8B0B A5 7B 2C            530             lda     (R_NLEN)
   FFFF8B0E DF                  531             dec     a
   FFFF8B0F 2A                  532             sta     ul
   FFFF8B10 F5                  533 DR_COPY:    tin
   FFFF8B11 88 03               534             lop     ul,DR_COPY
   FFFF8B13 FD 18               535             ldx     y           ; X past them
   FFFF8B15 9A                  536             rtn
                            537 
                            538 ; MUL10ADD: U = U*10 + R_DIGIT; R_OVF = 1 past 16 bits.
   FFFF8B16 BEr8Br41            539 MUL10ADD:   sjp     SHLU        ; U*2
   FFFF8B19 A4                  540             lda     uh
   FFFF8B1A AE 7B 24            541             sta     (R_T)
   FFFF8B1D 24                  542             lda     ul
   FFFF8B1E AE 7B 25            543             sta     (R_T+1)
   FFFF8B21 BEr8Br41            544             sjp     SHLU
   FFFF8B24 BEr8Br41            545             sjp     SHLU        ; U*8
   FFFF8B27 F9                  546             rec
   FFFF8B28 24                  547             lda     ul
   FFFF8B29 A3 7B 25            548             adc     (R_T+1)
   FFFF8B2C 2A                  549             sta     ul
   FFFF8B2D A4                  550             lda     uh
   FFFF8B2E A3 7B 24            551             adc     (R_T)       ; U*10
   FFFF8B31 28                  552             sta     uh
   FFFF8B32 BEr8Br47            553             sjp     OVFC
   FFFF8B35 F9                  554             rec
   FFFF8B36 24                  555             lda     ul
   FFFF8B37 A3 7B 31            556             adc     (R_DIGIT)
   FFFF8B3A 2A                  557             sta     ul
   FFFF8B3B A4                  558             lda     uh
   FFFF8B3C B3 00               559             adi     a,0         ; + carry
   FFFF8B3E 28                  560             sta     uh
   FFFF8B3F 8E 06               561             bch     OVFC
   FFFF8B41 24                  562 SHLU:       lda     ul
   FFFF8B42 D9                  563             shl
   FFFF8B43 2A                  564             sta     ul
   FFFF8B44 A4                  565             lda     uh
   FFFF8B45 DB                  566             rol
   FFFF8B46 28                  567             sta     uh
   FFFF8B47 81 05               568 OVFC:       bcr     OV_RET
   FFFF8B49 B5 01               569             ldi     a,1
   FFFF8B4B AE 7B 2A            570             sta     (R_OVF)
   FFFF8B4E 9A                  571 OV_RET:     rtn
                            572 
                            573 ; NEWNUM: U = a line number. If that line exists: C = 1 and U = its new
                            574 ; number (unchanged before line `old`). Otherwise C = 0.
   FFFF8B4F BEr89rBE            575 NEWNUM:     sjp     PRGSTART
   FFFF8B52 B5 00               576             ldi     a,0
   FFFF8B54 AE 7B 29            577             sta     (R_INR)
   FFFF8B57 84                  578 NN_LINE:    lda     xh          ; at line `old`, the new numbers start
   FFFF8B58 A7 7B 16            579             cpa     (R_OADR)
   FFFF8B5B 89 17               580             bzr     NN_CHECK
   FFFF8B5D 04                  581             lda     xl
   FFFF8B5E A7 7B 17            582             cpa     (R_OADR+1)
   FFFF8B61 89 11               583             bzr     NN_CHECK
   FFFF8B63 A5 7B 10            584             lda     (R_NEW)
   FFFF8B66 AE 7B 1A            585             sta     (R_VAL)
   FFFF8B69 A5 7B 11            586             lda     (R_NEW+1)
   FFFF8B6C AE 7B 1B            587             sta     (R_VAL+1)
   FFFF8B6F B5 01               588             ldi     a,1
   FFFF8B71 AE 7B 29            589             sta     (R_INR)
   FFFF8B74 05                  590 NN_CHECK:   lda     (x)
   FFFF8B75 B7 FF               591             cpi     a,0xFF
   FFFF8B77 8B 25               592             bzs     NN_MISS
   FFFF8B79 A6                  593             cpa     uh
   FFFF8B7A 89 15               594             bzr     NN_NEXT
   FFFF8B7C 44                  595             inc     x
   FFFF8B7D 05                  596             lda     (x)
   FFFF8B7E 46                  597             dec     x
   FFFF8B7F 26                  598             cpa     ul
   FFFF8B80 89 0F               599             bzr     NN_NEXT
   FFFF8B82 A5 7B 29            600             lda     (R_INR)     ; found
   FFFF8B85 8B 08               601             bzs     NN_HIT
   FFFF8B87 A5 7B 1A            602             lda     (R_VAL)
   FFFF8B8A 28                  603             sta     uh
   FFFF8B8B A5 7B 1B            604             lda     (R_VAL+1)
   FFFF8B8E 2A                  605             sta     ul
   FFFF8B8F FB                  606 NN_HIT:     sec
   FFFF8B90 9A                  607             rtn
   FFFF8B91 A5 7B 29            608 NN_NEXT:    lda     (R_INR)
   FFFF8B94 8B 03               609             bzs     NN_ADV
   FFFF8B96 BEr89rE2            610             sjp     STEPVAL
   FFFF8B99 BEr89rC7            611 NN_ADV:     sjp     NEXTLINE
   FFFF8B9C 9E 47               612             bch     NN_LINE
   FFFF8B9E F9                  613 NN_MISS:    rec
   FFFF8B9F 9A                  614             rtn
                            615 
                            616 ; TODEC: U (1..65279) to decimal digits at R_DIG, R_NLEN of them.
   FFFF8BA0 58 7B               617 TODEC:      ldi     yh,>R_DIG
   FFFF8BA2 5A 32               618             ldi     yl,<R_DIG
   FFFF8BA4 48s8B               619             ldi     xh,>POWERS
   FFFF8BA6 4ArFD               620             ldi     xl,<POWERS
   FFFF8BA8 B5 00               621             ldi     a,0
   FFFF8BAA AE 7B 2F            622             sta     (R_LEAD)
   FFFF8BAD B5 04               623             ldi     a,4
   FFFF8BAF AE 7B 30            624             sta     (R_CNT)
   FFFF8BB2 B5 00               625 TD_POW:     ldi     a,0
   FFFF8BB4 AE 7B 2E            626             sta     (R_DGT)
   FFFF8BB7 FB                  627 TD_SUB:     sec                 ; U -= power while it fits
   FFFF8BB8 24                  628             lda     ul
   FFFF8BB9 01                  629             sbc     (x)
   FFFF8BBA AE 7B 24            630             sta     (R_T)
   FFFF8BBD 44                  631             inc     x
   FFFF8BBE A4                  632             lda     uh
   FFFF8BBF 01                  633             sbc     (x)
   FFFF8BC0 46                  634             dec     x
   FFFF8BC1 81 0E               635             bcr     TD_STOP
   FFFF8BC3 28                  636             sta     uh
   FFFF8BC4 A5 7B 24            637             lda     (R_T)
   FFFF8BC7 2A                  638             sta     ul
   FFFF8BC8 A5 7B 2E            639             lda     (R_DGT)
   FFFF8BCB DD                  640             inc     a
   FFFF8BCC AE 7B 2E            641             sta     (R_DGT)
   FFFF8BCF 9E 1A               642             bch     TD_SUB
   FFFF8BD1 A5 7B 2E            643 TD_STOP:    lda     (R_DGT)
   FFFF8BD4 89 08               644             bzr     TD_PUT
   FFFF8BD6 A5 7B 2F            645             lda     (R_LEAD)    ; no leading zeros
   FFFF8BD9 8B 0B               646             bzs     TD_NEXT
   FFFF8BDB A5 7B 2E            647             lda     (R_DGT)
   FFFF8BDE BB 30               648 TD_PUT:     ori     a,0x30
   FFFF8BE0 51                  649             sin     y
   FFFF8BE1 B5 01               650             ldi     a,1
   FFFF8BE3 AE 7B 2F            651             sta     (R_LEAD)
   FFFF8BE6 44                  652 TD_NEXT:    inc     x
   FFFF8BE7 44                  653             inc     x
   FFFF8BE8 A5 7B 30            654             lda     (R_CNT)
   FFFF8BEB DF                  655             dec     a
   FFFF8BEC AE 7B 30            656             sta     (R_CNT)
   FFFF8BEF 99 3F               657             bzr     TD_POW
   FFFF8BF1 24                  658             lda     ul          ; the units
   FFFF8BF2 BB 30               659             ori     a,0x30
   FFFF8BF4 51                  660             sin     y
   FFFF8BF5 14                  661             lda     yl
   FFFF8BF6 FB                  662             sec
   FFFF8BF7 B1 32               663             sbi     a,<R_DIG
   FFFF8BF9 AE 7B 2C            664             sta     (R_NLEN)
   FFFF8BFC 9A                  665             rtn
                            666 
   FFFF8BFD 10 27               667 POWERS:     .db     <10000, >10000
   FFFF8BFF E8 03               668             .db     <1000, >1000
   FFFF8C01 64 00               669             .db     <100, >100
   FFFF8C03 0A 00               670             .db     <10, >10
                            671 
                            672 ; MOVE: make room for (R_DLT > 0) or close the gap of (R_DLT < 0) the
                            673 ; new digits: everything from R_END to the program's end moves by R_DLT.
                            674 ; Then the line's length, BASPRG_END_H and R_OADR follow.
   FFFF8C05 FB                  675 MOVE:       sec                 ; U = END - R_END: bytes to move - 1
   FFFF8C06 A5 78 68            676             lda     (BASPRG_END_H+1)
   FFFF8C09 A1 7B 21            677             sbc     (R_END+1)
   FFFF8C0C 2A                  678             sta     ul
   FFFF8C0D A5 78 67            679             lda     (BASPRG_END_H)
   FFFF8C10 A1 7B 20            680             sbc     (R_END)
   FFFF8C13 28                  681             sta     uh
   FFFF8C14 A5 7B 2D            682             lda     (R_DLT)
   FFFF8C17 BF 80               683             bii     a,0x80
   FFFF8C19 89 19               684             bzr     MV_DOWN
   FFFF8C1B A5 78 67            685             lda     (BASPRG_END_H)  ; up: copy from the end down
   FFFF8C1E 08                  686             sta     xh
   FFFF8C1F A5 78 68            687             lda     (BASPRG_END_H+1)
   FFFF8C22 0A                  688             sta     xl
   FFFF8C23 FD 5A               689             stx     y
   FFFF8C25 A5 7B 2D            690             lda     (R_DLT)
   FFFF8C28 FD DA               691             adr     y
   FFFF8C2A 47                  692 MV_UP:      lde     x
   FFFF8C2B 53                  693             sde     y
   FFFF8C2C 88 04               694             lop     ul,MV_UP
   FFFF8C2E FD 62               695             dec     uh
   FFFF8C30 93 08               696             bcs     MV_UP
   FFFF8C32 8E 1C               697             bch     MV_FIX
   FFFF8C34 A5 7B 20            698 MV_DOWN:    lda     (R_END)     ; down: copy from the start up
   FFFF8C37 08                  699             sta     xh
   FFFF8C38 A5 7B 21            700             lda     (R_END+1)
   FFFF8C3B 0A                  701             sta     xl
   FFFF8C3C A5 7B 1E            702             lda     (R_PTR)
   FFFF8C3F 18                  703             sta     yh
   FFFF8C40 A5 7B 1F            704             lda     (R_PTR+1)
   FFFF8C43 1A                  705             sta     yl
   FFFF8C44 A5 7B 2C            706             lda     (R_NLEN)
   FFFF8C47 FD DA               707             adr     y
   FFFF8C49 F5                  708 MV_DN:      tin
   FFFF8C4A 88 03               709             lop     ul,MV_DN
   FFFF8C4C FD 62               710             dec     uh
   FFFF8C4E 93 07               711             bcs     MV_DN
   FFFF8C50 A5 7B 1C            712 MV_FIX:     lda     (R_LINE)    ; the line's length byte
   FFFF8C53 08                  713             sta     xh
   FFFF8C54 A5 7B 1D            714             lda     (R_LINE+1)
   FFFF8C57 0A                  715             sta     xl
   FFFF8C58 44                  716             inc     x
   FFFF8C59 44                  717             inc     x
   FFFF8C5A F9                  718             rec
   FFFF8C5B 05                  719             lda     (x)
   FFFF8C5C A3 7B 2D            720             adc     (R_DLT)
   FFFF8C5F 0E                  721             sta     (x)
   FFFF8C60 48 78               722             ldi     xh,>BASPRG_END_H
   FFFF8C62 4A 67               723             ldi     xl,<BASPRG_END_H
   FFFF8C64 A5 7B 2D            724             lda     (R_DLT)
   FFFF8C67 BEr8Cr84            725             sjp     ADDS16
   FFFF8C6A FB                  726             sec                 ; line `old` moves if it is further on
   FFFF8C6B A5 7B 1F            727             lda     (R_PTR+1)
   FFFF8C6E A1 7B 17            728             sbc     (R_OADR+1)
   FFFF8C71 A5 7B 1E            729             lda     (R_PTR)
   FFFF8C74 A1 7B 16            730             sbc     (R_OADR)
   FFFF8C77 83 0A               731             bcs     MV_RET
   FFFF8C79 48 7B               732             ldi     xh,>R_OADR
   FFFF8C7B 4A 16               733             ldi     xl,<R_OADR
   FFFF8C7D A5 7B 2D            734             lda     (R_DLT)
   FFFF8C80 BEr8Cr84            735             sjp     ADDS16
   FFFF8C83 9A                  736 MV_RET:     rtn
                            737 
                            738 ; ADDS16: the 16-bit value at X += A (signed).
   FFFF8C84 2A                  739 ADDS16:     sta     ul
   FFFF8C85 68 00               740             ldi     uh,0
   FFFF8C87 BF 80               741             bii     a,0x80
   FFFF8C89 8B 02               742             bzs     AS_POS
   FFFF8C8B 68 FF               743             ldi     uh,0xFF
   FFFF8C8D 44                  744 AS_POS:     inc     x
   FFFF8C8E F9                  745             rec
   FFFF8C8F 05                  746             lda     (x)
   FFFF8C90 22                  747             adc     ul
   FFFF8C91 0E                  748             sta     (x)
   FFFF8C92 46                  749             dec     x
   FFFF8C93 05                  750             lda     (x)
   FFFF8C94 A2                  751             adc     uh
   FFFF8C95 0E                  752             sta     (x)
   FFFF8C96 9A                  753             rtn
                            754 
                            755 ; ERR_IN: ERROR UH IN the line being scanned. The program is unchanged
                            756 ; (errors come from the dry run); the ROM shows the error as one in that
                            757 ; line, and the up arrow shows the line.
   FFFF8C97 FD A8               758 ERR_IN:     psh     u
   FFFF8C99 FD 88               759             psh     x
   FFFF8C9B BE CF D0            760             sjp     INIT_SYS_ADDR_1 ; ON ERROR GOTO must not catch it
   FFFF8C9E FD 0A               761             pop     x
   FFFF8CA0 FD 2A               762             pop     u
   FFFF8CA2 FD 5A               763             stx     y           ; where in the line
   FFFF8CA4 A5 7B 1C            764             lda     (R_LINE)
   FFFF8CA7 08                  765             sta     xh
   FFFF8CA8 A5 7B 1D            766             lda     (R_LINE+1)
   FFFF8CAB 0A                  767             sta     xl
   FFFF8CAC 05                  768             lda     (x)
   FFFF8CAD AE 78 9C            769             sta     (CURR_LINE_H)
   FFFF8CB0 44                  770             inc     x
   FFFF8CB1 05                  771             lda     (x)
   FFFF8CB2 AE 78 9D            772             sta     (CURR_LINE_H+1)
   FFFF8CB5 A5 78 65            773             lda     (BASPRG_ST_H)
   FFFF8CB8 AE 78 9E            774             sta     (CURR_TOP_H)
   FFFF8CBB A5 78 66            775             lda     (BASPRG_ST_H+1)
   FFFF8CBE AE 78 9F            776             sta     (CURR_TOP_H+1)
   FFFF8CC1 E0                  777             vej     0xE0
