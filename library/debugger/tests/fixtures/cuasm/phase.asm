; cuasm's debug info with a phase: a phased line's bytes are at its load
; address, its address is the run address. BIG is no 16-bit value.
        .cpu    none
        .org    0x8000
START:  .db     1, 2
        .phase  0x7000
RUN:    .db     3
        .db     4, 5
        .dephase
END:    .db     6
BIG     = 0x12345
SMALL   = 0x40
