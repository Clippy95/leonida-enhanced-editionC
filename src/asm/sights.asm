; First Person Sights row (vipatch.c sights.h): in first person the next L2 aims down the sights again when the last R3 said so.
; The game works out anew in every frame how the player aims (+0xC58 of his aim object): 2 = without the sights, 3 = with iron sights or a red dot,
; 4 = with a scope. It starts from the way he holds the gun now, and turns that round while the R3 prompt is done: for one or two frames.
; By then his hands follow, and from there the game starts from the new way by itself, until L2 is let go or R3 turns it round again.
; Here, before the game looks at the prompts, a start from 2 becomes 3 while the sights are wanted. His hands follow that too. Nothing else is
; changed, R3 stays the game's.
; Site SI_SITE `mov rax, [SI_PROMPTS]`, 7 B -> jmp here; the last lines do that load and go back behind it. rbx = the aim object, r14 = the
; ped, r12b = 1 for iron sights. rax, rcx, rdx, rsi, rdi, r8 to r11 and the flags are free there, no other register changes.
; Not for another ped, a scope, in or at a vehicle and in third person. Who never presses R3 while he aims has WANT 0: nothing is changed.
; The only sign that he turned it round is the prompt that gets done, never the way the game starts from: that also changes by itself.
;   WANT  the sights are wanted: how he aimed after the last R3
;   NEXT  R3 turned it round and is still held: what WANT becomes when it is let go, + 1. Not when a D-pad button came with it or Freecam was
;         switched: then the R3 was meant for that. Until then a start from 2 stays
;   FLIP  R3 while the 3 was still ours: it stays while the prompt is done, so that the game turns it to 2
; nasm -f bin -o sights.bin sights.asm
BITS 64
%define CAVE   0xE81BA00
%define S      0xE81BC00          ; struct si_box, sights.h; zero when the own block is made
%define FRAME  0x00               ; u32 the last frame this ran in, 0 = none
%define WANT   0x04               ; u32 0 / 1
%define FLIP   0x08               ; u32 0 / 1
%define DONE   0x0C               ; u32 0 / 1 the prompt, in the last frame
%define R3     0x10               ; u32 R3 in the last frame, 0 or 0x400
%define COMBO  0x14               ; u32 a D-pad button came while R3 was held
%define AIMS   0x18               ; u32 aims
%define RAISED 0x1C               ; u32 of them with the sights wanted
%define PRESS  0x20               ; u32 times R3 turned it round
%define LEFT   0x24               ; u32 of them not remembered: a button with R3
%define NEXT   0x28               ; u32 0, 1 or 2
%define SWITCH 0x2C               ; u32 how often Freecam had been switched at that R3
%define VIEW   0x2b95ea5e         ; the view's key in the camera registry (asm/fov_fp.asm)
%define VIEW_HASH 0x00572bd4
%define R3_ON  0xE6454F59         ; the two prompts the game looks for behind the site
%define R3_OFF 0x5EEE3E6A
%define B_R3   0x400              ; the pad's held buttons, PAD0 + 0x30
%define B_DPAD 0xF000
%define FC_NTOG FC_S + 0x68       ; asm/freecam.asm ST_NTOG
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        cmp     r14, [R(PLAYER_PED)]
        jne     .game
        lea     r8, [R(S)]
        mov     eax, [R(PAD0 + 0x30)]
        mov     r9d, [R(FC_NTOG)]
        mov     ecx, eax
        and     ecx, B_R3
        jz      .up
        cmp     [r8 + R3], ecx
        je      .held
        mov     dword [r8 + COMBO], 0
.held:  test    eax, B_DPAD
        jz      .up
        mov     dword [r8 + COMBO], 1
.up:    mov     [r8 + R3], ecx
        mov     eax, [r8 + NEXT]
        test    eax, eax
        jz      .his
        cmp     dword [r8 + COMBO], 0
        jne     .drop
        cmp     r9d, [r8 + SWITCH]
        jne     .drop
        test    ecx, ecx
        jnz     .his                    ; R3 still held
        dec     eax
        mov     [r8 + WANT], eax
        jmp     .clear
.drop:  inc     dword [r8 + LEFT]
.clear: mov     dword [r8 + NEXT], 0

.his:   mov     r10d, [rbx + 0xC58]
        sub     r10d, 2                 ; 0 = the game starts from 2, 1 = from 3
        cmp     r10d, 1
        ja      .leave
        test    r12b, 1
        jz      .leave
        mov     edi, [r14 + 0x9C]
        call    $$ + (SI_RIDE - CAVE)   ; his component 0x47, rax and rcx and rdi change
        test    rax, rax
        jz      .leave
        test    dword [rax + 0x10], 0x820
        jnz     .leave                  ; in a vehicle, or getting in

        mov     ecx, [R(FOV_REG_CNT)]
        mov     rax, [R(FOV_REG_TBL)]
        jecxz   .leave
        test    rax, rax
        jz      .leave
        dec     ecx
        and     ecx, VIEW_HASH
        imul    rcx, rcx, 0x110
        add     rax, rcx
        mov     ecx, 16
.view:  cmp     dword [rax + 0x10], VIEW
        je      .found
        add     rax, 0x10
        dec     ecx
        jnz     .view
.leave: mov     dword [r8 + FRAME], 0   ; the next time is a new aim
.game:  mov     rax, [R(SI_PROMPTS)]
        jmp     $$ + (SI_SITE + 7 - CAVE)
.found: mov     rax, [rax + 0x18]
        test    rax, rax
        jz      .leave
        cmp     dword [rax + 0x98], 2
        jne     .leave                  ; not first person

        xor     edx, edx                ; 1 = one of the two prompts is done in this frame
        mov     rax, [R(SI_PROMPTS)]
        mov     ecx, [rax + 0xE94]
        mov     rax, [rax + 0xE98]
        test    ecx, ecx
        jz      .know
.next:  mov     rsi, [rax + rcx * 8 - 8]
        cmp     dword [rsi + 0x24], R3_ON
        je      .done
        cmp     dword [rsi + 0x24], R3_OFF
        je      .done
        dec     ecx
        jnz     .next
        jmp     .know
.done:  mov     edx, 1

.know:  mov     edi, [r8 + DONE]
        mov     [r8 + DONE], edx
        mov     esi, [R(FRAME_COUNT)]
        mov     eax, esi
        sub     eax, [r8 + FRAME]
        mov     [r8 + FRAME], esi
        mov     ecx, [r8 + WANT]
        cmp     eax, 3
        jbe     .goes_on
        xor     edi, edi                ; a new aim
        inc     dword [r8 + AIMS]
        add     [r8 + RAISED], ecx
        cmp     [r8 + R3], edi
        jne     .goes_on
        mov     [r8 + COMBO], edi       ; of an R3 long let go
.goes_on:
        test    edx, edx
        jnz     .r3
        mov     [r8 + FLIP], edx
.r3:    cmp     edi, edx
        jae     .way                    ; not done, or done in the last frame too
        mov     eax, [r8 + NEXT]
        test    eax, eax
        jnz     .way                    ; the same R3 once more
        inc     dword [r8 + PRESS]
        mov     eax, 2                  ; he aimed without the sights: wanted
        test    r10d, r10d
        jnz     .off
        mov     [r8 + FLIP], ecx
        test    ecx, ecx
        jz      .on
.off:   dec     eax
.on:    mov     [r8 + NEXT], eax
        mov     [r8 + SWITCH], r9d
.way:   test    r10d, r10d
        jnz     .game
        cmp     dword [r8 + FLIP], 0
        jne     .three
        test    edx, edx
        jnz     .game
        cmp     dword [r8 + NEXT], 0
        jne     .game
        test    ecx, ecx
        jz      .game
.three: mov     dword [rbx + 0xC58], 3
        jmp     .game
