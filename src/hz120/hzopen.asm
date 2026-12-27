; Request 120 Hz on each screen open, with one change of the output.
; The game opens its screen twice: first only to ask what the TV can do, and closes it again, which would put the output back to
; 60 Hz. So that first close is left out (close_entry, called there instead of sceVideoOutClose), and the next open gets the
; screen that is still open. Only when 120 Hz came on: otherwise everything goes the game's own way.
; IsOutputSupported / ConfigureOutput mode 15 from illusionyy / PS Patch System (Apache-2.0).
; Open-slot approach and flip-rate constants from HSgod.
; Entered via the PLT `jmp [GOT]`: rsp = 8 mod 16, the game's arguments untouched.
BITS 64
%ifndef CAVE
%define CAVE HZ_CAVE
%endif
ORG CAVE
%define B(a) [rel $$ + ((a) - CAVE)]
%define REAL HZ_S                 ; u64 real sceVideoOutOpen
%define ISP  HZ_S + 0x08          ; u64 sceVideoOutIsOutputSupported
%define CFG  HZ_S + 0x10          ; u64 sceVideoOutConfigureOutput
%define STAT HZ_S + 0x18          ; u32 0 pending, 1 = 120 Hz on, 2 = not supported / failed
%define R1   HZ_S + 0x1c          ; u32 IsOutputSupported result
%define R2   HZ_S + 0x20          ; u32 ConfigureOutput result
%define HND  HZ_S + 0x24          ; u32 handle returned by Open
%define NOPEN HZ_S + 0x28         ; u32 sceVideoOutOpen calls seen
%define KEPT HZ_S + 0x2c          ; s32 the first screen, left open: its handle; -1 = handed out again
%define CLOSE HZ_GOT + 0x18       ; GOT slot: sceVideoOutClose

open_entry:                  ; CAVE + 0
    push rbx                 ; rsp = 0 mod 16
    mov ebx, B(KEPT)
    test ebx, ebx
    jle .open
    test esi, esi            ; the main screen again
    jnz .open
    mov dword B(KEPT), -1
    lock inc dword B(NOPEN)
    jmp .ret                 ; it is at 120 Hz already
.open:
    call qword B(REAL)       ; the real sceVideoOutOpen with the game's arguments
    mov ebx, eax
    mov B(HND), eax
    lock inc dword B(NOPEN)
    test eax, eax
    js .ret                  ; Open failed: leave it alone
                             ; v5: every screen open asks for 120 Hz (like HSgod's wrapper), no late call needed
    mov rax, B(ISP)
    test rax, rax
    jz .fail
    mov edi, ebx
    mov esi, 15
    xor edx, edx
    xor ecx, ecx
    xor r8d, r8d
    call rax
    mov B(R1), eax
    test eax, eax
    jle .fail
    mov rax, B(CFG)
    test rax, rax
    jz .fail
    mov edi, ebx
    mov esi, 15
    xor edx, edx
    xor ecx, ecx
    xor r8d, r8d
    call rax
    mov B(R2), eax
    test eax, eax
    jnz .fail
    mov dword B(STAT), 1
    jmp .ret
.fail:
    cmp dword B(STAT), 0
    jne .ret                 ; an earlier open already got 120 Hz: keep that result
    mov dword B(STAT), 2
.ret:
    mov eax, ebx
    pop rbx
    ret

close_entry:
    cmp dword B(STAT), 1
    jne .close
    cmp dword B(NOPEN), 1    ; later closes are real ones
    jne .close
    cmp edi, B(HND)
    jne .close
    mov B(KEPT), edi
    xor eax, eax
    ret
.close:
    jmp qword B(CLOSE)
