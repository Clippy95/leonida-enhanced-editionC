; Leonida's tabs in the game's Settings. The game's function that fills the list of tabs comes here before it adds its own eight, so ours
; are the first ones. A tab is an object of the game's own class, 0x40 B from its own allocator, put into the list by its own function:
; the list grows by itself. The headers (port/tabrows.py, TABS) are what is different from tab to tab.
; r13 = the list, +0x1C how many tabs are in it; [rbp - 0x58] -> which one is open.
; Site TAB_SITE `mov rax, [r13]; mov rdi, r13`, 7 B -> call here, which ends with these two.
; nasm -f bin -o tab_list.bin tab_list.asm
BITS 64
%define CAVE   0xE818850
%define TABS   0xE80F000          ; 0x30 B each: what the object has from +0x10 on, its page number at +0x18 there. Page 0 = the end
%define OPENED 0xE80F1C8          ; u32 how often the list was filled (vipatch.c tabs_tick)
%define ADDED  0xE80F1CC          ; u32 how many of our tabs went in the last time
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        push    rbx
        push    r12
        sub     rsp, 8
        inc     dword [R(OPENED)]
        and     dword [R(ADDED)], 0
        lea     rbx, [R(TABS)]
.tab:   cmp     dword [rbx + 0x18], 0
        je      .done
        mov     edi, 0x40
        call    $$ + (TAB_ALLOC - CAVE)
        test    rax, rax
        jz      .done
        mov     r12, rax
        and     qword [rax + 8], 0
        mov     rdi, rax
        call    $$ + (TAB_MAKE - CAVE)
        lea     rax, [R(TAB_CLASS)]
        mov     [r12], rax
        vmovups ymm0, [rbx]
        vmovups [r12 + 0x10], ymm0
        vmovups xmm0, [rbx + 0x20]
        vmovups [r12 + 0x30], xmm0
        mov     rax, [rbp - 0x58]
        mov     eax, [rax]
        cmp     eax, [r13 + 0x1C]
        sete    [r12 + 0x38]            ; this is the open one
        mov     rdi, r13
        mov     rsi, r12
        call    $$ + (TAB_ADD - CAVE)
        inc     dword [R(ADDED)]
        add     rbx, 0x30
        jmp     .tab
.done:  add     rsp, 8
        pop     r12
        pop     rbx
        mov     rax, [r13]
        mov     rdi, r13
        ret
