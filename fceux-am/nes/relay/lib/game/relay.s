; Neon Relay: staging, game states and objects. Positions are in NES pixels.
.SEGMENT "ZEROPAGE"
GemX: .res 3
GemY: .res 3
.SEGMENT "CODE"
BitMask: .byte 1, 2, 4
SocketX: .byte 204, 218, 232

.proc Times32
    asl
    asl
    asl
    asl
    asl
    rts
.endproc

; Only touch the nametable during vertical blank, and restore the scroll latch.
.proc DrawMessage
    bit _PPUSTATUS
    lda #$23
    sta _PPUADDR
    lda #$60                 ; $2000 + 27 * 32
    sta _PPUADDR
    lda Mode
    jsr Times32
    tax
    ldy #32
loop:
    lda Messages,x
    sta _PPUDATA
    inx
    dey
    bne loop
    lda #0
    sta _PPUSCROLL
    sta _PPUSCROLL
    rts
.endproc

.proc Respawn
    jsr InitializeHeroState
    jsr InitializeHeroPhysics
    jmp InitializeHeroJumpAssist
.endproc

.proc LoadRoom
    jsr DisableVideoOutput
    lda Room
    asl
    asl
    tax
    ldy #0
surfaces:
    lda RoomLeft,x
    sta PlatformXMin,y
    lda RoomRight,x
    sta PlatformXMax,y
    lda RoomTop,x
    sta PlatformY,y
    inx
    iny
    cpy #4
    bne surfaces
    lda Room
    asl
    clc
    adc Room
    tax
    ldy #0
gems:
    lda GemsX,x
    sta GemX,y
    lda GemsY,x
    sta GemY,y
    inx
    iny
    cpy #3
    bne gems
    lda #0
    sta Mode
    sta Collected
    jsr LoadPaletteData
    jsr LoadDemoBackground
    jsr LoadSpriteData
    jsr Respawn
    jsr DrawGems
    jsr UpdateHeroAnimation
    jsr RenderHeroToOAM
    jsr WaitForVBlank
    jsr DrawMessage
    lda #0
    sta _OAMADDR
    lda #2
    sta _OAMDMA
    jmp EnableVideoOutput
.endproc

; Carry set means the caller should skip physics on this frame.
.proc HandleMenu
    lda Controller1Pressed
    and #BUTTON_B
    bne reload
    lda Mode
    cmp #2
    bcc playing
    lda Controller1Pressed
    and #BUTTON_START
    beq skip
    inc Room
    lda Room
    cmp #3
    bcc reload
    lda #0
    sta Room
reload:
    jsr LoadRoom
    jmp skip
playing:
    lda Controller1Pressed
    and #(BUTTON_SELECT | BUTTON_START)
    beq unchanged
    lda Mode
    eor #1
    sta Mode
skip:
    sec
    rts
unchanged:
    lda Mode
    cmp #1
    rts
.endproc

.proc CheckObjects
    ldx Room
    lda SpikeX,x
    beq collect
    lda HeroY
    cmp #169                  ; feet overlap the 8px spike strip
    bcc collect
    lda HeroX
    clc
    adc #15
    sec
    sbc SpikeX,x
    cmp #47                   ; [spike - 15, spike + 32)
    bcs collect
    jmp Respawn               ; retain the gems already collected
collect:
    ldx #2
loop:
    lda HeroX
    clc
    adc #15
    sec
    sbc GemX,x
    cmp #23                   ; 16x16 hero overlaps 8x8 gem
    bcs next
    lda HeroY
    clc
    adc #15
    sec
    sbc GemY,x
    cmp #23
    bcs next
    lda Collected
    ora BitMask,x
    sta Collected
next:
    dex
    bpl loop
    lda Collected
    cmp #7
    bne done
    lda Room
    cmp #2
    lda #2
    adc #0                    ; carry selects the replay prompt in room 3
    sta Mode
done:
    rts
.endproc

; OAM entries 0..3 hold the player. Move each gem into its socket when taken.
.proc DrawGems
    ldx #0
    ldy #16
loop:
    lda #$4e
    sta $0201,y
    lda #0
    sta $0202,y
    lda Collected
    and BitMask,x
    beq field
    lda SocketX,x
    sta $0203,y
    lda #13
    bne store
field:
    lda GemX,x
    sta $0203,y
    lda GemY,x
    sec
    sbc #1
store:
    sta $0200,y
    iny
    iny
    iny
    iny
    inx
    cpx #3
    bne loop
    rts
.endproc
