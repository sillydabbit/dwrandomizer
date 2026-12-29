
.org $c288

; $c288 held the dispatch table. It has moved to the end of this bank
; (exp_dispatch) because it is the one thing here that grows: every entry added
; to it pushes all 25 routines below it down, and those addresses are the hook
; targets the C side patches in. It is read by label now, so it can grow
; without moving anything.
;
; The 18 bytes it left behind hold the stubs below, which is also what puts
; them within branch range of exec_expansion_sub. @stubs_end guards the
; boundary, because a backwards .org overwrites silently rather than failing.

stash_and_add:          ; replaces sort_inventory's own "jsr b3_e01b".
                        ; b3_e01b shifts $3e left 4 bits when the item lands in
                        ; the high nibble of a slot, so the id cannot be read
                        ; back afterwards - capture it first. STA sets no flags,
                        ; and b3_e01b opens "sta $3e / ldx #$00", so it cares
                        ; about neither the flags nor the X it is handed. The
                        ; tail-call leaves the return address exactly where the
                        ; original jsr would have.
    sta ITEM_ADD_ID
    jmp b3_e01b

; Both grants tail-call through exec_expansion_sub, so the expansion routine's
; own rts returns straight to the patch site.

grant_erdricks_sword:   ; replaces the original 6-byte equip-write at $e2a6
    ldy #18
    bne exec_expansion_sub

grant_erdricks_armor:   ; replaces the original 6-byte equip-write at $e2f6
    ldy #20
    bne exec_expansion_sub

@stubs_end:
.if @stubs_end > $c29a
    .error "the $c288 stubs have overrun the 18 bytes the dispatch table left"
.endif

.org $c29a              ; first byte past the old table. Everything from here
                        ; down sits at its original address, which is the point
                        ; of the whole arrangement - the .error above is what
                        ; keeps it true.

start_dwr_credits:
    ldy #0
    beq exec_expansion_sub

inc_attack_ctr:
    brk
    hex 04 17
    lda #2
    tay
    jsr exec_expansion_sub
    rts

inc_crit_ctr:
    brk
    hex 04 17
    lda #4
    ldy #2
    bne exec_expansion_sub

inc_miss_ctr:
    brk
    hex 04 17
    lda #6
    ldy #2
    bne exec_expansion_sub

inc_dodge_ctr:
    brk
    hex 04 17
    lda #8
    ldy #2
    bne exec_expansion_sub

inc_bonk_ctr:
    brk
    hex 04 17
    lda #10
    ldy #2
    bne exec_expansion_sub

inc_death_ctr:
    brk
    hex 04 17
    lda #0
    ldy #2
    bne exec_expansion_sub

blocked_in_front:
    jsr do_dialog_lo  ; but was blocked in front
    hex f6
    ldy #2
    lda #12
    bne exec_expansion_sub

player_ambushed:
    jsr do_dialog_lo  ; attacked before ready
    hex e4
    lda #14
    ldy #2
;     bne exec_expansion_sub

exec_expansion_sub:
    pha
;     lda #$4c
;     sta $7f00
    lda exp_dispatch,y
    sta $7f01
    lda exp_dispatch+1,y
    sta $7f02
    lda $6004
    sta $7004
    lda #3
    jsr store_and_load_prg_bank
    pla
    jmp ($7f01)

inc_enemy_death_ctr:
    brk
    hex 04 17
    ldy #4
    bne exec_expansion_sub

count_encounter:
    brk
    hex 04 17
    ldy #8
    jsr exec_expansion_sub
    jmp exp_load_last_bank

count_win:
    ldy #6
    jsr exec_expansion_sub
    jmp exp_load_last_bank

count_spell_use:
    ldy #12
    jsr exec_expansion_sub
    jmp $c6f0   ; show window

sort_inventory:
    jsr stash_and_add ; captures the item id, then adds it
    cpx #$04
    bne +
    rts
+   ldy #16
    bne exec_expansion_sub

torch_in_battle:
;     ldy #18
;     bne exec_expansion_sub
    cmp #$04            ; is this a torch?
    bne +++             ; no, go to next check
    lda #$01
    jsr $e04b           ; remove the item from inventory
    jsr $c7c5           ; show the "hurled a torch" message
    hex 29
    lda $e0
    cmp #$10            ; are we fighting a metal slime?
    bne ++              ; no, go to higher damage
-   jsr $c55b           ; run the rng cycle routine
    lda $95             ; load a random number
    and #$01            ; limit to 0-1
    bne +               ; did we hit it?
    jmp $e658           ; A miss!
+   jmp $e694           ; yes, go to damage routine
++  jsr $c55b           ; run the rng cycle routine
    lda $95             ; load a random number
    and #$03            ; limit to 0-3
    clc
    adc #$06            ; add 6
    jmp $e694           ; jump to damage routine
+++ cmp #$05            ; c9 04      ; Fairy Water
    bne +
    lda #$02
    jsr $e04b           ; remove the item from inventory
    jsr $c7c5           ; show the "sprinked fairy water" message
    hex 2a
    lda $e0
    cmp #$10            ; metal slime
    beq - 
    jmp $e744
+   jmp $e6fd           ; 4c fd e6

threes_company_check:
    lda $df   ; Load the status bits
    and #$01  ; Are we carrying Gwaelin?
    beq +     ; No, back to original code
    jsr $c7cb ; Show dialogue
    .db $a1   ; I have some great ideas
    jmp $ccb8 ; Jump to the ending credits

+   jsr $c7cb ; Show dialoge
    .db $a1   ; Now take a long rest
    rts

store_princess_item:
    sta $0e    ; Store the item Gwaelin took
    jmp $e04b  ; Continue on
cursed_princess_check:
    pha        ; Store register
    lda $0e    ; Load the item Gwaelin took
    cmp #$09   ; It is a cursed belt?
    bne +      ; No, keep playing
    jsr $c7cb  ; Yes, Display dialogue
    .db $a0    ; What a lovely corset
    jsr $dffa  ; Play the curse music
    jmp $ccb8  ; Jump to the ending
+   pla        ; Restore register and continue
    jmp $d433

scared_slimes:
    cmp $0100 ; Replace the code from $efba
    bcs +     ; Return, everything is fine
    lda $e0   ; Load the enemy type
    cmp #$10  ; Is it a metal slime?
    beq +
    clc       ; It's not, enemy doesn't run
+   rts

init_save_ram:
    sta $62e8,x
    sta $662c,x
    sta $672c,x
    rts

display_deaths:
    lda $64df
    bne +
    jmp $a8ba
+   lda #05
    sta $64e2
    lda $6630
    sta $1a
    lda $6631
    sta $1b
    lda #00
    sta $1c
    jsr $a753
    jmp $a764

count_frame:
    ldx MAP_INDEX  ; Start the timer once the map is no longer zero
    bne +
    lda $662c      ; continue counting if the timer is greater than zero.
    ora $662d
    ora $662e
    beq ++
+   ldx $662c      ; increment the timer
    inx
    stx $662c
    bne ++
    ldx $662d
    inx
    stx $662d
    bne ++
    inc $662e
++  jmp $fdf4

snapshot_timer:        ; freezes the final stats for the ending screen
    ldx #2
-   lda $662c,x
    sta $6f00,x
    dex
    bpl -
    jmp capture_win_level ; was "jmp do_dialog_hi", which that tail-calls in
                        ; turn. Appended rather than inlined here: this routine
                        ; sits above modify_run_rate, so growing it would move
                        ; modify_run_rate down the bank.

modify_run_rate:
    and #$7f       ; limit the value in reg A to 0-127
    sta $3e        ; save to $3E
    jsr cycle_rng  ; generate a new random number
    lda RANDOM_H   ; load the random number
    and #$3f       ; limit to 0-63
    adc $3e        ; add to the previous number
    jmp $eec7


; *** Step counter ***
; Replaces the "lda $16 / cmp #$20" pair that begins each of the four
; directional movement handlers (Right/Left/Down/Up Synced). The four call
; sites are patched to "jsr step_counter" + nop, so this runs once per step,
; then performs the original two instructions and returns. JSR/RTS do not
; disturb flags, so the CMP result reaches the caller intact.
step_counter:
    inc STEP_COUNT
    bne +
    inc STEP_COUNT+1
+   lda $16             ; original code from the movement handler
    cmp #$20
    rts

; *** Spell learn timestamps ***
; Both recorders live in exp_bank_3; see the note there. These are the
; footholds in the only bank that is always mapped in.

record_spell_time:     ; A = spell index + 16, exactly as b3_dbf0 expects it.
                        ; A has to be preserved here rather than inside the
                        ; expansion routine: the bank restore ends with
                        ; "lda $7004", so it destroys the accumulator on the way
                        ; back. Tail-calls the routine whose jsr we replaced.
    pha
    ldy #22
    jsr exec_expansion_sub
    pla
    jmp b3_dbf0

snapshot_spell_time:   ; entered by JMP from $3fe8, so it never returns here -
                        ; it carries on into the level-up it interrupted.
    ldy #24
    jsr exec_expansion_sub
    jmp $f050


; *** Ending stats, tail ends ***

capture_win_level:      ; tail of snapshot_timer. $c7 is the level the game was
                        ; won at, frozen at the same moment as the play time.
                        ; Not read when the stats screen draws: by the time the
                        ; credits start $c7 has been clobbered and reads back as
                        ; $ff. The high byte is cleared so INSTR_SHOW_NUMBER
                        ; reads a clean 16-bit value.
    lda $c7
    sta WIN_LEVEL
    lda #0
    sta WIN_LEVEL+1
    jmp do_dialog_hi
; *** Tablet Cave Torch ***
; Lights Erdrick's Cave and nothing else. Permanent Torch cannot simply be
; narrowed, because it does not light caves directly: the map-load block sets
; the radius only for maps < 15, so every real dungeon inherits whatever the
; overworld left behind. Gating on the map therefore means setting the radius
; on cave entry instead, and both halves of the effect have to be map-aware.
;
; ERDRICKS_CAVE is 28 and ERDRICKS_CAVE_2 is 29 - the last two map ids - so one
; "bcs" covers both floors without a table or a range check.
;
; The light must not leave with the player. Under Stair Shuffle a Tablet Cave
; staircase can lead straight into another dungeon, whose map load leaves the
; radius alone. Tablet Cave's light is radius 3 with the timer at 0, and a zero
; timer means no countdown at all, so it would light that whole dungeon exactly
; like a vanilla torch - which is also radius 3 with the timer at 0, so the
; game's own state cannot tell the two apart. TABLET_LIT records that the light
; is Tablet Cave's, and the next dungeon map load outside it switches it off.
; Radiant and a torch the player lit themselves are theirs, and carry over
; exactly as they would without this flag - see @left and tablet_torch_used.

tablet_torch_radius:   ; replaces the 13-byte map-load block at $2f12.
                       ; Radius 3 in Tablet Cave, 1 on the overworld and in
                       ; towns. Every other dungeon is left alone, as vanilla,
                       ; unless the player has just come out of Tablet Cave.
    lda $45            ; current map
    cmp #28
    bcs @lit
    cmp #$0f
    bcs @left          ; another dungeon
    lda #$00           ; overworld or town: the radius is reset just below, so
    sta TABLET_LIT     ; there is nothing left to take back
    lda #$01
    bne @set           ; always taken
@left:                 ; Tablet Cave's own light stays behind; Radiant does not.
                       ; A running timer means Radiant is still in effect, and
                       ; it carries over at its current size and fades as it
                       ; always would. Tablet Cave's light never runs the timer
                       ; - entry sets it to 0 and the hold only fires once it
                       ; has already reached 0 - so timer 0 with the flag set is
                       ; that light, and it switches off.
    lda TABLET_LIT
    beq @done          ; not Tablet Cave's light: leave it alone, as vanilla
    lda #$00
    sta TABLET_LIT
    lda $da
    bne @done          ; Radiant is running: carry it over untouched
    lda #$01
    sta $d0            ; back to an unlit dungeon
    rts
@lit:                  ; Raise the radius, never lower it. Radiant grows the
                       ; radius to 7 and fades it back down over time, and
                       ; vanilla skips this whole block for maps >= 15 so caves
                       ; inherit both the radius and the timer across stairs -
                       ; which is the only reason Permanent Torch works.
                       ; Writing unconditionally cut Radiant back to 3 on every
                       ; staircase in here.
    lda $d0
    cmp #$03
    bcs @done          ; already 3 or more - leave it, and leave $da alone
    lda #$03
    sta TABLET_LIT     ; 3 is nonzero: this light is Tablet Cave's
    sta $d0
    lda #$00           ; timer 0, not the 1 the shared set below would leave:
    sta $da            ; a nonzero timer is how @left recognises Radiant
    rts
@set:
    sta $d0            ; light radius
    lsr a
    sta $da            ; radiant timer
@done:
    rts

tablet_torch_hold:     ; replaces "lda $d0 / cmp #$01" at $ca5e, which only
                       ; runs once the radiant timer has counted down to zero.
                       ; Returns Z set when the radius must NOT decay: radius 3
                       ; inside Tablet Cave, or radius 1 anywhere, which is what
                       ; vanilla checked. This half has to be map-aware too.
                       ; Radiant grows the radius to 7 and then fades it by 2
                       ; per timer period, 7 -> 5 -> 3 -> 1, so it passes
                       ; through 3 on the way down in every cave - a blanket
                       ; hold at 3 would stop it there and make Radiant
                       ; permanent everywhere.
    lda $45
    cmp #28
    bcc @vanilla
    lda $d0
    cmp #$03
    bne @vanilla
    sta TABLET_LIT     ; holding at 3 where vanilla would have decayed, so
                       ; Tablet Cave is now the one supplying this light. STA
                       ; leaves Z set from the compare.
    rts
@vanilla:
    lda $d0
    cmp #$01
    rts

tablet_torch_used:     ; replaces "lda #$00 / sta $da" at $dd34, the moment the
                       ; Torch item lights up. The light is now the player's own
                       ; torch, which vanilla keeps for the rest of the dungeon,
                       ; so Tablet Cave no longer gets to take it back. The next
                       ; instruction reloads A, so nothing depends on what this
                       ; leaves behind.
    lda #$00
    sta $da            ; what the original two instructions did
    sta TABLET_LIT
    rts

; *** Expansion dispatch table ***
; Indexed by the Y that each stub loads, and read by exec_expansion_sub above.
; It lives here, at the end, rather than at $c288 where it started: it is the
; only part of this bank that grows, and down here it can.

exp_dispatch:
.word exp_start_dwr_credits    ;  0
.word exp_inc_counter          ;  2
.word exp_inc_enemy_death_ctr  ;  4
.word exp_count_win            ;  6
.word exp_count_encounter      ;  8
.word exp_inc_mon_counter      ; 10
.word exp_count_spell_use      ; 12
.word exp_load_last_bank       ; 14
.word exp_record_and_sort      ; 16 - records, then runs the sort
.word exp_grant_erdricks_sword ; 18
.word exp_grant_erdricks_armor ; 20
.word exp_record_spell_time    ; 22
.word exp_snapshot_spell_time  ; 24
.word exp_throne_exit          ; 26
.word exp_key_gained           ; 28
.word exp_autosave             ; 30
.word exp_autosave_continue    ; 32
; .word exp_torch_in_battle      ; 34

@dispatch_end:
.if @dispatch_end > $c4f5
    .error "the $c288 window has overrun $c4f5"
.endif

.org $c4f5

.org $c4f5
    ; potentially unused data
.org $c529

.org $c6c9
    ; potentially unused data
.org $c6f0

.org $c7ec
    ; potentially unused data

.org $c818             ; clear of the "BEGIN A NEW QUEST" window, which dwr.c
                       ; writes over $c7ec-$c814

; *** Oops All Treasure Guards ***
; The guard table, both lookups and the NPC settle loop live in expansion
; bank 3 - see exp_a7_lookup there. These are the footholds in the bank that is
; always mapped in. Each one saves Y, which the code it replaces never touched,
; switches to expansion bank 3 through a7_call, and carries on where the
; original did. The expansion routines answer in X, because the bank restore
; ends with "lda $7004" and so destroys A and the flags.

a7_spike_start:        ; replaces the check at $cd51, run after each step
    tya
    pha
    ldy #0             ; exp_a7_lookup: X = the enemy to fight, or $ff
    jsr a7_call
    pla
    tay
    cpx #$ff
    beq @done
    txa
    jmp $e4df          ; start_combat, A = enemy
@done:
    jmp $cda2          ; where the original check continues

a7_npc_freeze:         ; replaces "lda $8d / ora #$80 / sta $8d" at $e576, in
                       ; start_combat. It runs for every battle while the flag
                       ; is on, so it only settles when the map has NPCs: the
                       ; map loader sets $8d to $ff when there are none. Why it
                       ; is needed at all is at exp_a7_npc_settle.
    lda $8d
    cmp #$ff
    beq @freeze
    txa                ; start_combat's caller may not expect X or Y to change
    pha
    tya
    pha
    ldy #2             ; exp_a7_npc_settle
    jsr a7_call
    pla
    tay
    pla
    tax
@freeze:
    lda $8d            ; the three instructions this replaced, so A and the
    ora #$80           ; flags come back exactly as start_combat left them
    sta $8d
    rts

a7_spike_ran:          ; replaces the check at $e8d4, after running from a battle
    tya
    pha
    ldy #0             ; exp_a7_lookup: $ff unless an unbeaten guard is here
    jsr a7_call
    pla
    tay
    cpx #$ff
    beq @done
    jsr $c6bb          ; from here to the jmp is spike_rewrite's own code: put
    lda $dc            ; the player back on the tile they came from. It stays
    sta $3a            ; in this bank because $b097 is in the game's own
    sta $8e            ; switchable bank, which is mapped in only here.
    sta $90
    lda $dd
    sta $3b
    sta $8f
    sta $92
    lda #$00
    sta $91
    sta $93
    ldx #$04
-   asl $90
    rol $91
    asl $92
    rol $93
    dex
    bne -
    lda #$02
    sta $602f
    jmp $b097
@done:
    jmp $e940

a7_spike_won:          ; replaces the loop at $e96b, after winning a battle
    tya
    pha
    ldy #1             ; exp_a7_won: marks this tile's guard or encounter beaten
    jsr a7_call
    pla
    tay
    jmp $e98c          ; jsr count_win, then the rest of the victory code

a7_call:               ; Y = 0 lookup, 1 won, 2 NPC settle. The same bank switch
                       ; Progressive Equipment's a8_check does, and for the same
                       ; reason: a slot in the $c288 dispatch table would move
                       ; every routine after it. exp_a7_entry picks the routine
                       ; by Y, and each ends with exp_load_last_bank, which
                       ; switches back and returns to a7_call's caller.
    lda $6004          ; the bank in use, for exp_load_last_bank
    sta $7004
    lda #3
    jsr store_and_load_prg_bank
    jmp exp_a7_entry

; Progressive Equipment starts at $c960 in this same window.
.if $ > $c960
    .error "Oops All Treasure Guards has overrun $c960, where Progressive Equipment starts"
.endif

; *** Progressive Equipment (A8) ***
; Pinned to the end of this window so it stays clear of Oops All Treasure Guards,
; which fills it from $c818 up. The tier logic itself is in exp_bank_3.asm; this
; is only the glue that has to be in the fixed bank. Hooked by
; progressive_equipment() in dwr.c, and only when the flag is on.
.org $c960

; X = shop item index * 2 (0-16; 6 and 13 are Erdrick's Sword and Armor).
; Returns Y = worn tier - required tier, signed: negative = not allowed yet,
; 0 = wearing the tier just below, 1 = wearing that tier or better. X is kept.
; Does its own bank switch rather than take a slot in the $c288 dispatch table:
; a new slot would move every routine after the table, and upstream hooks into
; them are written before the checksum, so seeds without A8 would change.
; exp_progressive_check ends with exp_load_last_bank, which switches back and
; returns to our caller.
a8_check:
    lda $6004          ; the bank in use, for exp_load_last_bank
    sta $7004
    lda #3
    jsr store_and_load_prg_bank
    jmp exp_progressive_check

; X = item * 2. Puts the name of the tier below the item into {F7} and shows
; msg $103: "Thou must first equip the {F7}." Item 0 of each category (Bamboo
; Pole, Clothes, Small Shield) is never refused, so the tier below always
; exists, and it is never an Erdrick's item, so "the" always reads right.
a8_refusal:
    txa
    lsr a              ; item index, carry clear (X is even)
    adc #$1b-1         ; the tier below's name; names are item + $1b ($d576)
    jsr $dbf0          ; into {F7}
    jsr do_dialog_hi
    .db $03
    rts

; Weapon shop. Replaces "lda $bc / sec" at $d589, the start of the gold check,
; so the tier is checked before the gold. X = item * 2.
a8_shop_gate:
    jsr a8_check
    tya
    bmi @refuse
    lda $bc            ; the two instructions this hook replaced
    sec
    rts
@refuse:
    pla                ; drop the return address: the gold check is skipped
    pla
    jsr a8_refusal
    jmp $d664          ; "anything more?", as after "not enough money"

; Erdrick's Sword ($e29b) and Armor ($e2ee). Each replaces an "already have
; it?" compare, and returns Z set = already have it (the original empty path),
; Z clear = take it. If the tier below is not worn yet, the item is refused and
; the chest stays closed: $e355, which marks a chest opened, is never called.
a8_sword_gate:
    ldx #6*2
    bne a8_erdrick_gate    ; always taken
a8_armor_gate:
    ldx #13*2
a8_erdrick_gate:
    jsr a8_check
    tya
    bmi @refuse
    cpy #1             ; 1 = already wearing it
    rts
@refuse:
    pla                ; leave the TAKE command
    pla
    lda #0
    sta $0e            ; $ff = "this is a search spot"; $e355 would clear it
    jsr a8_refusal     ; "Thou must first equip the Flame Sword / Magic Armor."
    jmp $cfd9          ; end of command, as finish_text ($d242) does

.if $ > $c9b5
    .error "A8 has overrun the $c7ec-$c9b5 window"
.endif

.org $c9b5

.org $f232              ; unused vanilla data; dwr.c clears $f232-$f35b to $ff
                        ; in every ROM before bank_3_patch() writes this. Used
                        ; because the $c288 window is nearly full on main.

; *** Magic Key timestamp ***
; The logic is in exp_bank_3 (exp_throne_exit, exp_key_gained); these are the
; footholds. The rule: if the player is holding a key at the moment they first
; leave the throne room, that moment is the key's time. If not, the first key
; gained afterwards - from a chest, a search spot or a key shop - is.

throne_exit:            ; replaces the 12-byte block at $af1f in bank 0, inside
                        ; the map-load routine that every map change runs
                        ; (stairs, doors, Return, Wings). That block is the only
                        ; code in the game that sets $df bit 3, "has left the
                        ; throne room"; exp_throne_exit does it now. Nothing
                        ; after the hook reads A or the flags; X is kept by
                        ; the expansion routine and Y here.
    tya
    pha
    ldy #26
    jsr exec_expansion_sub
    pla
    tay
    rts

key_from_chest:         ; replaces "lda $bf / cmp #$06 / bne $e238" at $e22a,
                        ; in the TAKE code for a key. $e23a, just past the
                        ; original "inc $bf", is also reached by the herb path,
                        ; so the hook has to sit before the increment rather
                        ; than on it.
    lda $bf
    cmp #$06
    beq +               ; six keys: back to the "too many" path at $e230
    inc $bf
    pla                 ; drop the return address and carry on as the original
    pla                 ; did after its "inc $bf"
    tya                 ; Y = the chest's table index; kept, as the original
                        ; path never touched it
    pha
    ldy #28
    jsr exec_expansion_sub
    pla
    tay
    jmp $e23a
+   rts

key_from_shop:          ; replaces "sta $bd / inc $bf" at $d834, the key shop's
                        ; purchase. The "jsr $c6f0" after it reads an inline
                        ; byte through its return address, so the hook cannot
                        ; cover it and tail-call - it stops just short.
    sta $bd
    inc $bf
    tya
    pha
    ldy #28
    jsr exec_expansion_sub
    pla
    tay
    rts

; *** Autosave ***
; Hooked by autosave() in dwr.c, and only when the flag is on. The save itself
; is exp_autosave in exp_bank_3.

autosave_step:          ; takes step_counter's place in the four movement
                        ; handlers. Every 16th step, starting with the first,
                        ; saves the game before the step is taken: the main
                        ; thread is between frames there, and the tile's
                        ; effects have not run yet, so the hero is alive.
    lda STEP_COUNT
    and #$0f
    bne +
    ldy #30
    jsr exec_expansion_sub
+   jmp step_counter

autosave_continue:      ; replaces "jsr $fac1" (load the log in $6039) at $f8be,
                        ; the only one that starts play. The others check the
                        ; logs at power on or change the message speed, and must
                        ; keep seeing the log they asked for. The caller
                        ; ignores what this leaves in A.
    jsr $fac1
    lda $6039
    cmp #2
    bne +
    ldy #32
    jsr exec_expansion_sub
+   rts

; *** Move Rainbow Bridge ***
throne_bridge_tile:     ; replaces "sta $3c / cmp #$17" at $acef, where the tile
                        ; lookup has just worked out what is at ($42, $43) on
                        ; a map other than the overworld. Hooked by
                        ; throne_room_bridge() in dwr.c, which also puts water
                        ; where the bridge belongs. The game does the same for
                        ; its overworld bridge ($ac3b) and for the hidden stairs
                        ; behind the throne ($ad17). Called for every tile that
                        ; is drawn or walked on, so no bank switch here.
    sta $3c
    lda MAP_INDEX
    cmp #6              ; the throne room
    bne +
    lda $42
    cmp #27
    bne +
    lda $43
    cmp #12
    bne +
    lda $cf
    and #8              ; the Rainbow Drop has been used
    beq +
    lda #$0a            ; a bridge
    sta $3c
+   lda $3c
    cmp #$17
    rts

.if $ > $f35b
    .error "the $f232 window has overrun $f35b"
.endif

.org $f35b

