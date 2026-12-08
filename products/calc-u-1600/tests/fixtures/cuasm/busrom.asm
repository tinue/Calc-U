; BUSROM.ASM -- a tiny ROM for the debugger's bus-ROM tests
; (tests/dap/dap_tests.cpp, tools/dap_scenarios.py): plugged in at &8000
; by a preset's `bus-rom:`, entered with CALL &8000, stops at BUSHIT when a
; breakpoint is set there.
;
; Assembly command:
;   cuasm --raw --debug busrom.asm   (writes busrom.bin and busrom.dbg.json)

SCRATCH     =       0x9000

            .cpu    lh5801
            .org    0x8000

BUSROM:     nop
            nop
BUSHIT:     lda     (SCRATCH)
            rtn
TABLE:      .db     1,2,3,4,5,6,7,8
