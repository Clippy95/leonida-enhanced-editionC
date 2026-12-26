; No Yellow Tint row: the colour temperature and the tint the game hands to its picture shaders, each kept at a limit in hot, dry, clear
; or hazy weather, and the game's own in all other weather.
; Hot summer weather has up to 0.86 / 0.85 (yellow-green), the hottest 0.99 / 1.0. Sunny weather has 0.73 to 0.75 / 0.50, 0 / 0 would be
; blue-violet: so limits, 0.75 / 0.50. Under a dark sky they make the picture violet, however warm it is. So
;   s = 50 * (0.80 - temperature), at least 0, + rain + 2 * thunder;  limits 0.75 + s / 4 and 0.50 + s / 2
; From s = 1 on both limits are 1.0 or more, the most the game's weather has: its own values stay. That is
;   temperature up to 0.78: every overcast and dark sky without thunder, and the cool rains;
;   YT_RAIN (gpu_fx_density): 1 in every weather with rain or drizzle, 0 in every dry one;
;   YT_THUNDER (vfx_thunder_chance): 0.5 or 1 in every dry thunder weather, 0 without thunder.
; The game blends all four values with one weight while the weather changes, so the limits fade with it.
; Site 0x14C0E60 (01.002.001: 0x14EFCAB), `vmovss xmm0, [rip + YT_TEMP]`, 8 B -> jmp here + 3 nops. The cave does the work of the six
; instructions there (rax = the shaders' values, two of them written) and goes on behind them. ecx and xmm0 are loaded anew there, xmm4 and
; xmm5 are not read before the next call (memcpy); nothing else and no flag is touched. The game's own values are only read.
; Idea of taking the two values: nofilter by keiranross.
; nasm -f bin -o yellow_tint.bin yellow_tint.asm
BITS 64
%define CAVE     0xE818D00
org CAVE
%define R(a) rel $$ + ((a) - CAVE)

        vmovss  xmm4, [rel temp_hot]
        vsubss  xmm4, xmm4, [R(YT_TEMP)]
        vmulss  xmm4, xmm4, [rel per_temp]
        vxorps  xmm5, xmm5, xmm5
        vmaxss  xmm4, xmm5, xmm4          ; no number stays none: then the game's own
        vaddss  xmm4, xmm4, [R(YT_RAIN)]
        vaddss  xmm4, xmm4, [R(YT_THUNDER)]
        vaddss  xmm4, xmm4, [R(YT_THUNDER)]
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

temp_hot:  dd 0.80
per_temp:  dd 50.0
temp_max:  dd 0.75
temp_more: dd 0.25
tint_max:  dd 0.50              ; and what one s adds to it
