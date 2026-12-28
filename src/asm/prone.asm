; Prone row (vipatch.c prone.h): crouch pressed twice lies down, twice while lying stands up again. Crouch is whatever button the player's
; control scheme has it on (Circle, or L3 in Classic): the game's own action is looked at, in the list this function reads right behind the site.
; The game can still lie down: its stance function has the code, crawling and the animation are there, only nothing ever allows it.
; Site PR_SITE (`call PR_WAS` in that function, which runs once a frame for the player on foot) -> call here. This makes the call
; itself and keeps its al. After a call every register but rax, rbx, rbp and r12-r15 is free; bl is set anew right behind the call.
; r15d is his stance in this frame: 0 stands, 1 crouches, 2 lies, more = something else (the game's own, never touched).
; It leaves by its return address, all four ways on are places of the same function:
;   as it is   the game goes on as always, a single tap too
;   PR_LIE     past "not allowed" with bl 0: the game itself decides (standing still enough?) and lies him down
;   PR_STAND   the game's own "stand up" at the function's end
;   PR_END     the function's way out: for 700 ms after a double tap nothing here changes his stance, so what the game makes of
;              the second tap cannot undo it
; Lying and standing are only wishes: his animations take them up, and there the game asks once more whether he may (0xDFF140,
; 01.002.001: 0xA38420) before his stance changes, in this frame or the next.
; A double tap counts only when the first tap changed his stance: where he may not crouch nothing happens. The first tap runs before the
; game's own answer to it, so the stance kept is the one before the tap.
; Idea and the 400 / 700 ms: VIVR by thenayr (GPL-3.0), written anew.
; nasm -f bin -o prone.bin prone.asm
BITS 64
DEFAULT REL
%define CAVE   0xE81B000
%define S      0xE81B100          ; struct pr_box, prone.h; zero when the own block is made
%define DONE   0x00               ; u32 the crouch action in the last frame, 0 = not done; the game can leave one done for a second frame
%define FIRST  0x04               ; u32 time of the last tap, ms
%define FROM   0x08               ; u32 his stance at that tap + 1, 0 = none that counts
%define UNTIL  0x0C               ; u32 the end of the 700 ms
%define CALLS  0x10               ; u32 frames
%define DOWNS  0x14               ; u32 double taps to lie down
%define UPS    0x18               ; u32 double taps to get up
%define PAD    0x1C               ; u32 what was held on the pad at the last tap, for the log
%define CROUCH 0x4830A7C7         ; the action: its input is INPUT_DUCK in the game's playeractions
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))
%define GO(x) add qword [rsp], (x) - (PR_SITE + 5)

        sub     rsp, 8
        call    R(PR_WAS)
        add     rsp, 8
        lea     r8, [R(S)]
        inc     dword [r8 + CALLS]
        mov     esi, [R(PR_CLOCK)]
        mov     rdi, [R(SI_PROMPTS)]
        mov     ecx, [rdi + 0xE94]      ; the actions done in this frame
        mov     rdi, [rdi + 0xE98]
.look:  dec     ecx
        js      .looked
        mov     rdx, [rdi + rcx * 8]
        cmp     dword [rdx + 0x24], CROUCH
        jne     .look
.looked:inc     ecx                     ; 0 = crouch is none of them
        mov     edx, [r8 + DONE]
        mov     [r8 + DONE], ecx
        mov     edi, [r8 + UNTIL]
        sub     edi, esi
        dec     edi
        cmp     edi, 700
        jb      .end                    ; 1 to 700 ms left: no tap counts either, and after them the last one is too old
        test    ecx, ecx
        jz      .game
        test    edx, edx
        jnz     .game
        mov     ecx, [R(PAD0 + 0x30)]   ; a tap
        mov     [r8 + PAD], ecx
        lea     edx, [r15 + 1]
        mov     ecx, [r8 + FROM]
        mov     [r8 + FROM], edx
        mov     edi, esi
        sub     edi, [r8 + FIRST]
        mov     [r8 + FIRST], esi
        cmp     edi, 400
        ja      .game
        cmp     edx, 3
        jae     .game                   ; he must stand or crouch now
        cmp     ecx, edx
        je      .game                   ; the first tap did nothing
        dec     ecx
        cmp     ecx, 2
        ja      .game                   ; there was none, or he did something else then
        lea     edi, [rsi + 700]
        mov     [r8 + UNTIL], edi
        je      .up
        inc     dword [r8 + DOWNS]
        mov     bl, 0
        GO(PR_LIE)
.game:  ret
.up:    inc     dword [r8 + UPS]
        dec     edx
        jz      .end                    ; he stands already
        GO(PR_STAND)
        ret
.end:   GO(PR_END)
        ret
