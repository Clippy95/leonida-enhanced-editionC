; Weather and Time of Day rows (vipatch.c world_rows.h): the game's own weather thread carries out the payload's requests.
; Site 0x14CB4D5 (`je 0x14CBC68`, 6 B, in the per-frame weather update 0x14CA510) -> jmp here + nop. The update has
; pushed its registers and aligned rsp (its own calls follow), so calls are fine here; the site is reached only by the
; branch at 0x14CA54B, at the start of the function, where no xmm value is live yet.
;
; A change is the game's own timed one, which its scripts use: the season's schedule (or the pinned type) goes on underneath,
; the target type is laid over it by a share that the game works out in every frame (0x14BEC0F):
;     left -= frame time;  share = 1 - min(left / length, 1);  share 1 = the target becomes the pinned type
; With both numbers negative the same lines run backwards: the share falls from 1 to 0 and the end is never reached. So
; the weather goes back to whatever the schedule has by then, without a jump and without touching the schedule.
;   ask    {type, length, left, share}: starts a change or replaces our running one. Under the script command lock, and only
;          while the pin is still the one the payload saw and no scripted change runs. Backwards: the pin goes at once.
;   watch  every frame of our change: it is dropped as soon as a script pins, holds or overrides the weather, so a mission never
;          loses its own, and when it has gone all the way back. At the end of a forward one the pin is noted as ours.
;   time   the game's clock setter 0x5259190 (hour, 0, 0) under the clock lock.
; nasm -f bin -o weather_req.bin weather_req.asm
BITS 64
%define CAVE     0xE818400
%define TAKEN    WR_JE_TAKEN
%define BACK     WR_JE_NEXT
%define LOCK_    GAME_LOCK        ; the game's critical section stubs
%define UNLOCK_  GAME_UNLOCK
%define SETCLOCK WR_SETCLOCK      ; (hour, minute, second)
%define SCRIPTCS WR_SCRIPTCS
%define CLOCKCS  WR_CLOCKCS
%define NTYPES   WX_TYPES
%define TARGET   WF_TARGET        ; i32 type, -1 none
%define LENGTH   WF_TARGET+4      ; f32 ms, then f32 ms left
%define SHARE    WF_TARGET+12     ; f32
%define CMD      WR_CMD
%define FLAGS    WR_FLAGS         ; u16, 0x100 = the end pins the target
%define RELPEND  WR_RELPEND       ; u8, a script ended: the end of a change would start another one
%define HOLD     WF_HOLD
%define PIN      WF_PINNED
%define OVER     WR_OVER
%define S        0xE818600        ; struct wr_box, world_rows.h
%define S_WX     S+0x00           ; u32 1 = ask, 0 = done
%define S_TYPE   S+0x04
%define S_EXPECT S+0x08           ; the pin the payload saw
%define S_OWNED  S+0x0C           ; u32 type + 1 we pinned, 0 = none
%define S_TIME   S+0x10           ; u32 hour + 1, 0 = done
%define S_SETS   S+0x14
%define S_REFUSED S+0x18
%define S_CHANGE S+0x1C           ; u32 target type + 1 of our running change, 0 = none
%define S_LENGTH S+0x20           ; f32 its length: a target with another one is a script's
%define S_ASK    S+0x24           ; f32 length, left, share
org CAVE
%define R(a) rel $$ + ((a) - CAVE)
%define T(a) $$ + (a) - CAVE

        pushfq
        push    rax
        push    rcx
        push    rdx
        push    rsi
        push    rdi
        push    r8
        push    r9
        push    r10
        push    r11
        push    rbx
        push    r12
        xor     r12d, r12d
        mov     ebx, [R(S_WX)]
        mov     eax, ebx
        or      eax, [R(S_CHANGE)]
        jz      .time
        lea     rdi, [R(SCRIPTCS)]
        call    T(LOCK_)
        mov     edx, [R(S_CHANGE)]
        test    edx, edx
        jz      .ask
        mov     ecx, [R(S_LENGTH)]
        mov     eax, [R(TARGET)]
        inc     eax
        cmp     eax, edx
        jne     .over
        cmp     ecx, [R(LENGTH)]
        jne     .over
        mov     eax, [R(PIN)]
        inc     eax
        jz      .free
        cmp     eax, [R(S_OWNED)]
        jne     .drop
.free:  cmp     [R(HOLD)], r12d
        jne     .drop
        cmp     dword [R(OVER)], 0
        jge     .drop
        test    ecx, ecx
        jns     .on
        cmp     [R(SHARE)], r12d          ; backwards and nothing left of it
        je      .drop
.on:    mov     [R(CMD)], r12d
        mov     [R(RELPEND)], r12b
        jmp     .ask
.drop:  mov     dword [R(TARGET)], -1
        mov     [R(LENGTH)], r12
        mov     [R(SHARE)], r12d
        jmp     .none
.over:  test    ecx, ecx
        js      .none
        cmp     dword [R(TARGET)], -1
        jne     .none
        mov     eax, [R(PIN)]
        inc     eax
        cmp     eax, edx
        jne     .none
        mov     [R(S_OWNED)], edx
.none:  mov     [R(S_CHANGE)], r12d
.ask:   test    ebx, ebx
        jz      .unlock
        mov     eax, [R(PIN)]
        cmp     eax, [R(S_EXPECT)]
        jne     .refuse
        cmp     dword [R(TARGET)], -1
        je      .type
        cmp     [R(S_CHANGE)], r12d
        je      .refuse
.type:  mov     ebx, [R(S_TYPE)]
        cmp     ebx, [R(NTYPES)]
        jae     .refuse
        mov     [R(CMD)], r12d
        mov     [R(RELPEND)], r12b
        mov     word [R(FLAGS)], 0x100
        mov     [R(TARGET)], ebx
        mov     rax, [R(S_ASK)]
        mov     [R(LENGTH)], rax
        mov     [R(S_LENGTH)], eax
        mov     ecx, [R(S_ASK+8)]
        mov     [R(SHARE)], ecx
        inc     ebx
        mov     [R(S_CHANGE)], ebx
        inc     dword [R(S_SETS)]
        test    eax, eax
        jns     .done
        mov     dword [R(PIN)], -1
        mov     [R(S_OWNED)], r12d
        jmp     .done
.refuse:
        inc     dword [R(S_REFUSED)]
.done:  mov     [R(S_WX)], r12d
.unlock:
        lea     rdi, [R(SCRIPTCS)]
        call    T(UNLOCK_)
.time:  mov     ebx, [R(S_TIME)]
        test    ebx, ebx
        jz      .out
        mov     [R(S_TIME)], r12d
        dec     ebx
        lea     rdi, [R(CLOCKCS)]
        call    T(LOCK_)
        mov     edi, ebx
        xor     esi, esi
        xor     edx, edx
        call    T(SETCLOCK)
        lea     rdi, [R(CLOCKCS)]
        call    T(UNLOCK_)
.out:   pop     r12
        pop     rbx
        pop     r11
        pop     r10
        pop     r9
        pop     r8
        pop     rdi
        pop     rsi
        pop     rdx
        pop     rcx
        pop     rax
        popfq
        je      T(TAKEN)
        jmp     T(BACK)
