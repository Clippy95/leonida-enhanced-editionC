; No Yellow Tint row: the colour temperature and the tint the game hands to its picture shaders, each kept at a limit in hot, dry, clear
; or hazy weather, and the game's own in all other weather.
; Hot summer weather has up to 0.86 / 0.85 (yellow-green), the hottest 0.99 / 1.0. Sunny weather has 0.73 to 0.75 / 0.50, 0 / 0 would be
; blue-violet: so limits, 0.75 / 0.50. Under a dark sky they make the picture violet, however warm it is. So
;   s = 50 * (0.80 - temperature), at least 0, + sky;  limits 0.75 + s / 4 and 0.50 + s / 2
; From s = 1 on both limits are 1.0 or more, the most the game's weather has: its own values stay. That is
;   temperature up to 0.78: every overcast and dark sky without thunder, and the cool rains;
;   sky 1: rain (YT_RAIN, gpu_fx_density, is 1 in every weather with rain or drizzle, 0 in every dry one) or thunder (YT_THUNDER,
;   vfx_thunder_chance, is 0.5 or 1 in every dry thunder weather, 0 without thunder), rain + 2 * thunder, at most 1.
; The game holds the rain's 1 until a change of weather is over and drops it in one frame. So sky follows it slowly, 5 s from 0 to 1, by
; the game's clock in ms: the same at every frame rate, still while the game is paused. It takes the new value at once when the last look
; is over a second old (the row was off, a new game) and for 2 s after the time of day jumped (a load, sleep, the Time of Day row).
; Site 0x14C0E60 (01.002.001: 0x14EFCAB), `vmovss xmm0, [rip + YT_TEMP]`, 8 B -> jmp here + 3 nops. The cave does the work of the six
; instructions there (rax = the shaders' values, two of them written) and goes on behind them. ecx, edx, xmm0 and the flags are set anew
; there, r8 and xmm4 to xmm7 are not read before the next call (memcpy); nothing else is touched. The game's own values are only read.
; Idea of taking the two values: nofilter by keiranross.
; nasm -f bin -o yellow_tint.bin yellow_tint.asm
BITS 64
%define CAVE     0xE81B200
%define STATE    0xE81B3C0      ; zero when the own block is made
%define SKY      STATE          ; f32
%define LAST     STATE + 4      ; u32 the game's clock at the last look, ms
%define MINUTE   STATE + 8      ; u32 minute of the day then
%define JUMP     STATE + 12     ; u32 the clock at the last jump
org CAVE
%define R(a) rel $$ + ((a) - CAVE)

        vxorps  xmm5, xmm5, xmm5
        vmovss  xmm4, [R(YT_THUNDER)]
        vaddss  xmm4, xmm4, xmm4
        vaddss  xmm4, xmm4, [R(YT_RAIN)]
        vminss  xmm4, xmm4, [rel one]   ; no number: 1, the game's own values
        vmaxss  xmm4, xmm4, xmm5

        mov     r8d, [R(PR_CLOCK)]
        imul    ecx, [R(WF_CLOCK + 0x10)], 60
        add     ecx, [R(WF_CLOCK + 0x14)]
        mov     edx, ecx
        sub     edx, [R(MINUTE)]
        mov     [R(MINUTE)], ecx
        mov     ecx, r8d
        sub     ecx, [R(LAST)]
        mov     [R(LAST)], r8d
        cmp     ecx, 1000
        ja      .jump
        cmp     edx, 2
        jbe     .steady
.jump:  mov     [R(JUMP)], r8d
.steady:
        mov     edx, r8d
        sub     edx, [R(JUMP)]
        cmp     edx, 2000
        jb      .sky
        vcvtsi2ss xmm6, xmm5, ecx
        vmulss  xmm6, xmm6, [rel per_ms]
        vmovss  xmm5, [R(SKY)]
        vaddss  xmm7, xmm5, xmm6
        vsubss  xmm5, xmm5, xmm6
        vminss  xmm4, xmm7, xmm4
        vmaxss  xmm4, xmm5, xmm4
.sky:   vmovss  [R(SKY)], xmm4

        vmovss  xmm0, [rel temp_hot]
        vsubss  xmm0, xmm0, [R(YT_TEMP)]
        vmulss  xmm0, xmm0, [rel per_temp]
        vxorps  xmm5, xmm5, xmm5
        vmaxss  xmm0, xmm5, xmm0        ; no number stays none: then the game's own
        vaddss  xmm4, xmm4, xmm0
        vmulss  xmm0, xmm4, [rel temp_more]
        vaddss  xmm0, xmm0, [rel temp_max]
        vminss  xmm0, xmm0, [R(YT_TEMP)]
        mov     ecx, [R(YT_TEMP_AT)]
        vmovss  [rax + rcx*4], xmm0
        vmulss  xmm0, xmm4, [rel tint_max]
        vaddss  xmm0, xmm0, [rel tint_max]
        vminss  xmm0, xmm0, [R(YT_TINT)]
        mov     ecx, [R(YT_TINT_AT)]
        vmovss  [rax + rcx*4], xmm0
        jmp     $$ + (YT_BACK) - CAVE

one:       dd 1.0
per_ms:    dd 0.0002
temp_hot:  dd 0.80
per_temp:  dd 50.0
temp_max:  dd 0.75
temp_more: dd 0.25
tint_max:  dd 0.50              ; and what one s adds to it
