; Our pictures beside rows of ours in Settings (rowpic.h). The menu asks for such a picture by a dictionary and a name. Ours have names that no picture of
; the game has (row_field.asm gives them out), and three calls in the game lead through here, where the names are looked at: for every other
; name they go on as they were, with all their arguments (rax, r9 to r11 are free at all of them).
; nasm -f bin -o row_pic.bin row_pic.asm
BITS 64
%define CAVE    0xE825100
%define ROWS    0xE81A140          ; bagpic/bagpic.c struct state, item[ROWS]
%define NAMES   0x4C454F00         ; port/tabrows.py PICTURE_NAMES
IMAGE   equ 0x00
UI      equ 0x08
TEXTURE equ 0x10
HANDED  equ 0x1C
REFUSED equ 0x20
ON      equ 0x38                   ; rowpic.h: 0 = none, 1 = it is being made, 2 = it can be shown
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

; instead of two calls that find the size of a picture: rdi = two floats for it, rsi = the dictionary, edx = the name, rcx, r8 = two bytes: the dictionary is
; known, is loaded. Known and not loaded is what the menu waits for, and it asks again. Loaded without a size: there is no such picture.
size:   lea     r11, [rel .size]        ; the menu makes room for it
        jmp     short ask
.size:  dd      1024.0, 576.0           ; the game's own there are 1024 x 512, and the place they fill is 707 x 396 on a screen of 1920 (measured)
        times   0x18 - ($ - $$) int3
region: lea     r11, [rel .size]        ; the menu works out which part of it fills the place, in its own pixels
        jmp     short ask
.size:  dd      512.0, 288.0            ; ../row_pics.h RP_W, RP_H
ask:    mov     eax, edx
        sub     eax, NAMES
        cmp     eax, 8
        jae     $$ + (PIC_SIZE_WAS - CAVE)
        shl     eax, 6
        lea     r9, [R(ROWS)]
        mov     eax, [r9 + rax + ON]
        xor     r10d, r10d
        mov     byte [rcx], 1
        cmp     eax, 1
        setne   [r8]
        cmp     eax, 2
        cmovae  r10, [r11]
        mov     [rdi], r10
        ret
        times   0x70 - ($ - $$) int3
; instead of the call that finds a texture by dictionary and name and wraps it for the UI: rdi = the UI, esi = 1, rdx = the dictionary, ecx = the name,
; xmm0 = the part of it that is wanted. Ours goes to the same function as the game's (BP_WRAP), but belongs to no dictionary. Only while our image still
; holds it and somebody but the image does too (its count at +0x46), as in bagpic/stub.asm. Else no picture.
texture:
        mov     eax, ecx
        sub     eax, NAMES
        cmp     eax, 8
        jae     $$ + (PIC_TEXTURE_WAS - CAVE)
        shl     eax, 6
        lea     r10, [R(ROWS)]
        add     r10, rax
        cmp     dword [r10 + ON], 2
        jne     .none
        mov     rax, [r10 + IMAGE]
        test    rax, rax
        jz      .gone
        mov     rax, [rax + 0x10]
        test    rax, rax
        jz      .gone
        cmp     rax, [r10 + UI]
        jne     .gone
        mov     rax, [r10 + TEXTURE]
        test    rax, rax
        jz      .gone
        cmp     word [rax + 0x46], 2
        jb      .gone
        lock inc dword [r10 + HANDED]
        mov     ecx, esi
        vshufpd xmm1, xmm0, xmm0, 1
        mov     rsi, rax
        xor     edx, edx
        mov     r8d, 0x3FFFFF           ; no dictionary to hold on to
        xor     r9d, r9d
        jmp     $$ + (BP_WRAP - CAVE)
.gone:  lock inc dword [r10 + REFUSED]
.none:  xor     eax, eax
        ret
