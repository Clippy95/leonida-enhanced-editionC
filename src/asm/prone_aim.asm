; Prone row, second part (vipatch.c prone.h): aiming and shooting while he lies, with a pistol or a machine pistol.
; The game has the pose, the sweep and the clips for it. Three things of its own stand in the way, and each is a call that is led here:
;   LIFT   its stance function asks PA_ASK "may he stay down although he aims", hears no and makes him crouch
;   USE    its "may he use his weapon" asks the same thing, hears no and refuses while he lies
;   CLIPS  the question to the aim clips: the one for aiming with the sights is not made for the pose on his side
;   SWEEPS the question to the body poses: lying with a pistol is filed under shooting without aim only, on his side. The clips for aiming
;          are made for that pose. Shooting without aim is filed for the pistol only
; LIFT and USE make the call and turn a no into a yes for the player with a gun of that class, never in first person and never with a
; scope: there he crouches as the game wants it, as with everything else he can hold. LIFT only while he aims or shoots, and not when jump is
; pressed: the game does not stand him up while he aims, so its crouch is his way up.
; CLIPS and SWEEPS ask with the game's own keys first and with other ones when those find nothing, only for the player. Who he is (key 3) is
; not looked at: the game knows more names than the tables and goes from each to PLAYER by itself. rsi = {u32 room, u32 count, u32 keys[]},
; the caller's copy; it is as before when they return. 32 bytes of arguments lie behind the return address. The ped is in the caller's
; frame, at the same place in both versions.
; All of them are calls: every register but rax, rbx, rbp and r12 to r15 is free behind them, and the vector registers and flags too.
; In first person they ask with the game's keys only: with a pose he stayed down, aimed and shot without LIFT being asked, and once the view
; was under the ground (seen on the console). Without one he crouches, as in 3.2.0.
; What must stay as it is stays. PA_STANCE and PA_AIM change rax, rcx and rdi only and use no stack.
; Every other gun gets him up to a crouch when he aims or shoots, as the game wants it. Rifles have a pose and clips for lying too (seen on the
; console): they shoot, but his left hand stands in the air, the arm gets stretched to the left, and far to the right no shot comes.
; That these three things stand in the way was found by ProneRestored-VI (ItsReaperGirl, GPL-3.0); none of its code is here.
; nasm -f bin -o prone_aim.bin prone_aim.asm
BITS 64
DEFAULT REL
%define CAVE   0xE81D000
%define S      0xE81D300          ; struct pr_aim, prone.h; zero when the own block is made
%define LET    0x00               ; u32 frames in which LIFT let him aim
%define ASKED  0x04               ; u32 questions answered with other keys
%define EMPTY  0x08               ; u32 questions without an answer
%define WHY    0x0C               ; u32 why he was lifted or got no pose the last time: 1 first person, 2 scope, 3 nothing in his hands, else what he holds
%define OWN    0x10               ; u32 questions answered with the game's own keys
%define WHO    0x14               ; u32 key 3 of the last question
%define SHORT  0x74D02303         ; key 1, what he holds: pistols and machine pistols
%define SWAP   0x438ACF8C         ; he takes a weapon out or puts it away: which one is known when he is done
%define AIM    0xB01E2F36         ; key 2, what he does with it
%define SIGHTS 0x1F007C10
%define SHOOT  0x685AA5CD         ; shooting without aiming
%define PLAYER 0x6F0783F5         ; key 3, who
%define PRONE  0x5BEE0E55         ; key 6, the stance
%define NORMAL 0xE4DF46D5         ; keys 7 and 15, not injured
%define KEY(n) rsi + 8 + 4 * (n)
%define AIMS   0xC4               ; bits of the third byte of his state: he aims, he shoots
%define JUMP   0x25FDCB4E         ; the action that gets him up, in the game's list of actions done in this frame
%define VIEW   0x2b95ea5e         ; the view's key in the camera registry (asm/fov_fp.asm)
%define VIEW_HASH 0x00572bd4
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))

lift:   mov     esi, AIMS
        jmp     may
        align   16, int3
use:    xor     esi, esi
may:    push    rdi
        push    rsi
        sub     rsp, 8
        call    R(PA_ASK)
        add     rsp, 8
        pop     rsi
        pop     rdi
        test    al, al
        jnz     .ret
        mov     rax, [R(PLAYER_PED)]
        test    rax, rax
        jz      .no
        cmp     [rax + 0x9C], edi
        jne     .no
        mov     edx, edi
        call    R(PA_STANCE)
        test    rax, rax
        jz      .no
        cmp     dword [rax + 0x18], 2
        je      .lies
        cmp     dword [rax + 0x14], 2
        jne     .no
.lies:  mov     r8, [rax + 0x1EB0]      ; what his hands do with the weapon: +0xE0 is key 1
        mov     edi, edx
        call    R(PA_AIM)
        test    rax, rax
        jz      .no
        mov     rax, [rax + 0x1078]
        test    rax, rax
        jz      .no
        test    esi, esi
        jz      .way
        test    [rax + 0xCB2], sil
        jz      .no
        mov     rdi, [R(SI_PROMPTS)]
        mov     ecx, [rdi + 0xE94]
        mov     rdi, [rdi + 0xE98]
.jump:  dec     ecx
        js      .way
        mov     r9, [rdi + rcx * 8]
        cmp     dword [r9 + 0x24], JUMP
        jne     .jump
        jmp     .no
.way:   mov     ecx, 2
        cmp     dword [rax + 0xC58], 4
        je      .why
        call    first
        mov     ecx, 1
        je      .why
        mov     ecx, 3
        test    r8, r8
        jz      .why
        mov     ecx, [r8 + 0xE0]
        cmp     ecx, SWAP
        je      .yes
        cmp     ecx, SHORT
        jne     .why
.yes:   mov     eax, 1
        test    esi, esi
        jz      .ret
        inc     dword [R(S + LET)]
.ret:   ret
.why:   test    esi, esi
        jz      .no
        mov     [R(S + WHY)], ecx
.no:    xor     eax, eax
        ret

; ZF = 1: first person. Only rax and rcx change.
first:  mov     ecx, [R(FOV_REG_CNT)]
        mov     rax, [R(FOV_REG_TBL)]
        jecxz   .not
        test    rax, rax
        jz      .not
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
.not:   or      al, 1
        ret
.found: mov     rax, [rax + 0x18]
        test    rax, rax
        jz      .not
        cmp     dword [rax + 0x98], 2
        ret

        align   16, int3
sweeps: mov     rax, [rbp - 0x168]
        mov     edx, 1
        jmp     ask
        align   16, int3
again:  mov     rax, [rbp - 0x210]
        mov     edx, 1
        jmp     ask
        align   16, int3
clips:  mov     rax, [rbp - 0xC0]
        mov     rax, [rax + 8]
        xor     edx, edx
ask:    test    rax, rax
        jz      .game
        cmp     rax, [R(PLAYER_PED)]
        jne     .game
        cmp     dword [rsi + 4], 16
        jb      .game
        cmp     dword [KEY(6)], PRONE
        jne     .game
        cmp     dword [KEY(1)], SHORT
        jne     .game
        mov     eax, [KEY(2)]
        cmp     eax, AIM
        je      .ours
        cmp     eax, SIGHTS
        je      .ours
        cmp     eax, SHOOT
        je      .ours
.game:  jmp     R(PA_WALK)

.first: mov     dword [R(S + WHY)], 1
        jmp     R(PA_WALK)
.ours:  call    first
        je      .first
        mov     eax, [KEY(2)]
        push    rbx
        mov     rbx, rsi
        sub     rsp, 0x60
        mov     [rsp + 0x40], rdi
        mov     [rsp + 0x48], edx
        mov     r8d, [KEY(3)]
        mov     [R(S + WHO)], r8d
        test    edx, edx
        jnz     .own
        cmp     eax, SIGHTS
        je      .other                  ; the game's clip for that is not made for the pose on his side
.own:   vmovups ymm0, [rsp + 0x70]      ; the 32 bytes of arguments, once more for this call
        vmovups [rsp], ymm0
        call    R(PA_WALK)
        test    rax, rax
        jnz     .owns
.other: mov     rsi, rbx
        mov     rdi, [rsp + 0x40]
        vmovups ymm0, [rsp + 0x70]
        vmovups [rsp], ymm0
        vmovups ymm1, [KEY(0)]          ; keys 0 to 7 and 15 as they were
        vmovups [rsp + 0x20], ymm1
        mov     eax, [KEY(15)]
        mov     [rsp + 0x4C], eax
        mov     dword [KEY(3)], PLAYER
        mov     dword [KEY(7)], NORMAL
        mov     dword [KEY(15)], NORMAL
        mov     ecx, AIM
        mov     edx, SHOOT
        cmp     dword [rsp + 0x48], 0
        cmovne  ecx, edx
        mov     [KEY(2)], ecx
        call    R(PA_WALK)
        mov     rsi, rbx
        vmovups ymm1, [rsp + 0x20]
        vmovups [KEY(0)], ymm1
        mov     ecx, [rsp + 0x4C]
        mov     [KEY(15)], ecx
        test    rax, rax
        jz      .empty
        inc     dword [R(S + ASKED)]
.out:   add     rsp, 0x60
        pop     rbx
        ret
.owns:  inc     dword [R(S + OWN)]
        jmp     .out
.empty: inc     dword [R(S + EMPTY)]
        jmp     .out
