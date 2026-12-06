; Every SC61860 opcode the SC61 cross assembler (Rev 0.04) takes, with its operands,
; spelt as the debug target's decoder writes it; the opcodes it has no mnemonic for
; as DB with the decoder's comment. Assembled with: sc61 opcodes.asm /b
; (writes opcodes.lst and opcodes.bin; the tests read both).

FARCALL_0A:     EQU $1D6E

        ORG $E030
START:  NOPW
        LII $49
        LIJ $80
        LIA $B7
        LIB $EE
        IX
        DX
        IY
        DY
        MVW
        EXW
        MVB
        EXB
        ADN
        SBN
        ADW
        SBW
        LIDP $3C00
        LIDP $FF72
        LIDL $25
        LIP $5C
        LIQ $93
        ADB
        SBB
        DB $16 ; 
        DB $17 ; 
        MVWD
        EXWD
        MVBD
        EXBD
        SRW
        SLW
        FILM
        FILD
        LDP
        LDQ
        LDR
        CLRA
        IXL
        DXL
        IYS
        DYS
        JRNZP AHEAD
        JRNZM START
        JRNCP AHEAD
        JRNCM START
        JRP AHEAD
        JRM START
AHEAD:  NOPT
        DB $2E ; 
        LOOP START
        STP
        STQ
        STR
        DB $33 ; STH
        PUSH
        MVWP
        DB $36 ; 
        RTN
BACK:   NOPW
        JRZP AHEAD2
        JRZM BACK
        JRCP AHEAD2
        JRCM BACK
AHEAD2: NOPW
        DB $3C ; 
        DB $3D ; 
        DB $3E ; 
        DB $3F ; 
        INCI
        DECI
        INCA
        DECA
        ADM
        SBM
        ANMA
        ORMA
        INCK
        DECK
        INCM
        DECM
        INA
        NOPW
        WAIT $CA
        CUP
        INCP
        DECP
        STD
        MVDM
        MVMP
        MVMD
        LDPC
        LDD
        SWP
        LDM
        SL
        POP
        DB $5C ; 
        OUTA
        DB $5E ; 
        OUTF
        ANIM $01
        ORIM $38
        TSIM $6F
        CPIM $A6
        ANIA $DD
        ORIA $14
        TSIA $4B
        CPIA $82
        DB $68 ; NOPT
        DB $6A ; NOPT
        TEST $B9
        DB $6C ; 
        DB $6D ; 
        DB $6E ; 
        CDN
        ADIM $F0
        SBIM $27
        LIIH $5E
        DB $73,$5A ; LIIH $5A
        ADIA $95
        SBIA $CC
        DB $76,$5A ; LIIH $5A
        DB $77,$5A ; LIIH $5A
        CALL FARCALL_0A
        CALL START
        CALL $1234
        JP START
        JP $E100
        CASE1 $02,AFTER
        CASE2
        DL $41,START
        DL $42,AHEAD
        DW AFTER
AFTER:  RTN
        HALT
        JPNZ START
        JPNZ $E100
        JPNC START
        JPNC $E100
        JPZ START
        JPZ $E100
        JPC START
        JPC $E100
        LP $00
        LP $15
        LP $3F
        INCJ
        DECJ
        INCB
        DECB
        ADCM
        SBCM
        TSMA
        CPMA
        INCL
        DECL
        INCN
        DECN
        INB
        DB $CD ; NOPW
        NOPT
        DB $CF ; 
        SC
        RC
        SR
        DB $D3 ; NOPW
        ANID $03
        ORID $3A
        TSID $71
        DB $D7,$5A ; CPID $5A
        LEAVE
        DB $D9 ; NOPW
        EXAB
        EXAM
        DB $DC ; 
        OUTB
        DB $DE ; 
        OUTC
        CAL $0000
        CAL FARCALL_0A
        CAL $1FFF
        CAL $0A5B
        JRP $E140
        JRM $E100
