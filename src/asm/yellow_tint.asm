; No Yellow Tint row: the colour temperature and the tint the game hands to its picture shaders, each kept at a limit.
; Hazy summer weather puts them at up to 0.86 / 0.85 (yellow-green). Sunny weather has 0.73 to 0.75 / 0.50, 0 / 0 would be blue-violet: so
; a limit, not a fixed value. Everything below the limits stays as it is, and the game's slow change between two weathers stays smooth.
; Site 0x14C0E60 (01.002.001: 0x14EFCAB), `vmovss xmm0, [rip + YT_TEMP]`, 8 B -> jmp here + 3 nops. The cave does the work of the six
; instructions there (rax = the shaders' values, two of them written) and goes on behind them. ecx and xmm0 are loaded anew there; nothing else
; and no flag is touched. The game's own values are only read: it fades from them.
; Idea of taking the two values: nofilter by keiranross.
; nasm -f bin -o yellow_tint.bin yellow_tint.asm
BITS 64
%define CAVE     0xE818D00
%define TEMP_MAX 0x3F400000     ; 0.75
%define TINT_MAX 0x3F000000     ; 0.50
org CAVE
%define R(a) rel $$ + ((a) - CAVE)

        mov     ecx, TEMP_MAX
        vmovd   xmm0, ecx
        vminss  xmm0, xmm0, [R(YT_TEMP)]
        mov     ecx, [R(YT_TEMP_AT)]
        vmovss  [rax + rcx*4], xmm0
        mov     ecx, TINT_MAX
        vmovd   xmm0, ecx
        vminss  xmm0, xmm0, [R(YT_TINT)]
        mov     ecx, [R(YT_TINT_AT)]
        vmovss  [rax + rcx*4], xmm0
        jmp     $$ + (YT_BACK) - CAVE
