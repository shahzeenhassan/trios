; Kernel entry, interrupt/syscall frames, task switching and user callbacks.
bits 64
section .text.entry
global _start, isr_table, syscall_entry, call_user_raw, ret_user_raw, switch_to, task_tramp, gdt_load
extern kmain, trap, tss, ksp, __bss_start, __bss_end, bootstack_top, task_main
_start:
    mov r15,rdi
    mov rsp,bootstack_top
    mov rdi,__bss_start
    mov rcx,__bss_end
    sub rcx,rdi
    xor eax,eax
    rep stosb
    mov rsp,bootstack_top
    mov rdi,r15
    call kmain
    jmp $
section .text
gdt_load:                    ; rdi = gdtr
    lgdt [rdi]
    push 8
    lea rax,[rel .r]
    push rax
    retfq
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
    mov [rel urs],rsp
    mov rsp,[rel ksp]
    push 0x23
    push qword [rel urs]
    push r11
    push 0x2B
    push rcx
    push 0
    push 0x80
frame_in:
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    mov rbx,rsp
    sub rsp,512
    and rsp,-16
    fxsave [rsp]
    mov r12,rsp
    fninit
    ldmxcsr [rel mxdef]
    cld
    mov rdi,rbx
    mov rsi,r12
    call trap
frame_ret:                   ; rbx = Regs, r12 = fx area
    fxrstor [r12]
    mov rsp,rbx
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    add rsp,16
    iretq
call_user_raw:               ; (Regs*, fx*, u64 *save_sp)
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov [rdx],rsp
    mov [rel ksp],rsp
    mov [rel tss+4],rsp
    mov rbx,rdi
    mov r12,rsi
    jmp frame_ret
ret_user_raw:                ; (sp, value)
    mov rsp,rdi
    mov rax,rsi
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret
switch_to:                   ; (u64 *save, u64 new)
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov [rdi],rsp
    mov rsp,rsi
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret
task_tramp:
    and rsp,-16
    call task_main
    ud2
section .data
align 8
urs dq 0
mxdef dd 0x1F80
align 8
isr_table:
%assign i 0
%rep 48
    dq isr%+i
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
