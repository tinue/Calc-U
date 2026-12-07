; Every SC61860 opcode the SC61 cross assembler (Rev 0.04) takes, with its operands,
; spelt as the debug target's decoder writes it; the opcodes it has no mnemonic for
; as DB with the decoder's comment. Assembled with: sc61 opcodes.asm /b
; (writes opcodes.lst and opcodes.bin; the tests read both).
        .cpu     sc61860
FARCALL_0A     = 0x1D6E

        .org 0xE030
START:  nopw
        lii 0x49
        lij 0x80
        lia 0xB7
        lib 0xEE
        ix
        dx
        iy
        dy
        mvw
        exw
        mvb
        exb
        adn
        sbn
        adw
        sbw
        lidp 0x3C00
        lidp 0xFF72
        lidl 0x25
        lip 0x5C
        liq 0x93
        adb
        sbb
        .db 0x16 ; 
        .db 0x17 ; 
        mvwd
        exwd
        mvbd
        exbd
        srw
        slw
        film
        fild
        ldp
        ldq
        ldr
        clra
        ixl
        dxl
        iys
        dys
        jrnzp AHEAD
        jrnzm START
        jrncp AHEAD
        jrncm START
        jrp AHEAD
        jrm START
AHEAD:  nopt
        .db 0x2E ; 
        loop START
        stp
        stq
        str
        .db 0x33 ; STH
        push
        data
        .db 0x36 ; 
        rtn
BACK:   nopw
        jrzp AHEAD2
        jrzm BACK
        jrcp AHEAD2
        jrcm BACK
AHEAD2: nopw
        .db 0x3C ; 
        .db 0x3D ; 
        .db 0x3E ; 
        .db 0x3F ; 
        inci
        deci
        inca
        deca
        adm
        sbm
        anma
        orma
        inck
        deck
        incm
        decm
        ina
        nopw
        wait 0xCA
        cup
        incp
        decp
        std
        mvdm
        mvmp
        mvmd
        ldpc
        ldd
        swp
        ldm
        sl
        pop
        .db 0x5C ; 
        outa
        .db 0x5E ; 
        outf
        anim 0x01
        orim 0x38
        tsim 0x6F
        cpim 0xA6
        ania 0xDD
        oria 0x14
        tsia 0x4B
        cpia 0x82
        .db 0x68 ; NOPT
        .db 0x6A ; NOPT
        test 0xB9
        .db 0x6C ; 
        .db 0x6D ; 
        .db 0x6E ; 
        cdn
        adim 0xF0
        sbim 0x27
        liih 0x5E
        .db 0x73,0x5A ; LIIH $5A
        adia 0x95
        sbia 0xCC
        .db 0x76,0x5A ; LIIH $5A
        .db 0x77,0x5A ; LIIH $5A
        call FARCALL_0A
        call START
        call 0x1234
        jp START
        jp 0xE100
        ptc   0x02,AFTER
        dtc
        .case 0x41,START
        .case 0x42,AHEAD
        .dw AFTER
AFTER:  rtn
        halt
        jpnz START
        jpnz 0xE100
        jpnc START
        jpnc 0xE100
        jpz START
        jpz 0xE100
        jpc START
        jpc 0xE100
        lp 0x00
        lp 0x15
        lp 0x3F
        incj
        decj
        incb
        decb
        adcm
        sbcm
        tsma
        cpma
        incl
        decl
        incn
        decn
        inb
        .db 0xCD ; NOPW
        nopt
        .db 0xCF ; 
        sc
        rc
        sr
        .db 0xD3 ; NOPW
        anid 0x03
        orid 0x3A
        tsid 0x71
        .db 0xD7,0x5A ; CPID $5A
        leave
        .db 0xD9 ; NOPW
        exab
        exam
        .db 0xDC ; 
        outb
        .db 0xDE ; 
        outc
        cal 0x0000
        cal FARCALL_0A
        cal 0x1FFF
        cal 0x0A5B
        jrp 0xE140
        jrm 0xE100
