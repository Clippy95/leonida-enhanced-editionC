; Custom radio: the way from the game's GenerateFrame into ri.c and back. The payload puts a jump to ri_entry in place of
; that function's `sub rsp, 0x3C0` (radio_hook.h, 7 B: one whole instruction in one aligned word). The sound slot keeps the
; game's value, so another mod can take the slot: whoever is in it calls the game's function, and so ours.
BITS 64
extern ri_gen, GENF_BODY
global ri_entry, GENF
section .text
; rdi = wave player. The game's first instructions have run: rbp and five registers are saved, rsp is on a multiple of 32.
ri_entry:
    call ri_gen
    lea rsp, [rbp-0x28]             ; the game's own way out, al = ri_gen's answer
    pop rbx
    pop r12
    pop r13
    pop r14
    pop r15
    pop rbp
    ret
; the game's function without our jump: the instructions up to and with the one our jump replaces, then its own code
GENF:
    push rbp
    mov rbp, rsp
    push r15
    push r14
    push r13
    push r12
    push rbx
    and rsp, -32
    sub rsp, 0x3C0
    jmp GENF_BODY
