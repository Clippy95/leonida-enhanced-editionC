; 120 Hz with one change of the output. The game opens its screen twice: first only to ask what the TV can do, and closes it again,
; which puts the output back to 60 Hz, so the TV would go 60, 120, 60, 120. With 120 Hz on, that close is left out and the second
; opening gets the screen that is still open. Both places are the game's own calls (gHZ1), so this holds whatever another mod puts
; into the slot of sceVideoOutOpen in between. In every other case both do what the game wrote there.
; Entered by a call: rsp = 8 mod 16. Only the registers a call may change are changed.
BITS 64
%ifndef CAVE
%define CAVE HZ_KEEP
%endif
ORG CAVE
%define B(a) [rel $$ + ((a) - CAVE)]
%define STAT  HZ_S + 0x18         ; u32 1 = 120 Hz on (hzopen.asm)
%define HND   HZ_S + 0x24         ; u32 the screen opened last
%define NOPEN HZ_S + 0x28         ; u32 openings seen
%define KEPT  HZ_S + 0x2c         ; s32 the first screen, left open; -1 = handed out again
%define CLOSE HZ_GOT + 0x18       ; GOT slot: sceVideoOutClose

first_close:                 ; CAVE + 0, edi = the screen
    cmp dword B(STAT), 1
    jne .close
    cmp dword B(NOPEN), 1    ; only the first screen
    jne .close
    cmp edi, B(HND)
    jne .close
    mov B(KEPT), edi
    xor eax, eax
    ret
.close:
    jmp qword B(CLOSE)

second_open:
    mov eax, B(KEPT)
    test eax, eax
    jle .open
    mov dword B(KEPT), -1
    lock inc dword B(NOPEN)
    ret                      ; it is at 120 Hz already
.open:
    jmp qword B(HZ_GOT)
