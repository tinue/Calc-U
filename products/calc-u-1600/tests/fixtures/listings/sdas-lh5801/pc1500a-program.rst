                              1 ; pc1500a-program.asm -- a PC-1500A machine-code program (LH5801, sdaslh5801).
                              2 ;
                              3 ; F5 assembles it, sets up a PC-1500A (debug.pc1500a), loads it at &7C01
                              4 ; (the machine-language area every PC-1500A has) and stops at ENTRY.
                              5 ; After an edit, Build & Load (Cmd+Alt+L / Ctrl+Alt+L) does it again
                              6 ; without leaving the session. Each CALL &7C01 counts COUNT up by one.
                              7 
                              8             .area   CODE (ABS)
   7C01                       9             .org    0x7C01
                             10 
   7C01 A5 7C 09             11 ENTRY:      lda     (COUNT)
   7C04 DD                   12             inc     a
   7C05 AE 7C 09             13             sta     (COUNT)
   7C08 9A                   14             rtn
                             15 
   7C09 00                   16 COUNT:      .db     0x00
