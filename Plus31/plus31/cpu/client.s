; SPDX-License-Identifier: GPL-3.0-or-later
; Offline normal-core practice only. Wait for an idle marker and neutral
; in the firmware's own input history before a SINGLE fixed sample.
; v0.5.0 (2026-12-28). Builds six fixed operations per input source.
; Neither operation nor source is chosen by reading a host command from RAM.
; The 1P build checks that HX_PAD_SRC is zero and leaves that field untouched.
; The real 1P hardware sample can supersede NMI_PAD in the firmware.
; Do not retry the gesture or alter the hardware sampling controls.
; The 2P save build matches the 320 tested bytes from v7.1, including padding.
; Slots follow snes/savestate.a65: Up=1, Right=2, Down=3, Left=4.
; P, full A and stack restored. X,Y,DBR,DP untouched. No polling loops.
.setcpu "65816"
.ifndef PORT
    PORT = 2
.endif
.assert (PORT = 1) .or (PORT = 2), error, "invalid port"
.if ACTION = 0
    pulse = $1010             ; Start+R
.elseif ACTION = 1
    pulse = $1020             ; Start+L
.elseif ACTION = 2
    pulse = $2800             ; Select+Up
.elseif ACTION = 3
    pulse = $2100             ; Select+Right
.elseif ACTION = 4
    pulse = $2400             ; Select+Down
.elseif ACTION = 5
    pulse = $2200             ; Select+Left
.else
    .error "invalid action"
.endif
.segment "CODE"
.a8
count       = $df0240
result      = $df0242
warm        = $df0244
tick0       = $df0246
phase       = $df0248
; Host snapshot of the authorized pre-operation state. Mask/resident zero extended.
oldmask     = $df024a
oldresident = $df024c
oldctrl     = $df024e   ; PC snapshots control 1 (or 3 for 1P), load byte 0/1/$55
oldslot     = $df0250   ; PC authorizes only 1..4, exactly 4 for save/load
selector    = $df0040
pad         = $002bf0
padsrc      = $ff07e2
pad2        = $ff07e4
nmi         = $f90440
state       = $fe100c
requests    = $fe1000
slot        = $fe100f
cur         = $fe1008
resident    = $ff071b
filemask    = $ff0716
entry:
    php
    rep #$20
    .a16
    pha
    cld
    lda f:result
    bne release
    lda f:count
    bne repeated
    lda f:nmi
    sec
    sbc f:tick0
    cmp #30
    bcs expired
    lda f:slot       ; includes low byte of standard CS_SLOT_INPUT (00)
    .if ACTION >= 2
        cmp f:oldslot
        bne wrongslot
        cmp #(ACTION-1)    ; refuse to reselect the same slot
        beq wrongslot
    .else
        cmp #4
        bne wrongslot
    .endif
    lda f:resident
    and #$00ff
    cmp f:oldresident
    bne wrongslot
    .if ACTION = 1
        cmp #4            ; never load a stale buffer from a different slot
        bne wrongslot
    .endif
    lda f:filemask
    and #$00ff
    cmp f:oldmask
    bne wrongslot
    .if ACTION = 1
        bit #8            ; require the file as well as the resident buffer
        beq wrongslot
    .endif
    lda f:cur
    and #pulse
    cmp #pulse
    beq occupied
    lda f:requests
    .if (ACTION = 0) .and (PORT = 2)
        bne unsafe
        lda f:state
    .else
        ora f:state        ; both words must be zero
    .endif
    bne unsafe
    lda f:$fe1012
    cmp f:oldctrl    ; recheck both control bytes on every callback
    bne unsafe
    bra checks
wrongslot:
    lda #2
    bra finish
repeated:
    lda #3
    bra finish
unsafe:
    lda #5
    bra finish
expired:
    lda #6
    bra finish
occupied:
    lda #4
finish:
    sta f:result
release:
    sep #$20
    .a8
    lda #0
    sta f:selector
    rep #$20
    .a16
ret:
    pla
    plp
    rtl
neutral:
    cmp #1
    bne unseen
    lda f:cur
    bne unseen
    lda #2
    sta f:phase
    .if (ACTION = 1) .or (PORT = 1)
        lsr a             ; 2 -> 1
    .else
        lda #1
    .endif
    sta f:count
    .if PORT = 2
        sta f:padsrc
    .endif
    lda #pulse
    sta f:pad
    lda #1
    bra finish
unseen:
    lda #7
    bra finish
checks:
    .if PORT = 1
        and #$00fd  ; Low control byte may be 1 (stock) or 3 (PadSelect 1P).
        cmp #1
        bne unsafe
    .endif
    lda f:$fe1002
    cmp #$1010
    bne unsafe
    lda f:$fe1004
    cmp #$1020
    bne unsafe
    lda f:$fe1010
    cmp #$2000
    bne unsafe
    lda f:padsrc
    .if (ACTION = 0) .and (PORT = 2)
        bne occupied
        lda f:pad2
    .else
        ora f:pad2        ; both words must be zero
    .endif
    bne occupied
    lda f:pad
    beq prepare
    cmp #$0001
    beq prepare
    cmp #$0011
    beq prepare
    cmp #$0021
    bne occupied
prepare:
    lda f:phase
    bne neutral
    lda f:warm
    cmp #2
    bcc mark
    lda f:cur
    cmp #1
    beq clear
    lda f:warm
    cmp #8
    bcs unseen
mark:
    inc a
    sta f:warm
    lda #1
    .if PORT = 2
        sta f:padsrc
    .endif
    sta f:pad
    bra last
clear:
    sta f:phase
    .if PORT = 2
        sta f:padsrc
    .endif
    .if (ACTION = 1) .or (PORT = 1)
        dec a             ; 1 -> 0
    .else
        lda #0
    .endif
    sta f:pad
last:
    pla
    plp
    rtl
.assert *-entry <= 320, error, "client too large"
