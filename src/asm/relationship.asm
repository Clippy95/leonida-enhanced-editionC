; No Relationship Loss row (vipatch.c relationship.h): what would lower the relationship of Jason and Lucia changes nothing.
; Two natives add points to the value (RL_MGR's object +0x17C, 0 to 100): ADD_RELATIONSHIP_EVENT and ADD_RELATIONSHIP_MODIFIER. Here a
; negative number of points becomes 0 just before the game adds it. Everything behind it stays the game's: both limits of the story, the
; levels, the progress to the last one. What sets the value or the level for the story is not touched at all.
; The modifier "levelloss" goes through: with it a script puts the value to the start of the level below, value and level belong together.
; eax = the points, in the second one r13d = the event's name; the flags are free at both places, no other register changes.
; Sites RL_EVENT `mov ebx, [rcx + 0x17C]`, 6 B, and RL_MOD `mov ecx, [r12 + 0x188]`, 8 B -> jmp here, which does their work and goes on
; behind them. One entry at the start, one at +0x40.
; nasm -f bin -o relationship.bin relationship.asm
BITS 64
%define CAVE   0xE81B800
%define S      0xE81B880          ; struct rl_box, relationship.h; zero when the own block is made
%define EVENTS S + 0              ; u32 how often one of the two natives came here
%define HELD   S + 4              ; u32 losses that became 0
%define LAST   S + 8              ; s32 the last one of them
%define PASSED S + 12             ; u32 "levelloss" let through
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

event:  inc     dword [R(EVENTS)]
        test    eax, eax
        jns     .add
        mov     [R(LAST)], eax
        xor     eax, eax
        inc     dword [R(HELD)]
.add:   mov     ebx, [rcx + 0x17C]
        jmp     $$ + (RL_EVENT + 6 - CAVE)

        times   0x40 - ($ - $$) int3
mod:    inc     dword [R(EVENTS)]
        test    eax, eax
        jns     .add
        cmp     r13d, 0x97452F44        ; joaat("levelloss")
        je      .pass
        mov     [R(LAST)], eax
        xor     eax, eax
        inc     dword [R(HELD)]
        jmp     .add
.pass:  inc     dword [R(PASSED)]
.add:   mov     ecx, [r12 + 0x188]
        jmp     $$ + (RL_MOD + 8 - CAVE)
