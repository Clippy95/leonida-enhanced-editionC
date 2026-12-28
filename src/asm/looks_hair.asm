; Jason's Look and Lucia's Look rows (faces.h): the other person's own hair, beard and hair colour, for the two players only.
; A cut is a piece number that many people wear, so its record cannot be changed as a face's can. Here one thing is changed for one body: when
; the game dresses somebody it makes one result for each piece, looks the piece's record up and copies four numbers of the drawing (model,
; picture, relief, material) into the result, each one only while it is still 0. The call of that lookup comes here first: for a piece of hair
; or beard of Jason or Lucia the four are put in before the game looks, and it keeps them.
; No piece number changes, not in the job either: the game takes the pieces for the next change of clothes from there, and scripts read them.
; The colour is one line in the job's list of colours (kind of piece, name of the colour), which is complete before the first result; brows,
; lashes and beard follow the hair's. Who somebody is: only Jason and Lucia have these head pieces. Jason has another one with one set of clothes;
; there he keeps his own face (faces.h) and so his own hair.
; Only a cut in its usual form is changed. "Hidden" stays hidden, and a form for under a hat or a mask stays the player's own.
; A cut also paints short hair on the skin, a picture named in its record: the other person's comes along, or the player's own shows where the other
; one is bald. The game asks for that entry and 14 others in one call (SKIN); the answer is changed behind it, also for a hidden cut.
; Two sites, both calls: LH_SITE `call LH_FIND`, 5 B, the first lookup for a new result. rdi, rsi = the lookup's arguments, rdx = the piece, r11 =
; the job, r15 = the result. LH_SKIN `call LH_ENTRIES`, 5 B: rdi = the list {u32 room, u32 count, {u32 key, u64 where the answer goes at +8}[]},
; on the caller's stack, rbx = the caller's frame with the job at +0 and the result at +0x10. All registers a call may change are free, and the flags.
; On the game's worker threads, several at a time: nothing is kept here, what is read changes in one write (SEL) or only while nobody can choose
; it (the slots).
; nasm -f bin -o looks_hair.bin looks_hair.asm
BITS 64
DEFAULT REL
%define CAVE   0xE81E000
%define S      0xE81E200          ; struct lh_box, looks_hair.h; zero when the own block is made
%define SEL    S                  ; u32 for Jason, u32 for Lucia: whose slot, 1 to SLOTS, 0 = the row is off
%define DONE   S + 0x08           ; u32 how many pieces got other numbers
%define SLOT   S + 0x10           ; the slots: u64 hair[4], u64 beard[4], u32 colour, u32 picture on the skin for the hair, for the beard, u32 0
%define SLOTS  16
%define SIZE   0x50
%define MANY   255                ; the most pieces the job's own steps can count
%define PIECES 0x114              ; in the job: u32 how many, u64 their list at +4: 24 B each, +0 number, +8 form, +0xC kind
%define COLOURS 0x2AC             ; u32 how many numbers, u64 their list at +4: a kind of piece and the colour's name in turn
%define FORM   0x3C               ; in a result
%define KIND   0x54
%define HAIR   0x864B03AE
%define BEARD  0x44D2709F
%define USUAL  0x44E21C90         ; the form of a cut without hat or mask
%define HIDDEN 0x612D31EA
%define PAINT  0x023E5A2F         ; the entry with the picture on the skin, the third in the list
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))

piece:  call    who
        test    r8, r8
        jz      .game
        mov     r9d, [r8 + 0x40]
        mov     ecx, [r11 + COLOURS]
        mov     r10, [r11 + COLOURS + 4]
        test    r9d, r9d
        jz      .kind
        test    r10, r10
        jz      .kind
        cmp     ecx, 2 * MANY
        ja      .kind
        and     ecx, -2
.line:  sub     ecx, 2
        js      .kind
        cmp     dword [r10 + rcx * 4], HAIR
        jne     .line
        mov     [r10 + rcx * 4 + 4], r9d
.kind:  cmp     dword [rdx + 8], USUAL
        jne     .game
        cmp     dword [rdx + 0xC], HAIR
        je      .put
        cmp     dword [rdx + 0xC], BEARD
        jne     .game
        add     r8, 0x20
.put:   mov     rax, [r8]
        mov     rcx, [r8 + 8]
        mov     r9, [r8 + 0x10]
        mov     r10, [r8 + 0x18]
        mov     [r15 + 0x10], rax
        mov     [r15 + 0x18], rcx
        mov     [r15 + 0x20], r9
        mov     [r15 + 0x28], r10
        lock inc dword [R(DONE)]
.game:  jmp     R(LH_FIND)

; r11 = the job -> r8 = the slot chosen for the one it dresses, 0 = the game's own way. Changes rax, rcx, r9
who:    mov     rax, [R(SEL)]
        test    rax, rax
        jz      .none
        mov     ecx, [r11 + PIECES]
        mov     r8, [r11 + PIECES + 4]
        lea     r9d, [rcx - 1]
        cmp     r9d, MANY
        jae     .none
        test    r8, r8
        jz      .none
.next:  mov     r9d, [r8]
        cmp     r9d, 0x1FFA54DC
        je      .jason
        cmp     r9d, 0x144E6EE3
        je      .lucia
        cmp     r9d, 0xA4EE28A8
        je      .lucia
        add     r8, 24
        dec     ecx
        jnz     .next
.none:  xor     r8d, r8d
        ret
.lucia: shr     rax, 32
.jason: dec     eax
        cmp     eax, SLOTS
        jae     .none
        imul    eax, eax, SIZE
        lea     r8, [R(SLOT)]
        add     r8, rax
        cmp     qword [r8], 0       ; nobody has written it
        je      .none
        ret

        times   0x120 - ($ - $$) int3
skin:   push    rdi
        call    R(LH_ENTRIES)
        pop     rdi
        mov     r11, [rbx]
        call    who
        test    r8, r8
        jz      .game
        cmp     dword [rdi + 0x28], PAINT
        jne     .game
        mov     rax, [rbx + 0x10]
        cmp     dword [rax + FORM], USUAL
        je      .kind
        cmp     dword [rax + FORM], HIDDEN
        jne     .game
.kind:  mov     ecx, [r8 + 0x44]
        cmp     dword [rax + KIND], HAIR
        je      .put
        mov     ecx, [r8 + 0x48]
        cmp     dword [rax + KIND], BEARD
        jne     .game
.put:   mov     rax, [rdi + 0x30]
        mov     [rax], ecx
.game:  ret
