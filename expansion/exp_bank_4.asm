.base $8000

.enum $00
    PPU_POSITION   .dsb 2
    STATS_ADDR     .dsb 2
    TMP_ADDR       .dsb 2
    BCD_RESULT     .dsb 5
    BCD_INPUT      .dsb 2
    NEXT_TILE      .dsb 1
    FRAMECOUNT     .dsb 1
    VBLANK         .dsb 1
    NMI_FLAGS      .dsb 1
    RAW_CHAR_FLAG  .dsb 1
    PPUATTR_LEN    .dsb 1
    LAST_NOTE      .dsb 2  ; pulse 1 and 2 notes seen by the last nmi
.ende
.enum $40
    PRODUCT
    REMAINDER      .dsb 3
    MULTIPLIER
    DIVISOR        .dsb 3
    MULTIPLICAND
    DIVIDEND       .dsb 3
    PZTEMP         .dsb 1
    FRAMES         .dsb 1
    SECONDS        .dsb 1
    MINUTES        .dsb 1
    HOURS          .dsb 1
.ende
.enum $60
    SORT_LIST      .dsb 11 ; item discovery timestamps: sorted slot indices
                           ; (11: all items + the Magic Key, before the
                           ; Fighter's Ring is dropped to fit 10 rows)
    SORT_COUNT     .dsb 1
    SORT_ROW       .dsb 1
    NAME_PTR       .dsb 2
    CUR_SLOT       .dsb 1
    CMP_SLOT_A     .dsb 1
    CMP_SLOT_B     .dsb 1
    OFF_A          .dsb 1
    OFF_B          .dsb 1
    I_IDX          .dsb 1
    J_IDX          .dsb 1
    ROW_START      .dsb 2
    PREV_LEVEL     .dsb 1  ; spell page: level of the row drawn last
.ende

NMI_INIT_PPU       EQU %00010000
NMI_SKIP_TILE      EQU #$f7

INSTR_SPELL_TIMES  EQU $f2
INSTR_SHOW_NUM5    EQU $f3
INSTR_AUTOSAVE_ROW EQU $f4
INSTR_ITEM_TIMES   EQU $f5
INSTR_PLAY_TIME    EQU $f6
INSTR_MON_STAT     EQU $f7
INSTR_LOAD_CHR     EQU $f8
INSTR_WRITE_ZP     EQU $f9
INSTR_SET_PPUATTR  EQU $fa
INSTR_REPEAT_CHAR  EQU $fb
INSTR_SHOW_NUMBER  EQU $fc
INSTR_SET_PPU      EQU $fd
INSTR_WAIT         EQU $fe
INSTR_FINISH       EQU $ff

music_data:
; .include music.asm
IFNDEF DWR_BUILD
    .db 0 ; so famistudio won't choke if there's no music
ENDIF


.org $a000


; game_start:
credit_start:

    ; clear Zero page and RAM famistudio uses
    lda #0
    ldx #$f
-   sta FAMISTUDIO_ASM6_ZP_ENUM,x
    dex
    bpl -
    tax
-   sta FAMISTUDIO_ASM6_BSS_ENUM,x
    sta $00,x
    dex
    bne -

    ; set up the reset subroutine
    lda #%00011110
    sta $201
    lda #0
    sta $216
    lda #$df
    sta $218
    sta $21c
    sta $220
    sta $224
    sta $228
    lda #$4c
    sta $22c
    lda #$d8
    sta $22d
    lda #$ff
    sta $22e

    lda #0
    sta FRAMECOUNT
    ; wait for 240 frames
    ldx #30
-   jsr exp_wait_for_nmi
    dex
    bne -
    
IFDEF test_frames
    ldx #2
    lda test_frames,x
    sta $6f00,x
ENDIF

    lda #<$6f00
    sta TMP_ADDR
    lda #>$6f00
    sta TMP_ADDR+1
    jsr calculate_play_time
;     lda #1
;     ldx #<sounds
;     ldy #>sounds
;     jsr famistudio_sfx_init
start_music:
    lda #1
    ldx #<music_data
    ldy #>music_data
    jsr famistudio_init
    lda #0
    jsr famistudio_music_play

;     ; set up the PPU attributes
;     lda #NMI_INIT_PPU
;     sta NMI_FLAGS
;     jsr exp_wait_for_nmi

    lda #<credits_data
    sta STATS_ADDR
    lda #>credits_data
    sta STATS_ADDR+1

-   ldx #0
    lda (STATS_ADDR,x)
    pha
    jsr inc_stats_addr
    pla
    cmp #$f0
    bcc + 
    jsr handle_instruction
    jmp -
+   jsr convert_character
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position
    jmp - 

convert_character:
    pha
    lda RAW_CHAR_FLAG
    beq +
    pla
    rts
+   pla
    cmp #32
    bne +
    lda #$5f
    rts
+   cmp #39         ; apostrophe
    bne +
    lda #$40
    rts
+   cmp #97
    bcc +
    sec
    sbc #87
    rts
+   cmp #65
    bcc +
    sec
    sbc #29
    rts
+   sec
    sbc #48
    rts

handle_instruction:
    cmp #INSTR_REPEAT_CHAR
    bne +next_instr
    ldy #0
    lda (STATS_ADDR),y
    tax
    iny
-   lda (STATS_ADDR),y
    jsr convert_character
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position
    dex
    bpl -
    iny
    tya
    jsr add_stats_addr
    rts

+next_instr:
    cmp #INSTR_LOAD_CHR
    bne +next_instr
    ldy #0
    lda (STATS_ADDR),y
    jsr load_chr_bank_0
    jsr inc_stats_addr
    rts

+next_instr:
    cmp #INSTR_WRITE_ZP
    bne +next_instr
    ldy #0
    lda (STATS_ADDR),y
    tax
    iny
    lda (STATS_ADDR),y
    sta $00,x
    iny
    tya
    jsr add_stats_addr
    rts

+next_instr:
    cmp #INSTR_SET_PPUATTR
    bne +next_instr
    ldy #0
    lda (STATS_ADDR),y
    sta PPUATTR_LEN
    pha
    iny
    lda (STATS_ADDR),y
    sta NEXT_TILE
    iny
    tya
    jsr add_stats_addr
    jsr exp_wait_for_nmi
    pla
    jsr add_ppu_position
    rts

+next_instr:
    cmp #INSTR_WAIT
    bne +next_instr
    ldx #0
    lda (STATS_ADDR,x)      ; load the number of frames to wait into X
    tax
    jsr inc_stats_addr      ; increment the stats script pointer
-   jsr exp_wait_for_nmi    ; wait one frame
    dex                     ; decrement X
    bne -                   ; If X is not zero, wait longer
    rts

+next_instr:
    cmp #INSTR_MON_STAT
    bne +next_instr
    ldx #0
    lda (STATS_ADDR,x)      ; load the monster index
    asl                     ; double it (2 bytes per monster)
    clc
    adc #$70                ; Add @$6670 to this number and store in the
    sta TMP_ADDR            ; temporary address variable
    lda #$66
    adc #00
    sta TMP_ADDR+1
    jsr inc_stats_addr      ; increment the stats script pointer

    jsr addr_to_bcd         ; convert the value at TMP_ADDR to a BCD
    jsr print_bcd           ; print the result to the screen
    lda #$5f                ; queue up a blank space
    sta NEXT_TILE           ; print the blank space
    jsr exp_wait_for_nmi
    jsr inc_ppu_position    ; move the cursor
    lda TMP_ADDR
    clc
    adc #80                 ; add 80 to the temporary address
    sta TMP_ADDR
    bcc +
    inc TMP_ADDR+1
+
    jsr addr_to_bcd         ; convert the value at TMP_ADDR to a BCD
    jsr print_bcd           ; print the result to the screen
    lda #$5f                ; queue up a blank space
    sta NEXT_TILE           ; print the blank space
    jsr exp_wait_for_nmi
    jsr inc_ppu_position
    lda TMP_ADDR
    clc
    adc #80                 ; add 80 to the temporary address
    sta TMP_ADDR
    bcc +
    inc TMP_ADDR+1
+
    jsr addr_to_bcd         ; convert the value at TMP_ADDR to a BCD
    jsr print_bcd           ; print the result to the screen
    rts

+next_instr:
    cmp #INSTR_PLAY_TIME
    bne +next_instr
    lda #0
    sta BCD_INPUT+1
    lda HOURS
    sta BCD_INPUT
    jsr bin_to_bcd
    jsr clear_bcd_zeros
    ldx #2
    jsr print_bcd_x

    lda #$44
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position

    lda MINUTES
    sta BCD_INPUT
    jsr bin_to_bcd
    ldx #2
    jsr print_bcd_x

    lda #$44
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position

    lda SECONDS
    sta BCD_INPUT
    jsr bin_to_bcd
    ldx #2
    jsr print_bcd_x

    lda #$47
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position

    lda FRAMES
    sta BCD_INPUT
    jsr bin_to_bcd
    ldx #2
    jsr print_bcd_x
    rts

+next_instr:
    cmp #INSTR_SHOW_NUMBER
    bne +next_instr
    ldy #0
    lda (STATS_ADDR),y      ; copy the data at the stats pointer into TMP_ADDR
    sta TMP_ADDR
    iny
    lda (STATS_ADDR),y
    sta TMP_ADDR + 1
    jsr addr_to_bcd         ; convert the value at the address to BCD
    ldx #4
    jsr print_bcd           ; print the last 4 digits of the BCD to the screen
    lda #2
    jsr add_stats_addr      ; Add 2 to the script pointer
    rts

+next_instr:
    cmp #INSTR_SHOW_NUM5
    bne +next_instr
    ldy #0                  ; same as INSTR_SHOW_NUMBER but 5 digits wide.
    lda (STATS_ADDR),y      ; Kept as a separate opcode because widening the
    sta TMP_ADDR            ; 4-digit one would push the monster and spell
    iny                     ; pages past the 32-tile row.
    lda (STATS_ADDR),y
    sta TMP_ADDR + 1
    jsr addr_to_bcd
    ldx #5
    jsr print_bcd_x         ; print all 5 BCD digits (max 65535)
    lda #2
    jsr add_stats_addr
    rts

+next_instr:
    cmp #INSTR_SET_PPU
    bne +next_instr
    ldy #0
    lda (STATS_ADDR),y      ; move the cursor to the indicated position
    sta PPU_POSITION
    iny
    lda (STATS_ADDR),y
    sta PPU_POSITION+1
    iny
    tya
    jsr add_stats_addr
    rts

+next_instr:
    cmp #INSTR_ITEM_TIMES
    bne +next_instr
    jsr render_item_times
    rts

+next_instr:
    cmp #INSTR_SPELL_TIMES
    bne +next_instr
    jsr render_spell_times
    rts

+next_instr:
    cmp #INSTR_AUTOSAVE_ROW
    bne +next_instr
    ldx AUTOSAVE_USES
    bne +
    jmp inc_stats_addr      ; never used: carry on with the row that follows
+   stx BCD_INPUT
    ldx #0
    stx BCD_INPUT+1
-   lda autosave_row_text,x
    jsr convert_character
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position
    inx
    cpx #9
    bne -
    jsr bin_to_bcd
    jsr clear_bcd_zeros
    ldx #0
-   inx                     ; put an x in front of the first digit. The count
    lda BCD_RESULT,x        ; has at most 3, so there is always room for it.
    cmp #$5f
    bne -
    lda #$21                ; the x tile
    sta BCD_RESULT,x
    jsr print_bcd
    ldy #0
    lda (STATS_ADDR),y      ; skip the row this one replaces
    jmp add_stats_addr

+next_instr:
    cmp #INSTR_FINISH
    bne +
    lda #<stats_data        ; we've reached the end of the script, so return
    sta STATS_ADDR          ; to the beginning
    lda #>stats_data
    sta STATS_ADDR+1
+   rts

autosave_row_text:
    .db "AUTO SAVE"

addr_to_bcd:                ; converts a 2 byte value at TMP_ADDR to a BCD
    pha
    ldy #0
    lda (TMP_ADDR),y
    sta BCD_INPUT
    iny
    lda (TMP_ADDR),y
    sta BCD_INPUT,y
    jsr bin_to_bcd
    jsr clear_bcd_zeros
    pla
    tay
    rts

print_bcd:                  ; prints 4 characters of the BCD to the screen
    ldx #4
print_bcd_x:                ; prints X characters of the BCD to the screen
    dex
-   lda BCD_RESULT,x
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position
    dex
    bpl -
    rts

inc_ppu_position:           ; increments the position of the cursor
    lda #1
add_ppu_position:           ; adds A to the position of the cursor
    clc
    adc PPU_POSITION
    sta PPU_POSITION
    lda PPU_POSITION+1
    adc #0
    sta PPU_POSITION+1
    rts

inc_stats_addr:             ; increments the script pointer
    lda #1
add_stats_addr:             ; adds A to the script pointer
    clc
    adc STATS_ADDR
    sta STATS_ADDR
    lda STATS_ADDR+1
    adc #0
    sta STATS_ADDR+1
    rts

; *** Item discovery timestamps: display ***
; ITEM_TIMES (bank_0.asm, $6760) holds ITEM_ROW_COUNT write-once entries of
; 3 bytes each: a 24-bit little-endian copy of the live play-time frame
; counter at $662c, taken the first time that item is acquired. An all-zero
; entry means "never acquired" and is skipped. Bank 3 writes them
; (record_item_time / record_item_time_for_slot); nothing else in the ROM
; writes this region.
;
; Slot order below is fixed and must stay in step with item_slot_table in
; bank_3_patch.asm, which maps an item id to a slot. Display order is not
; this order - INSTR_ITEM_TIMES sorts by timestamp at render time.
;
;   slot  item                 acquired via
;   ----  -------------------  ---------------------------------------
;     0   Erdrick's Sword      equipment byte $be  (grant_erdricks_sword)
;     1   Erdrick's Armor      equipment byte $be  (grant_erdricks_armor)
;     2   Silver Harp          inventory (sort_inventory)
;     3   Stones of Sunlight   inventory
;     4   Erdrick's Token      inventory
;     5   Death Necklace       inventory
;     6   Fairy Flute          inventory
;     7   Staff of Rain        inventory
;     8   Rainbow Drop         inventory (NPC grant)
;     9   Fighter's Ring       inventory
;    10   Magic Key            KEY_TIME (exp_throne_exit / exp_key_gained)
;
; Slot 10, the Magic Key, is listed only when magic_key_row is set - which
; setup_expansion() does unless No Keys is on. Its time is KEY_TIME, outside
; the ten ITEM_TIMES slots; SLOT_OFFSET reaches it by offset like any other
; slot. The page holds 10 rows, so when all 11 slots were acquired the
; Fighter's Ring is left out (user, 2026-12-06); otherwise it is listed.
;
; To add an item: append to SLOT_OFFSET, name_offset and item_names here,
; add its id to item_slot_table in bank_3_patch.asm, widen SORT_LIST in the
; zero-page enum, and decide which row gives way. A page holds 10 rows at
; the current double spacing (ITEM_ROW_COUNT).

; ITEM_TIMES is declared in bank_0.asm (shared constants, included first).
ITEM_ROW_ADDR  EQU $2102   ; first item row, name column (row 8, col 2)
ITEM_ROW_COUNT EQU 10      ; rows 8,10..26 - fills the page exactly
ITEM_ROW_WIDTH EQU 30      ; tiles blanked per row (cols 2-31), enough to
                           ; erase whatever page was displayed before
ITEM_NAME_WIDTH EQU 18     ; the name field on an item row
ITEM_TIME_GAP  EQU 2       ; blank tiles between the 18-char padded name and
                           ; the time, which render_hms prints 8 wide
ROW_TAIL_WIDTH EQU 2       ; cols 28-29, the columns after the time. Written as
                           ; spaces so a row covers its whole width in one pass
                           ; rather than being blanked first. Both pages end
                           ; their time at col 27:
                           ;   item row:      18 + 2     + 8 + 2 = ITEM_ROW_WIDTH
                           ;   spell row: 9 + 4 + 4 + 3 + 8 + 2 = ITEM_ROW_WIDTH

RING_SLOT      EQU 9
KEY_SLOT       EQU 10

SLOT_OFFSET:               ; slot -> byte offset from ITEM_TIMES (slot * 3;
                           ; the Magic Key's KEY_TIME lies further on)
    .db 0, 3, 6, 9, 12, 15, 18, 21, 24, 27, KEY_TIME - ITEM_TIMES

name_offset:               ; slot -> byte offset into item_names (slot * 18)
    .db 0, 18, 36, 54, 72, 90, 108, 126, 144, 162, 180

item_names:
    .db "Erdrick's Sword   "
    .db "Erdrick's Armor   "
    .db "Silver Harp       "
    .db "Stones of Sunlight"
    .db "Erdrick's Token   "
    .db "Death Necklace    "
    .db "Fairy Flute       "
    .db "Staff of Rain     "
    .db "Rainbow Drop      "
    .db "Fighter's Ring    "
    .db "Magic Key         "

; *** Spell acquisition page ***
; Same shape as the item page: 10 rows on the same grid, under the header
; "SPELL       LEVEL     TIME    " - name in cols 0-8, level right-aligned in
; 13-16, time at 20-27.
;
; Names are the classic ones even when Modern Spell Names is on, matching the
; existing SPELL USAGE page, which hardcodes them in its script.
SPELL_NAME_WIDTH EQU 9     ; STOPSPELL is the longest spell name
SPELL_LEVEL_GAP  EQU 4     ; name (cols 0-8) to the level field at col 13
SPELL_LEVEL_WIDTH EQU 4    ; cols 13-16, right-aligned, matching print_bcd's
                           ; width on the SPELL USAGE page. Its right edge lines
                           ; up with the "LEVEL" header, which ends at col 16.
SPELL_TIME_GAP   EQU 3     ; end of the level (col 17) to the time column (20).
                           ; 20 is where render_item_row puts its time - an
                           ; 18-char name plus ITEM_TIME_GAP - so the two pages
                           ; line up.
SPELL_TIME_WIDTH EQU 8     ; render_hms's " H:MM:SS"; blanked instead when the
                           ; row above has the same level (see render_spell_row)

spell_name_offset:         ; spell index -> byte offset into spell_names
    .db 0, 9, 18, 27, 36, 45, 54, 63, 72, 81

spell_alpha:               ; spell index -> its position in alphabetical order.
                           ; Only used to break ties when two spells are learned
                           ; at the same level: HEAL, HEALMORE, HURT, HURTMORE,
                           ; OUTSIDE, RADIANT, REPEL, RETURN, SLEEP, STOPSPELL.
    .db 0, 2, 8, 5, 9, 4, 7, 6, 1, 3

spell_names:               ; dw_spells order, space padded to SPELL_NAME_WIDTH
    .db "HEAL     "
    .db "HURT     "
    .db "SLEEP    "
    .db "RADIANT  "
    .db "STOPSPELL"
    .db "OUTSIDE  "
    .db "RETURN   "
    .db "REPEL    "
    .db "HEALMORE "
    .db "HURTMORE "

spell_order_lt:              ; CMP_SLOT_A, CMP_SLOT_B = spell indices.
                              ; Returns A=1 if A sorts before B, else A=0.
                              ; Ordered by learn level, not timestamp: a multi-
                              ; level jump stamps every spell it grants in
                              ; dw_spells bit order, not level order, so the
                              ; timestamps tie or invert. Ties break
                              ; alphabetically; equal keys return 0, so the
                              ; insertion sort stays stable.
                              ; Alphabetical ties are a deliberate choice, not
                              ; the game's order: the level-up messages walk
                              ; spells in dw_spells bit order, so OUTSIDE is
                              ; announced before HURTMORE when both arrive at
                              ; one level. Matching that would mean breaking
                              ; ties on spell index instead of spell_alpha.
    ldx CMP_SLOT_A
    ldy CMP_SLOT_B
    lda spell_level_table,x
    cmp spell_level_table,y
    bcc @lt
    bne @ge
    lda spell_alpha,x
    cmp spell_alpha,y
    bcc @lt
@ge:
    lda #0
    rts
@lt:
    lda #1
    rts

render_spell_row:            ; A = spell index, PPU_POSITION at the row start.
    sta CUR_SLOT
    tax
    lda spell_name_offset,x
    clc
    adc #<spell_names
    sta NAME_PTR
    lda #0
    adc #>spell_names
    sta NAME_PTR+1
    ldx #SPELL_NAME_WIDTH
    jsr print_name_x          ; PPU_POSITION now at col 9

    ldx #SPELL_LEVEL_GAP
    jsr print_spaces_x        ; cols 9-12, now at the level column

    ldx CUR_SLOT
    lda spell_level_table,x   ; in this bank, so directly readable
    sta BCD_INPUT
    lda #0
    sta BCD_INPUT+1
    jsr bin_to_bcd
    jsr clear_bcd_zeros       ; blank the leading zeros so the number right-
                              ; aligns in its field, the way addr_to_bcd does
                              ; for the SPELL USAGE counts
    ldx #SPELL_LEVEL_WIDTH
    jsr print_bcd_x           ; PPU_POSITION now at col 17

    ldx #SPELL_TIME_GAP
    jsr print_spaces_x        ; cols 17-19, now at the time column

    ; Spells learned at one level all carry that level-up's timestamp, so the
    ; time is printed only on the first row of each level. Rows are sorted by
    ; level, so a row repeats the one above exactly when its level equals the
    ; last one drawn. PREV_LEVEL starts at 0 and levels start at 1, so the top
    ; row always prints - level 1 keeps its 0:00:00, once.
    ldx CUR_SLOT
    lda spell_level_table,x
    cmp PREV_LEVEL
    sta PREV_LEVEL            ; flags still hold the compare
    bne @show_time
    ldx #SPELL_TIME_WIDTH + ROW_TAIL_WIDTH
    jmp print_spaces_x        ; blank cols 20-29 - the row is now fully overwritten

@show_time:                   ; X = CUR_SLOT
    lda SLOT_OFFSET,x
    clc
    adc #<SPELL_TIMES
    sta TMP_ADDR
    lda #0
    adc #>SPELL_TIMES
    sta TMP_ADDR+1
    jsr render_hms            ; cols 20-27
    ldx #ROW_TAIL_WIDTH
    jsr print_spaces_x        ; cols 28-29 - the row is now fully overwritten
    rts

render_spell_times:           ; entry point for the INSTR_SPELL_TIMES opcode.
                              ; Builds the list of learned spells, sorts it,
                              ; then draws ITEM_ROW_COUNT full-width rows.
    ; --- build the list of spells to show ---
    ; Shown if it has a timestamp, or is learned at level 1 - those are granted
    ; at new-game init without a level-up, so the hook never runs and the zero
    ; timestamp is legitimate. Level 0 means not learnable in this seed
    ; (Permanent Repel, No Hurtmore); a level with no timestamp means unreached.
    lda #0
    sta CUR_SLOT
    sta SORT_COUNT
@build_loop:
    ldx CUR_SLOT
    lda spell_level_table,x
    beq @build_skip           ; never learnable in this seed
    cmp #1
    beq @build_add            ; starting spell - always show, at 0:00:00
    ldx CUR_SLOT
    lda SLOT_OFFSET,x
    tax
    lda SPELL_TIMES,x
    ora SPELL_TIMES+1,x
    ora SPELL_TIMES+2,x
    beq @build_skip           ; learnable, but not learned yet
@build_add:
    ldy SORT_COUNT
    lda CUR_SLOT
    sta SORT_LIST,y
    inc SORT_COUNT
@build_skip:
    inc CUR_SLOT
    lda CUR_SLOT
    cmp #ITEM_ROW_COUNT
    bne @build_loop

    ; --- insertion sort SORT_LIST[0..SORT_COUNT-1], by learn level (see spell_order_lt) ---
    lda SORT_COUNT
    cmp #2
    bcc @sort_done
    lda #1
    sta I_IDX
@sort_outer:
    lda I_IDX
    cmp SORT_COUNT
    bcs @sort_done
    lda I_IDX
    sta J_IDX
@sort_inner:
    lda J_IDX
    beq @sort_inner_done
    ldx J_IDX
    lda SORT_LIST,x
    sta CMP_SLOT_A
    dex
    lda SORT_LIST,x
    sta CMP_SLOT_B
    jsr spell_order_lt
    cmp #0
    beq @sort_inner_done
    ldx J_IDX
    lda SORT_LIST,x
    pha
    dex
    lda SORT_LIST,x
    ldy J_IDX
    sta SORT_LIST,y
    pla
    sta SORT_LIST,x
    dec J_IDX
    jmp @sort_inner
@sort_inner_done:
    inc I_IDX
    jmp @sort_outer
@sort_done:

    ; --- draw the rows: learned spells sorted, the rest left blank ---
    lda #<ITEM_ROW_ADDR
    sta ROW_START
    lda #>ITEM_ROW_ADDR
    sta ROW_START+1
    lda #0
    sta SORT_ROW
    sta PREV_LEVEL            ; no level drawn yet (see render_spell_row)
@row_loop:
    lda ROW_START
    sta PPU_POSITION
    lda ROW_START+1
    sta PPU_POSITION+1
    lda SORT_ROW
    cmp SORT_COUNT
    bcs @row_blank            ; nothing for this row - clear it
    ldx SORT_ROW
    lda SORT_LIST,x
    jsr render_spell_row                    ; writes all 30 columns, so it overwrites in place
    jmp @row_next
@row_blank:
    jsr blank_row
@row_next:
    lda ROW_START
    clc
    adc #$40
    sta ROW_START
    lda ROW_START+1
    adc #0
    sta ROW_START+1
    inc SORT_ROW
    lda SORT_ROW
    cmp #ITEM_ROW_COUNT
    bne @row_loop

    ; Restore the play-time variables: every row above ran calculate_play_time
    ; against its own timestamp, overwriting the shared HOURS/MINUTES/SECONDS
    ; that a later INSTR_PLAY_TIME reads. The script loops, so this must reset.
    lda #<$6f00
    sta TMP_ADDR
    lda #>$6f00
    sta TMP_ADDR+1
    jsr calculate_play_time
    rts

render_hms:                  ; TMP_ADDR = pointer to a 3-byte LE frame count;
                              ; prints "H:MM:SS" at PPU_POSITION. The hour is
                              ; always shown, even when zero: suppressing it
                              ; would mix 5- and 7-character times in one column.
    jsr calculate_play_time
    lda #0
    sta BCD_INPUT+1
    lda HOURS
    sta BCD_INPUT
    jsr bin_to_bcd
    jsr clear_bcd_zeros
    ldx #2
    jsr print_bcd_x

    lda #$44
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position

    lda MINUTES
    sta BCD_INPUT
    jsr bin_to_bcd
    ldx #2
    jsr print_bcd_x

    lda #$44
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position

    lda SECONDS
    sta BCD_INPUT
    jsr bin_to_bcd
    ldx #2
    jsr print_bcd_x
    rts

print_name_x:                ; NAME_PTR set, X = field width; prints exactly
                              ; that many chars. Names are space padded to the
                              ; field width so a short one erases the tail of
                              ; whatever was there before. Clobbers X.
    ldy #0
@loop:
    lda (NAME_PTR),y
    jsr convert_character
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position
    iny
    dex
    bne @loop
    rts

blank_row:                   ; blanks ITEM_ROW_WIDTH tiles from PPU_POSITION,
                              ; clearing the full width of one row. Only needed
                              ; for rows with nothing to show - a row that has
                              ; content covers its own width.
    ldx #ITEM_ROW_WIDTH
print_spaces_x:              ; writes X blank tiles at PPU_POSITION.
                              ; Rows write their gaps rather than skipping them
                              ; by advancing PPU_POSITION, so a row overwrites
                              ; its full width in one pass. Blanking first is
                              ; what made this page flicker.
@loop:
    lda #$5f
    sta NEXT_TILE
    jsr exp_wait_for_nmi
    jsr inc_ppu_position
    dex
    bne @loop
    rts

slot_time_lt:                ; CMP_SLOT_A, CMP_SLOT_B = slot numbers.
                              ; Returns A=1 if time[A] < time[B], else A=0.
                              ; 24-bit compare, high byte first; equal values
                              ; return 0 so the insertion sort stays stable.
    lda CMP_SLOT_A
    tax
    lda SLOT_OFFSET,x
    sta OFF_A
    lda CMP_SLOT_B
    tax
    lda SLOT_OFFSET,x
    sta OFF_B
    ldx OFF_A
    ldy OFF_B
    lda ITEM_TIMES+2,x
    cmp ITEM_TIMES+2,y
    bcc @lt
    bne @ge
    lda ITEM_TIMES+1,x
    cmp ITEM_TIMES+1,y
    bcc @lt
    bne @ge
    lda ITEM_TIMES+0,x
    cmp ITEM_TIMES+0,y
    bcc @lt
@ge:
    lda #0
    rts
@lt:
    lda #1
    rts

render_item_row:             ; A = slot number, PPU_POSITION at the row start.
                              ; Draws the name, gap, timestamp and trailing
                              ; columns - the whole ITEM_ROW_WIDTH.
    sta CUR_SLOT
    tax
    lda name_offset,x
    clc
    adc #<item_names
    sta NAME_PTR
    lda #0
    adc #>item_names
    sta NAME_PTR+1
    ldx #ITEM_NAME_WIDTH
    jsr print_name_x          ; PPU_POSITION now at row_start+18
    ldx #ITEM_TIME_GAP
    jsr print_spaces_x        ; cols 18-19, now at the time column
    ldx CUR_SLOT
    lda SLOT_OFFSET,x
    clc
    adc #<ITEM_TIMES
    sta TMP_ADDR
    lda #0
    adc #>ITEM_TIMES
    sta TMP_ADDR+1
    jsr render_hms            ; cols 20-27
    ldx #ROW_TAIL_WIDTH
    jsr print_spaces_x        ; cols 28-29 - the row is now fully overwritten
    rts

render_item_times:            ; entry point for the INSTR_ITEM_TIMES opcode.
                              ; Builds the list of acquired slots, sorts it by
                              ; timestamp, then draws ITEM_ROW_COUNT full-width
                              ; rows.
    ; --- build the unsorted list of acquired slots, in slot order ---
    lda #0
    sta CUR_SLOT
    sta SORT_COUNT
@build_loop:
    ldx CUR_SLOT
    lda SLOT_OFFSET,x
    tax
    lda ITEM_TIMES,x
    ora ITEM_TIMES+1,x
    ora ITEM_TIMES+2,x
    beq @build_skip
    ldy SORT_COUNT
    lda CUR_SLOT
    sta SORT_LIST,y
    inc SORT_COUNT
@build_skip:
    inc CUR_SLOT
    lda CUR_SLOT
    cmp #KEY_SLOT
    bcc @build_loop           ; slots 0-9: always
    bne @build_done           ; past the Magic Key's slot
    lda magic_key_row
    bne @build_loop           ; slot 10 only when keys are on
@build_done:
    ; --- 11 acquired = every slot, in slot order: drop the Fighter's Ring ---
    lda SORT_COUNT
    cmp #ITEM_ROW_COUNT+1
    bne @fits
    lda #KEY_SLOT             ; SORT_LIST[9] is the ring, [10] the key
    sta SORT_LIST+RING_SLOT
    dec SORT_COUNT
@fits:

    ; --- insertion sort SORT_LIST[0..SORT_COUNT-1], earliest time first ---
    lda SORT_COUNT
    cmp #2
    bcc @sort_done
    lda #1
    sta I_IDX
@sort_outer:
    lda I_IDX
    cmp SORT_COUNT
    bcs @sort_done
    lda I_IDX
    sta J_IDX
@sort_inner:
    lda J_IDX
    beq @sort_inner_done
    ldx J_IDX
    lda SORT_LIST,x
    sta CMP_SLOT_A
    dex
    lda SORT_LIST,x
    sta CMP_SLOT_B
    jsr slot_time_lt
    cmp #0
    beq @sort_inner_done
    ldx J_IDX
    lda SORT_LIST,x
    pha
    dex
    lda SORT_LIST,x
    ldy J_IDX
    sta SORT_LIST,y
    pla
    sta SORT_LIST,x
    dec J_IDX
    jmp @sort_inner
@sort_inner_done:
    inc I_IDX
    jmp @sort_outer
@sort_done:

    ; --- render all ITEM_ROW_COUNT rows: acquired items (sorted), blank otherwise ---
    lda #<ITEM_ROW_ADDR
    sta ROW_START
    lda #>ITEM_ROW_ADDR
    sta ROW_START+1
    lda #0
    sta SORT_ROW
@row_loop:
    lda ROW_START
    sta PPU_POSITION
    lda ROW_START+1
    sta PPU_POSITION+1
    lda SORT_ROW
    cmp SORT_COUNT
    bcs @row_blank            ; nothing for this row - clear it
    ldx SORT_ROW
    lda SORT_LIST,x
    jsr render_item_row       ; writes all 30 columns, so it overwrites in place
    jmp @row_next
@row_blank:
    jsr blank_row
@row_next:
    lda ROW_START
    clc
    adc #$40
    sta ROW_START
    lda ROW_START+1
    adc #0
    sta ROW_START+1
    inc SORT_ROW
    lda SORT_ROW
    cmp #ITEM_ROW_COUNT
    bne @row_loop

    ; Restore the play-time variables. Every item row above ran
    ; calculate_play_time against its own timestamp, which overwrites the
    ; shared HOURS/MINUTES/SECONDS/FRAMES. The previous page's
    ; INSTR_PLAY_TIME reads those, and the stats script loops forever, so
    ; without this it would print the last item's time on every pass after
    ; the first. (The old Play Time row happened to do this implicitly.)
    lda #<$6f00
    sta TMP_ADDR
    lda #>$6f00
    sta TMP_ADDR+1
    jsr calculate_play_time
    rts

credits_data:

    .db INSTR_SET_PPU
    .word $21aa ; PPU address
    .db INSTR_REPEAT_CHAR, 12, " "
    .db INSTR_SET_PPU
    .word $21ca ; PPU address
    .db INSTR_REPEAT_CHAR, 12, " "

    .db INSTR_WRITE_ZP, NMI_FLAGS, NMI_INIT_PPU
;     .db INSTR_LOAD_CHR, 1

    .db INSTR_SET_PPU
    .word $23c0
    .db INSTR_SET_PPUATTR, 8, $55
    .db INSTR_SET_PPUATTR, 4, $f5
    .db INSTR_SET_PPUATTR, 1, $f9
    .db INSTR_SET_PPUATTR, 3, $fa

    .db INSTR_WRITE_ZP, RAW_CHAR_FLAG, 1
    .db INSTR_SET_PPU
    .word $2043
    .db $74, $75, $76, $77, $78, $79, $7a, $7b, $7c, $7d, $7e, $7f, $80
    .db $81, $82, $83, $84, $85, $86, $85, $86, $87, $88, $89, $8a
    .db INSTR_SET_PPU
    .word $2063
    .db $8d, $8e, $8f, $90, $91, $92, $93, $94, $95, $96, $97, $98
    .db $99, $9a, $9b, $9c, $9d, $9e, $9f, $9e, $9f, $a0, $a1, $a2, $a3
    .db INSTR_SET_PPU
    .word $2087
    .db $a5, $5f, $a6, $a7
    .db INSTR_SET_PPU
    .word $2091
    .db $a8
    .db INSTR_WRITE_ZP, RAW_CHAR_FLAG, 0

    .db "RANDOMIZER"

    .db INSTR_SET_PPU
    .word $23d2
    .db INSTR_SET_PPUATTR, 4, $ff

    .db INSTR_SET_PPU
    .word $2148
    .db " DEVELOPED BY"
    .db INSTR_SET_PPU
    .word $2188
    .db "    MCGREW   "

    .db INSTR_WAIT, 240

    .db INSTR_SET_PPU
    .word $20e8
    .db "CONTRIBUTORS "
    .db INSTR_SET_PPU

    .word $23d2
    .db INSTR_SET_PPUATTR, 4, $0

    .db INSTR_SET_PPU
    .word $2148
    .db "gameboyf9     "
    .db INSTR_SET_PPU
    .word $2188
    .db "CaitSith2     "
    .db INSTR_SET_PPU
    .word $21c8
    .db "dvj           "
    .db INSTR_SET_PPU
    .word $2208
    .db "bunder2015    "
    .db INSTR_SET_PPU
    .word $2248
    .db "Dwedit        "
    .db INSTR_SET_PPU
    .word $2288
    .db "ArchfieldMonk "
    .db INSTR_SET_PPU
    .word $22c8
    .db "Crumps Brother"
    .db INSTR_SET_PPU
    ; Lines from here on are padded only as far as the text they overwrite
    ; (rows 24 and 26 are blank when the credits start, on both the vanilla
    ; and the skip-credits path). Re-check the padding if names move.
    .word $2308
    .db "juef"
    .db INSTR_SET_PPU
    .word $2348
    .db "sillydabbit"

    .db INSTR_WAIT, 240

    .db INSTR_SET_PPU
    .word $20e8
    .db "SPRITE WORK   "
    .db INSTR_SET_PPU
    .word $2148
    .db "Xarnax42      "
    .db INSTR_SET_PPU
    .word $2188
    .db "Ryuseishin    "
    .db INSTR_SET_PPU
    .word $21c8
    .db "mcgrew        "
    .db INSTR_SET_PPU
    .word $2208
    .db "MisterHomes   "
    .db INSTR_SET_PPU
    .word $2248
    .db "Invenerable   "
    .db INSTR_SET_PPU
    .word $2288
    .db "EdgeTalvaron  "
    .db INSTR_SET_PPU
    .word $22c8
    .db "shMike        "
    .db INSTR_SET_PPU
    .word $2308
    .db "bunder2015    "
    .db INSTR_SET_PPU
    .word $2348
    .db "Angel FM   "           ; covers "sillydabbit"

    .db INSTR_WAIT, 240

    ; second SPRITE WORK page: the heading stays; rows 20-26 still hold
    ; page one's names, so blank them (REPEAT_CHAR writes count + 1 tiles)
    .db INSTR_SET_PPU
    .word $2148
    .db "Avodroc42"             ; covers "Xarnax42"
    .db INSTR_SET_PPU
    .word $2188
    .db "Dwedit    "            ; covers "Ryuseishin"
    .db INSTR_SET_PPU
    .word $21c8
    .db "Zatrex17"              ; covers "mcgrew"
    .db INSTR_SET_PPU
    .word $2208
    .db "HoodyTwoShoes"         ; covers "MisterHomes"
    .db INSTR_SET_PPU
    .word $2248
    .db "sillydabbit"           ; covers "Invenerable"
    .db INSTR_SET_PPU
    .word $2288
    .db INSTR_REPEAT_CHAR, 13, " "
    .db INSTR_SET_PPU
    .word $22c8
    .db INSTR_REPEAT_CHAR, 13, " "
    .db INSTR_SET_PPU
    .word $2308
    .db INSTR_REPEAT_CHAR, 13, " "
    .db INSTR_SET_PPU
    .word $2348
    .db INSTR_REPEAT_CHAR, 13, " "

stats_data:
    .db INSTR_WAIT, 240

    ; The follwing is for stat display
    .db INSTR_SET_PPU
    .word $20e8 ; PPU address
    .db INSTR_REPEAT_CHAR, 12, " "

    .db INSTR_SET_PPU
    .word $20c2
    .db "MONSTER     FOUGHT  WON DIED"

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "Slime         "      ; /* 0 */
    .db INSTR_MON_STAT, 0

    .db INSTR_SET_PPU
    .word $2142 ; PPU address
    .db "Red Slime     "
    .db INSTR_MON_STAT, 1

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "Drakee        "
    .db INSTR_MON_STAT, 2

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "Ghost         "
    .db INSTR_MON_STAT, 3

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "Magician      "
    .db INSTR_MON_STAT, 4

    .db INSTR_SET_PPU
    .word $2242 ; PPU address
    .db "Magidrakee    "
    .db INSTR_MON_STAT, 5

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "Scorpion      "
    .db INSTR_MON_STAT, 6

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "Druin         "
    .db INSTR_MON_STAT, 7

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "Poltergeist   "
    .db INSTR_MON_STAT, 8

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "Droll         "
    .db INSTR_MON_STAT, 9

    .db INSTR_WAIT, 240

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "Drakeema      "  ;  /* 10 */
    .db INSTR_MON_STAT, 10

    .db INSTR_SET_PPU
    .word $2142 ; PPU address
    .db "Skeleton      "
    .db INSTR_MON_STAT, 11

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "Warlock       "
    .db INSTR_MON_STAT, 12

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "Metal Scorpion"
    .db INSTR_MON_STAT, 13

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "Wolf          "
    .db INSTR_MON_STAT, 14

    .db INSTR_SET_PPU
    .word $2242 ; PPU address
    .db "Wraith        "
    .db INSTR_MON_STAT, 15

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "Metal Slime   "
    .db INSTR_MON_STAT, 16

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "Specter       "
    .db INSTR_MON_STAT, 17

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "Wolflord      "
    .db INSTR_MON_STAT, 18

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "Druinlord     "
    .db INSTR_MON_STAT, 19

    .db INSTR_WAIT, 240

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "Drollmagi     "  ; /* 20 */
    .db INSTR_MON_STAT, 20

    .db INSTR_SET_PPU
    .word $2142 ; PPU address
    .db "Wyvern        "
    .db INSTR_MON_STAT, 21

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "Rogue Scorpion"
    .db INSTR_MON_STAT, 22

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "Wraith Knight "
    .db INSTR_MON_STAT, 23

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "Golem         "
    .db INSTR_MON_STAT, 24

    .db INSTR_SET_PPU
    .word $2242 ; PPU address
    .db "Goldman       "
    .db INSTR_MON_STAT, 25

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "Knight        "
    .db INSTR_MON_STAT, 26

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "Magiwyvern    "
    .db INSTR_MON_STAT, 27

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "Demon Knight  "
    .db INSTR_MON_STAT, 28

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "Werewolf      "
    .db INSTR_MON_STAT, 29

    .db INSTR_WAIT, 240

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "Green Dragon  " ; /* 30 */
    .db INSTR_MON_STAT, 30

    .db INSTR_SET_PPU
    .word $2142 ; PPU address
    .db "Starwyvern    "
    .db INSTR_MON_STAT, 31

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "Wizard        "
    .db INSTR_MON_STAT, 32

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "Axe Knight    "
    .db INSTR_MON_STAT, 33

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "Blue Dragon   "
    .db INSTR_MON_STAT, 34

    .db INSTR_SET_PPU
    .word $2242 ; PPU address
    .db "Stoneman      "
    .db INSTR_MON_STAT, 35

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "Armored Knight"
    .db INSTR_MON_STAT, 36

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "Red Dragon    "
    .db INSTR_MON_STAT, 37

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "Dragonlord 1  "
    .db INSTR_MON_STAT, 38

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "Dragonlord 2  "
    .db INSTR_MON_STAT, 39

    .db INSTR_WAIT, 240

    ; Item discovery timestamps page
    ; Header is uppercase to match every other header row on this screen -
    ; the header rows use a subpalette in which the font's main colour is
    ; black, so mixed-case text renders unreadably there. The string is
    ; padded to 30 chars (cols 2-31) so it fully erases whichever header was
    ; there before it (the last monster page's, or "OTHER STATS" on the loop
    ; back around), which would otherwise leave characters behind.
    .db INSTR_SET_PPU
    .word $20c2 ; PPU address
    .db "KEY ITEMS             TIME    "

    .db INSTR_ITEM_TIMES

    ; Play Time is omitted here: row 26 is needed for the 10th item, and the
    ; page still lands last on SPELL USAGE. The renderer overwrites every row
    ; it uses, so no clear is needed.

    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 120 ; 6s total - INSTR_WAIT takes a single byte of frames

    ; Spell acquisition page. Ordered after the item page: the key items are the
    ; headline of a run, so they lead, and Play Time still lands last on SPELL
    ; USAGE. Header is uppercase and padded to 30 chars for the same reasons as
    ; the item page: the header subpalette renders mixed case unreadably, and a
    ; short string would leave the previous header's tail on screen.
    .db INSTR_SET_PPU
    .word $20c2 ; PPU address
    .db "SPELL       LEVEL     TIME    "

    .db INSTR_SPELL_TIMES

    .db INSTR_WAIT, 240
    .db INSTR_WAIT, 120 ; 6s total - INSTR_WAIT takes a single byte of frames

    .db INSTR_SET_PPU
    .word $20c2
    .db " SPELL USAGE"
    .db INSTR_REPEAT_CHAR, 19, " "

    .db INSTR_SET_PPU
    .word $2102 ; PPU address
    .db "HEAL     "
    .db INSTR_SHOW_NUMBER
    .word $665c ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2142
    .db "HURT     "
    .db INSTR_SHOW_NUMBER
    .word $665e ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2182 ; PPU address
    .db "SLEEP    "
    .db INSTR_SHOW_NUMBER
    .word $6660 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $21c2 ; PPU address
    .db "RADIANT  "
    .db INSTR_SHOW_NUMBER
    .word $6662 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2202 ; PPU address
    .db "STOPSPELL"
    .db INSTR_SHOW_NUMBER
    .word $6664 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2242
    .db "OUTSIDE  "
    .db INSTR_SHOW_NUMBER
    .word $6666 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2282 ; PPU address
    .db "RETURN   "
    .db INSTR_SHOW_NUMBER
    .word $6668 ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $22c2 ; PPU address
    .db "REPEL    "
    .db INSTR_SHOW_NUMBER
    .word $666a ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2302 ; PPU address
    .db "HEALMORE "
    .db INSTR_SHOW_NUMBER
    .word $666c ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $2342 ; PPU address
    .db "HURTMORE "
    .db INSTR_SHOW_NUMBER
    .word $666e ; Data address
    .db INSTR_REPEAT_CHAR, 16, " "

    .db INSTR_SET_PPU
    .word $20d2
    .db "OTHER STATS"

    .db INSTR_SET_PPU
    .word $2111 ; PPU address
    .db "Deaths   "
    .db INSTR_SHOW_NUMBER
    .word $6630 ; Data address

    .db INSTR_SET_PPU
    .word $2151
    .db "Attacks  "
    .db INSTR_SHOW_NUMBER
    .word $6632 ; Data address

    .db INSTR_SET_PPU
    .word $2191 ; PPU address
    .db "Crits    "
    .db INSTR_SHOW_NUMBER
    .word $6634 ; Data address

;     .db INSTR_SET_PPU
;     .word $21d0 ; PPU address
;     .db "Misses   "
;     .db INSTR_SHOW_NUMBER
;     .word $6636 ; Data address

    .db INSTR_SET_PPU
    .word $21d1 ; PPU address
    .db "Dodges   "
    .db INSTR_SHOW_NUMBER
    .word $6638 ; Data address

    .db INSTR_SET_PPU
    .word $2211 ; PPU address
    .db "Blocks   "
    .db INSTR_SHOW_NUMBER
    .word $663c ; Data address

    .db INSTR_SET_PPU
    .word $2251 ; PPU address
    .db "Ambushes "
    .db INSTR_SHOW_NUMBER
    .word $663e ; Data address

    .db INSTR_SET_PPU
    .word $2291 ; PPU address
    .db "Bonks    "
    .db INSTR_SHOW_NUMBER
    .word $663a ; Data address

    .db INSTR_SET_PPU
    .word $22d1 ; PPU address
    .db "Steps   "      ; 8 chars, not 9: the 5-digit field then ends in the
    .db INSTR_SHOW_NUM5  ; same column as the 4-digit numbers above it
    .word STEP_COUNT ; Data address

    ; The level the run finished on, in the row the "Play Time" label used to
    ; occupy. Padded to the 9-char label field every other stat on this page
    ; uses, so INSTR_SHOW_NUMBER's 4-wide value lands in the identical column
    ; (label 17-25, number 26-29) and no new opcode is needed. One word, like
    ; Deaths and Steps above it - every figure on this page is an end-of-run
    ; total, so "Level" can only mean the level the run ended on.
    ; The time below is left unlabelled: it is the only time on the page, in an
    ; unmistakable format, directly beneath the line it belongs to.
    .db INSTR_SET_PPU
    .word $2311 ; PPU address
    ; A run continued from the autosave shows "AUTO SAVE  x1" here instead, so
    ; it can be told apart; the byte is how much script that skips.
    .db INSTR_AUTOSAVE_ROW, @level_row_end - $
@level_row:
    .db "Level    "
    .db INSTR_SHOW_NUMBER
    .word WIN_LEVEL ; Data address
@level_row_end:
    .db INSTR_SET_PPU
    ; Centred in the OTHER STATS column rather than right-aligned with the
    ; stat numbers above. The column's content runs cols 17-29 and the time
    ; field is a fixed 11 wide - INSTR_PLAY_TIME always prints 2 digits for
    ; each of hours, minutes, seconds and frames plus 3 separators - so col
    ; 18 centres it and nothing about it varies with run length. Only the
    ; leading hour digit changes: clear_bcd_zeros blanks it under 10 hours,
    ; which fills one more cell on the left but never moves the field.
    .word $2352 ; PPU address
    .db INSTR_PLAY_TIME


    .db INSTR_WAIT, 240
    .db INSTR_FINISH

stats_done:
        jmp stats_done

calculate_play_time:     ; converts the 24-bit frame count at (TMP_ADDR) into
                          ; HOURS/MINUTES/SECONDS/FRAMES
    ; divide frames into hours
    ldx #2
-   txa
    tay
    lda (TMP_ADDR),y
    sta DIVIDEND,x
    lda hours_divisor,x
    sta DIVISOR,x
    dex
    bpl -
    jsr divide_24_bit
    lda DIVIDEND
    sta HOURS

    ; divide the remainder into minutes
    ldx #2
-   lda REMAINDER,x
    sta DIVIDEND,x
    lda minutes_divisor,x
    sta DIVISOR,x
    dex
    bpl -
    jsr divide_24_bit
    lda DIVIDEND
    sta MINUTES

    ; divide the remainder into seconds
    ; multiply seconds by 10 and divide by 601 for more accuracy
    ldx #2
-   lda REMAINDER,x
    sta MULTIPLICAND,x
    lda seconds_multiplier,x
    sta MULTIPLIER,x
    dex
    bpl -
    jsr multiply_16_bit
    ldx #2
-   lda PRODUCT,x
    sta DIVIDEND,x
    lda seconds_divisor,x
    sta DIVISOR,x
    dex
    bpl -
    jsr divide_24_bit
    lda DIVIDEND
    sta SECONDS

    ; the remainder is frames x 10 (range 0-600).
    ; if it's > 255, subtract 1 to get in the range 0-599.
    lda REMAINDER+1
    beq +
    lda REMAINDER
    sec
    sbc #1
    sta REMAINDER
    lda REMAINDER+1
    sbc #0             ; borrow only - #1 here would subtract 257, not 1
    sta REMAINDER+1
    +
    ; divide by 6 to get centiseconds
    ldx #2
-   lda REMAINDER,x
    sta DIVIDEND,x
    lda frames_divisor,x
    sta DIVISOR,x
    dex
    bpl -
    jsr divide_24_bit
    lda DIVIDEND
    sta FRAMES
+   rts


multiply_16_bit:
    ; multiplicand is 16 bits, multiplier is 8 bits.
    ; this function will not work properly if the result is > 16 bits
    lda #0
    sta PRODUCT
    sta PRODUCT+1
    sta PRODUCT+2
    ldx MULTIPLIER
    beq +
    lda MULTIPLICAND
    sta PRODUCT
    lda MULTIPLICAND+1
    sta PRODUCT+1
    dex
    beq +
-   lda PRODUCT
    clc
    adc MULTIPLICAND
    sta PRODUCT
    lda PRODUCT+1
    adc MULTIPLICAND+1
    sta PRODUCT+1
    dex
    bne -
+   rts

divide_24_bit:
    ldx #24           ;repeat for each bit
    lda #0            ;preset remainder to 0
    sta REMAINDER
    sta REMAINDER+1
    sta REMAINDER+2

-divloop:
    asl DIVIDEND    ;dividend lb & hb*2, msb -> Carry
    rol DIVIDEND+1
    rol DIVIDEND+2
    rol REMAINDER    ;remainder lb & hb * 2 + msb from carry
    rol REMAINDER+1
    rol REMAINDER+2
    lda REMAINDER
    sec
    sbc DIVISOR    ;substract divisor to see if it fits in
    tay            ;lb result -> Y, for we may need it later
    lda REMAINDER+1
    sbc DIVISOR+1
    sta PZTEMP
    lda REMAINDER+2
    sbc DIVISOR+2
    bcc +skip   ;if carry=0 then divisor didn't fit in yet

    sta REMAINDER+2    ;else save substraction result as new remainder,
    lda PZTEMP
    sta REMAINDER+1
    sty REMAINDER
    inc DIVIDEND     ;and INCrement result cause divisor fit in 1 times

+skip:
    dex
    bne -divloop
    rts

hours_divisor:
    hex 28 4d 03 ; 216,360 - frames per hour
minutes_divisor:
    hex 16 0e 00 ;   3,606 - frames per minute
seconds_multiplier:
    hex 0a 00 00 ;      10
seconds_divisor:
    hex 59 02 00 ;     601 - 60.1 frames per second
frames_divisor:
    hex 06 00 00 ;       6

bin_to_bcd:
    lda #$00
    sta BCD_RESULT+0
    sta BCD_RESULT+1
    sta BCD_RESULT+2
    sta BCD_RESULT+3
    sta BCD_RESULT+4
    ldx #$10

-   asl BCD_INPUT+0
    rol BCD_INPUT+1
    ldy BCD_RESULT+0
    lda bin_table, y
    rol a
    sta BCD_RESULT+0
    ldy BCD_RESULT+1
    lda bin_table, y
    rol a
    sta BCD_RESULT+1
    ldy BCD_RESULT+2
    lda bin_table, y
    rol a
    sta BCD_RESULT+2
    ldy BCD_RESULT+3
    lda bin_table, y
    rol a
    sta BCD_RESULT+3
    rol BCD_RESULT+4
    dex
    bne -
    rts

clear_bcd_zeros:
    ldx #$05
    dex
-   lda BCD_RESULT,x
    bne +
    lda #$5f
    sta BCD_RESULT,x
    dex
    bne -
+   rts

bin_table:
   .db $00, $01, $02, $03, $04, $80, $81, $82, $83, $84

load_chr_bank_0:
    sta $bfff
    lsr
    sta $bfff
    lsr
    sta $bfff
    lsr
    sta $bfff
    lsr
    sta $bfff
    rts

stats_palette:
    .hex 0f 31 0f 31
    .hex 0f 2a 0f 0f
    .hex 0f 10 0f 10
    .hex 0f 0f 27 27

; clear_screen:
;     lda #$00
;     sta PPUMASK     ; disable rendering
;     lda #$20
;     sta PPUADDR
;     lda #$00
;     sta PPUADDR
;     ldx #$c0
;     ldy #3
;     lda #$5f
; -   sta PPUDATA
;     dex
;     bpl -
;     dey
;     bpl -
;     lda #%00011010
;     rts

init_ppu:
    ; load the palette
    lda #$3f
    sta PPUADDR
    lda #$00
    sta PPUADDR
    ldx #$00
-   lda stats_palette, x
    sta PPUDATA
    inx
    cpx #$10
    bne -
    lda #$23
    sta PPUADDR
    ldx #$c0
    stx PPUADDR
    lda #0
-   sta PPUDATA
    inx
    bne -
    rts
    

exp_reset: 

irq:
nmi:
    pha
    txa
    pha
    tya
    pha
    inc VBLANK

;     lda #$00
;     sta PPUSCROLL
;     sta PPUSCROLL
    inc FRAMECOUNT

    lda #$00
    sta PPUMASK     ; disable rendering

    lda NMI_FLAGS
    and #NMI_INIT_PPU
    beq +
    jsr init_ppu
+   lda #0
    sta NMI_FLAGS

    lda NEXT_TILE      ; load the next tile
    ldx PPUATTR_LEN    ; if this is non-zero, we're doing PPU Attributes
    bne +
    cmp NMI_SKIP_TILE  ; otherwise see if a tile is set
    beq ++
    ldx #1
+   lda PPU_POSITION+1
    sta PPUADDR
    lda PPU_POSITION
    sta PPUADDR
    lda NEXT_TILE
-   sta PPUDATA        ; write it to the PPU
    dex
    bne -
    stx PPUATTR_LEN
    lda NMI_SKIP_TILE
    sta NEXT_TILE
++
    lda #$20
    sta PPUADDR
    lda #$00
    sta PPUADDR
    lda #%00011010
    sta PPUMASK     ; enable rendering

    ; Read the controller once a frame and discard it. Nothing here uses the
    ; buttons, but flash carts (Everdrive) open their in-game menu by watching
    ; the game read $4016, so without this the menu can't be reached here.
    ldx #7          ; 8 reads (7..0); 7 is odd, so it also strobes high
    stx $4016
    sta $4016       ; strobe low: A is still %00011010 (even)
-   lda $4016
    dex
    bpl -

    jsr famistudio_update

    ; FamiStudio writes a pulse channel's period high byte ($4003/$4007) only
    ; when it changes, since that write restarts the waveform. A flash cart's
    ; in-game menu can restore that register wrong, and the pitch then stays
    ; off until the song happens to change it. Whenever a pulse channel starts
    ; a new note, write FamiStudio's own copy of the high byte back, so a wrong
    ; value lasts until the next note at most. The restart lands on the note's
    ; first frame.
    ldx #1
-   lda famistudio_chn_note,x
    cmp LAST_NOTE,x
    beq +
    sta LAST_NOTE,x
    txa
    asl a
    asl a
    tay             ; 0 or 4: $4003 or $4007
    lda famistudio_pulse1_prev,x
    bmi +           ; $80: nothing written yet
    sta $4003,y
+   dex
    bpl -

    pla
    tay
    pla
    tax
    pla
    rti

exp_wait_for_nmi:
    lda #$00
    sta VBLANK
-   lda VBLANK
    beq -
    rts

.include famistudio_conf.asm
.include famistudio_asm6.asm

; *** Spell learn levels ***
; Pinned at a fixed address so setup_expansion() can write it directly, the way
; credit_music.c already writes &rom->expansion[0x4000]. CPU $bf00 in bank 4 is
; expansion offset 0x7f00; the bank's code ends at $b84e, so this cannot collide
; - and if it ever did, the assembler would say so.
;
; It lives here, rather than in bank 3 with the rest of the patch, because this
; is the bank the renderer runs in. While the credits are up, $c000-$ffff holds
; bank_7, not bank 3, so a bank-3 table would be unreadable from here. Keeping
; the data with the code that reads it removes the problem instead of working
; around it with an SRAM copy.
.org $bf00
spell_level_table:     ; spell index -> the level at which that spell is learned.
                       ; Filled in by setup_expansion() from rom->stats, which is
                       ; where the randomizer records which spells each level
                       ; grants. 0 means the spell is never learnable in this
                       ; seed - Permanent Repel and No Hurtmore set the level to
                       ; 255, so those bits never appear in the stats table.
    .db 0, 0, 0, 0, 0, 0, 0, 0, 0, 0

magic_key_row:         ; $bf0a, expansion offset 0x7f0a. Nonzero = the KEY
                       ; ITEMS page also lists the Magic Key (Fighter's Ring
                       ; gives way only when all 11 items were acquired).
                       ; Set by setup_expansion() unless No Keys is on.
    .db 0

.org $c000
