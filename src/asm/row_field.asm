; A row of ours with a picture beside its text (rowpic.h): what the game asks of its record. Its row object points to a class of its own
; (port/tabrows.py ROW_CLASSES), which has the same three functions as the other rows' but for these two: the picture field (PIC_FIELD holds
; its number) has an answer, the picture's name behind the class's functions. All else goes to the tab's own function.
; No answer while the row has no picture: the game then leaves the place for it out.
; nasm -f bin -o row_field.bin row_field.asm
BITS 64
%define CAVE    0xE825000
%define FIELD   0xE81894C          ; the tab's own: rdi = the record's object {class, record}, esi = the field's number -> rax = its place, 0 = none
%define ROWS    0xE81A140          ; bagpic/bagpic.c struct state, item[ROWS]
%define NAMES   0x4C454F00         ; port/tabrows.py PICTURE_NAMES
ASKED   equ 0x18
ON      equ 0x38
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

has:    call    field
        test    rax, rax
        setne   al
        ret
        times   0x10 - ($ - $$) int3
field:  cmp     esi, [R(PIC_FIELD)]
        jne     $$ + (FIELD - CAVE)
        mov     rax, [rdi]              ; the class
        mov     ecx, [rax + 0x18]       ; the name; its last digits are the picture's number
        sub     ecx, NAMES
        shl     ecx, 6
        lea     rdx, [R(ROWS)]
        add     rdx, rcx
        cmp     dword [rdx + ON], 0
        je      .none
        lock inc dword [rdx + ASKED]
        add     rax, 0x18
        ret
.none:  xor     eax, eax
        ret
