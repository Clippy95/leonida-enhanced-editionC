; FPS counter row (vipatch.c fps_counter.h): the numbers of the game's own hidden counter, and its way out of the picture.
; The game has the counter, its screen (persistent_assets/fps_counter) and its three texts, all behind one byte (FP_ON). The payload
; sets that byte. The numbers the game works out are wrong: it takes the start times of its last five frames for lengths.
; Site FP_SITE (`lea rax, [rip + ring]`, 7 B, in the counter's update) -> jmp here + nop nop. The update runs once per HUD update in
; the main thread and only gets there while FP_ON is 1. It has aligned rsp and pushed its registers; from the ways out on only rbx (the
; counter), rbp and r13 (the stack check) are still needed, so everything else is free here and calls are fine.
;   numbers  every half second, over all frames in it:
;              FPS  frames of the main loop / the time between their starts
;              CPU  1000 / the ms the main thread worked per frame: the game's own number, its waits for the render thread taken off
;              GPU  1000 / the ms between the two time stamps the GPU writes at the start and the end of a frame
;            CPU and GPU are the FPS each of them alone would allow. 0 = the game had no number.
;   FP_PRINT the game's own code from there on: three texts "%5.1f" from xmm0, [rbp-0x60] and [rbp-0x58], and the screen
;   off      WANT 0: the screen goes the way the game itself takes it down when its HUD closes, then the byte goes to 0
; Idea of the working counter: ps5-mvfg by Swordpdf (GPL-3.0), whose patch repairs FPS and CPU from the same ring.
; nasm -f bin -o fps_counter.bin fps_counter.asm
BITS 64
%define CAVE    0xE818A00
%define S       0xE818C80         ; struct fp_box, fps_counter.h
%define WANT    0x00              ; u32 1 = show, 0 = take it down
%define FRAME0  0x04              ; u32 frame number at the start of the half second
%define TIME0   0x08              ; u64 its start in ticks, 0 = none yet
%define CPU_SUM 0x10              ; f32 ms, then u32 how many
%define CPU_N   0x14
%define GPU_SUM 0x18
%define GPU_N   0x1C
%define FPS     0x20              ; f64, what is shown
%define CPU     0x28
%define GPU     0x30
%define SHOWN   0x38              ; u32 half seconds done
org CAVE
%define R(a) rel $$ + ((a) - CAVE)
%define T(a) $$ + (a) - CAVE

        lea     r12, [R(S)]
        vxorps  xmm4, xmm4, xmm4
        cmp     dword [r12 + WANT], 0
        je      .off
        cmp     qword [rbx + 8], 0      ; the screen is gone (the HUD was closed and opened again): the game makes it once only
        jne     .timer
        mov     byte [R(FP_ON + 2)], 0  ; "made" to 0: made again at the next update

.timer: mov     rcx, [R(FP_TIMER)]
        test    rcx, rcx
        jz      .print
        mov     rdx, [rcx + 0x220]      ; start of this frame, ticks
        mov     esi, [R(FP_FRAME)]
        vmovss  xmm1, [rcx + 0x18]      ; main thread, ms
        vucomiss xmm1, xmm4
        jbe     .gpu                    ; 0, negative or no number
        vaddss  xmm1, xmm1, [r12 + CPU_SUM]
        vmovss  [r12 + CPU_SUM], xmm1
        inc     dword [r12 + CPU_N]
.gpu:   mov     rax, [R(FP_GPU)]
        test    rax, rax
        jz      .time
        vmovss  xmm1, [rax + 0x38]      ; GPU, ms
        vucomiss xmm1, xmm4
        jbe     .time                   ; 0 = its time stamps are not there
        mov     eax, 0x447A0000         ; 1000.0: a time stamp from another frame
        vmovd   xmm2, eax
        vucomiss xmm1, xmm2
        ja      .time
        vaddss  xmm1, xmm1, [r12 + GPU_SUM]
        vmovss  [r12 + GPU_SUM], xmm1
        inc     dword [r12 + GPU_N]

.time:  mov     rax, rdx
        cmp     qword [r12 + TIME0], 0
        je      .start
        sub     rax, [r12 + TIME0]
        js      .start                  ; the clock began again: a new half second
        vcvtsi2sd xmm0, xmm4, rax
        vcvtss2sd xmm1, xmm4, [R(FP_TICK_MS)]
        vmulsd  xmm0, xmm0, xmm1        ; ms since the start
        mov     rax, 0x407F400000000000 ; 500.0
        vmovq   xmm1, rax
        vucomisd xmm0, xmm1
        jb      .print
        mov     rax, 0x409F400000000000 ; 2000.0: the counter was not updated for a while, that is no half second
        vmovq   xmm1, rax
        vucomisd xmm0, xmm1
        ja      .start
        mov     eax, esi
        sub     eax, [r12 + FRAME0]
        mov     rcx, 0x408F400000000000 ; 1000.0
        vmovq   xmm3, rcx
        call    .per
        vmovsd  [r12 + FPS], xmm2
        mov     eax, [r12 + CPU_N]
        vcvtss2sd xmm0, xmm4, [r12 + CPU_SUM]
        call    .per
        vmovsd  [r12 + CPU], xmm2
        mov     eax, [r12 + GPU_N]
        vcvtss2sd xmm0, xmm4, [r12 + GPU_SUM]
        call    .per
        vmovsd  [r12 + GPU], xmm2
        inc     dword [r12 + SHOWN]
.start: mov     [r12 + FRAME0], esi
        mov     [r12 + TIME0], rdx
        vmovups [r12 + CPU_SUM], xmm4

.print: vmovsd  xmm0, [r12 + CPU]
        vmovsd  [rbp - 0x60], xmm0
        vmovsd  xmm0, [r12 + GPU]
        vmovsd  [rbp - 0x58], xmm0
        vmovsd  xmm0, [r12 + FPS]
        jmp     T(FP_PRINT)

.per:   vxorps  xmm2, xmm2, xmm2        ; xmm2 = 1000 * eax / xmm0, 0 for none
        test    eax, eax
        jz      .none
        vcvtsi2sd xmm2, xmm4, rax
        vmulsd  xmm2, xmm2, xmm3
        vdivsd  xmm2, xmm2, xmm0
.none:  ret

; As the game's HUD does it when it closes: the screen out of its layer, the layer, the screen, the texts
.off:   mov     rax, [rbx + 8]
        test    rax, rax
        jz      .texts
        mov     r14, [rax + 8]
        mov     r15, [R(FP_LAYERS)]
        mov     ecx, [R(FP_TYPE)]
        lea     rsi, [rbp - 0x34]
        mov     [rsi], ecx
        mov     rax, [r14]
        mov     rdi, r14
        call    [rax + 0x28]            ; is it of the type a layer takes?
        xor     edx, edx
        test    al, al
        cmovne  rdx, r14
        mov     esi, [R(FP_LAYER)]
        mov     rdi, r15
        call    T(FP_DETACH)
        mov     rdi, r15
        lea     rsi, [R(FP_LAYER)]
        call    T(FP_DROP)
        mov     rdi, rbx
        xor     esi, esi
        call    T(FP_SCREEN)
.texts: lea     rdi, [rbx + 0x10]
        call    T(FP_UNBIND)
        vxorps  xmm4, xmm4, xmm4
        vmovups [r12 + TIME0], xmm4      ; the next time starts from nothing: times, sums, numbers
        vmovups [r12 + GPU_SUM], xmm4
        vmovups [r12 + CPU], xmm4
        mov     byte [R(FP_ON + 2)], 0
        mov     byte [R(FP_ON)], 0      ; last: from now on nothing comes here
        jmp     T(FP_EXIT)
