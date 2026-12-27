; First Person Sights row (vipatch.c sights.h): in first person the next L2 aims down the sights again when the last R3 said so.
; The game works out anew in every frame how the player aims (+0xC58 of his aim object): 2 = without the sights, 3 = with iron sights,
; 4 = with a scope. It starts from the weapon's own way and turns that round while the R3 prompt is done. The prompt goes with L2, so the
; next aim starts without the sights. Here, before the game looks at the prompt, the way it starts from becomes 3 when that is wanted.
; All that follows stays the game's: R3 turns 3 into 2, as it does for a weapon that starts with its sights.
; Site SI_SITE `mov rax, [SI_PROMPTS]`, 7 B -> jmp here; the last lines do that load and go back behind it. rbx = the aim object, r14 = the
; ped, r12b = 1 for iron sights. rax, rcx, rdx, rsi, rdi, r8 to r11 and the flags are free there, no other register changes.
; Nothing changes and nothing is remembered for another ped, a scope, a weapon that starts with its sights, in or at a vehicle and in third person.
; Who never presses R3 while he aims has WANT and UP 0, and the game's 2 stays.
;   DONE  the number of the prompt that is done in this frame (each prompt the game makes has its own), 0 = none
;   UP    the game starts from 3. How he aims = UP turned round while a prompt is done
;   WANT  how he aimed after the last R3: UP while no prompt is done, the other one while one is
; A prompt that is done now, when none was or an aim began, is always an R3. A prompt also ends without one: when L2 is let go, or soon after the next L2 if it was
; still there. So an end within KEEP of a change of L2, with no R3 since, changes UP and not WANT, any other end is an R3.
; nasm -f bin -o sights.bin sights.asm
BITS 64
%define CAVE   0xE81BA00
%define S      0xE81BC00          ; struct si_box, sights.h; zero when the own block is made
%define FRAME  0x00               ; u32 the last frame this ran in, 0 = none
%define WANT   0x04               ; u32 0 / 1
%define UP     0x08               ; u32 0 / 1
%define DONE   0x0C               ; u32
%define FRESH  0x10               ; u32 when this aim began or L2 changed, ms; after an R3 KEEP earlier
%define HELD   0x14               ; u32 L2 in the last frame, 0 or 1 << 24
%define AIMS   0x18               ; u32 aims
%define RAISED 0x1C               ; u32 of them with the sights from the start
%define PRESS  0x20               ; u32 times R3 changed how he aims
%define KEPT   0x24               ; u32 times a prompt ended without R3
%define KEEP   1000               ; ms
%define VIEW   0x2b95ea5e         ; the view's key in the camera registry (asm/fov_fp.asm)
%define VIEW_HASH 0x00572bd4
%define R3_ON  0xE6454F59         ; the two prompts the game looks for behind the site
%define R3_OFF 0x5EEE3E6A
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        cmp     r14, [R(PLAYER_PED)]
        jne     .game
        lea     r8, [R(S)]
        cmp     dword [rbx + 0xC58], 2
        jne     .leave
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

        xor     edx, edx                ; the prompt done in this frame, looked for as the game does it
        mov     rax, [R(SI_PROMPTS)]
        mov     ecx, [rax + 0xE94]
        mov     rax, [rax + 0xE98]
        test    ecx, ecx
        jz      .know
.next:  mov     rsi, [rax + rcx * 8 - 8]
        cmp     dword [rsi + 0x24], R3_ON
        je      .done
        cmp     dword [rsi + 0x24], R3_OFF
        jne     .else
        mov     edx, [rsi + 0x20]
.else:  dec     ecx
        jnz     .next
        jmp     .know
.done:  mov     edx, [rsi + 0x20]       ; with both done the game goes by this one

.know:  mov     r9d, [R(PR_CLOCK)]
        mov     ecx, [r8 + WANT]
        mov     eax, [R(FRAME_COUNT)]
        mov     esi, eax
        sub     esi, [r8 + FRAME]
        mov     [r8 + FRAME], eax
        cmp     esi, 3
        jbe     .goes_on
        inc     dword [r8 + AIMS]
        add     [r8 + RAISED], ecx
        mov     [r8 + FRESH], r9d
.goes_on:
        mov     eax, [rbx + 0xCB0]
        and     eax, 1 << 24            ; he holds L2
        cmp     eax, [r8 + HELD]
        je      .same
        mov     [r8 + HELD], eax
        mov     [r8 + FRESH], r9d
.same:  mov     eax, [r8 + DONE]
        cmp     edx, eax
        je      .go
        mov     [r8 + DONE], edx
        mov     edi, r9d
        sub     edi, [r8 + FRESH]
        sub     r9d, KEEP
        test    edx, edx
        jz      .end
        test    eax, eax
        jz      .on
        cmp     esi, 3
        jbe     .go                     ; one was and one is: the same to the game
.on:    mov     [r8 + UP], ecx
        xor     dword [r8 + WANT], 1
        jmp     .press
.end:   cmp     edi, KEEP
        jb      .kept
        mov     ecx, [r8 + UP]
        mov     [r8 + WANT], ecx
.press: mov     [r8 + FRESH], r9d
        inc     dword [r8 + PRESS]
        jmp     .go
.kept:  mov     [r8 + UP], ecx
        inc     dword [r8 + KEPT]
.go:    cmp     dword [r8 + UP], 0
        je      .game
        mov     dword [rbx + 0xC58], 3
        jmp     .game
