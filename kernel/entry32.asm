; 32-bit kernel entry, interrupt/syscall frames, task switching and user callbacks (see entry.asm for 64-bit).
bits 32
section .text.entry
global _start, isr_table, syscall_entry, call_user_raw, ret_user_raw, switch_to, task_tramp, gdt_load
extern kmain, trap, tss, ksp, __bss_start, __bss_end, bootstack_top, task_main
_start:
    mov ebp,edi
    mov edi,__bss_start
    mov ecx,__bss_end
    sub ecx,edi
    xor eax,eax
    cld
    rep stosb
    mov esp,bootstack_top
    push ebp
    call kmain
    jmp $
section .text
gdt_load:
    mov eax,[esp+4]
    lgdt [eax]
    jmp 8:.r
.r: mov ax,0x10
    mov ds,ax
    mov es,ax
    mov ss,ax
    xor eax,eax
    mov fs,ax
    mov gs,ax
    mov ax,0x30
    ltr ax
    ret
%assign i 0
%rep 48
isr%+i:
%if !(i==8 || (i>=10 && i<=14) || i==17 || i==21 || i==29 || i==30)
    push 0
%endif
    push i
    jmp frame_in
%assign i i+1
%endrep
syscall_entry:
    push 0
    push 0x80
frame_in:
    pushad
    push ds
    push es
    push fs
    push gs
    mov ax,0x10
    mov ds,ax
    mov es,ax
    cld
    mov ebx,esp
    sub esp,512
    and esp,-16
    fxsave [esp]
    mov esi,esp
    fninit
    ldmxcsr [mxdef]
    sub esp,8
    push esi
    push ebx
    call trap
frame_ret:                   ; ebx = Regs, esi = fx area
    fxrstor [esi]
    mov esp,ebx
    pop gs
    pop fs
    pop es
    pop ds
    popad
    add esp,8
    iretd
call_user_raw:               ; (Regs*, fx*, u64 *save_sp)
    mov eax,[esp+4]
    mov ecx,[esp+8]
    mov edx,[esp+12]
    push ebx
    push ebp
    push esi
    push edi
    mov [edx],esp
    mov [ksp],esp
    mov [tss+4],esp
    mov ebx,eax
    mov esi,ecx
    jmp frame_ret
ret_user_raw:                ; (u64 sp, u64 value)
    mov eax,[esp+12]
    xor edx,edx
    mov esp,[esp+4]
    pop edi
    pop esi
    pop ebp
    pop ebx
    ret
switch_to:                   ; (u64 *save, u64 new)
    mov eax,[esp+4]
    mov ecx,[esp+8]
    push ebx
    push ebp
    push esi
    push edi
    mov [eax],esp
    mov esp,ecx
    pop edi
    pop esi
    pop ebp
    pop ebx
    ret
task_tramp:
    and esp,-16
    call task_main
    ud2
section .data
align 4
mxdef dd 0x1F80
isr_table:
%assign i 0
%rep 48
    dd isr%+i
%assign i i+1
%endrep
global roots_bin
section .rodata
align 4
roots_bin: incbin ROOTS
global framework_dex, framework_end
align 16
framework_dex: incbin "kernel/framework.dex"
framework_end: dd 0
section .note.GNU-stack noalloc noexec nowrite progbits
