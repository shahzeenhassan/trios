; TriOS boot loader. Boots from USB/hard disk (sector 0) and from CD (El Torito, no emulation).
; mkiso.py patches the four "where is it" fields at offset 516.
bits 16
org 0x7C00
MAGIC equ 0x534F4954
BI    equ 0x5000            ; boot info handed to the kernel
start:
    cli
    xor ax,ax
    mov ds,ax
    mov es,ax
    mov ss,ax
    mov sp,0x7C00
    sti
    cld
    jmp 0:.n
.n: mov [drive],dl
    cmp dword [0x7E00],MAGIC ; CD BIOS already loaded everything
    je stage2
    mov si,dap
    mov ah,0x42
    int 0x13
    jc fail
    cmp dword [0x7E00],MAGIC
    je stage2
fail:
    mov si,msg
print:
    lodsb
    test al,al
    jz $
    mov ah,0x0E
    mov bx,7
    int 0x10
    jmp print
msg db "TriOS: could not read the disk. Attach trios.iso again and restart.",0
drive db 0
align 4
dap: db 16,0
.cnt dw 15
.off dw 0x7E00
.seg dw 0
.lba dq 1
times 446-($-$$) db 0
    db 0x80,0,2,0,0x17,0xFF,0xFF,0xFF
    dd 1, 0xFFFF
times 510-($-$$) db 0
    dw 0xAA55
; ---------------------------------------------------------------- sector 1
    dd MAGIC
k_lba dd 0                  ; 2048-byte blocks
k_len dd 0                  ; blocks
a_lba dd 0
a_len dd 0
secshift db 2               ; 512-byte sectors per 2048 block = 1<<shift
align 4
gdt: dq 0
    dq 0x00CF9A000000FFFF   ; 08 code32
    dq 0x00CF92000000FFFF   ; 10 data
    dq 0x00AF9A000000FFFF   ; 18 code64
gdtr: dw 31
    dd gdt
params: times 32 db 0

unreal:                     ; give ds/es 4 GB limits
    cli
    lgdt [gdtr]
    mov eax,cr0
    or al,1
    mov cr0,eax
    jmp short $+2
    mov bx,0x10
    mov ds,bx
    mov es,bx
    and al,0xFE
    mov cr0,eax
    jmp short $+2
    xor bx,bx
    mov ds,bx
    mov es,bx
    ret

; eax = block, ecx = blocks, edi = destination
load:
    test ecx,ecx
    jz .done
    pushad
    cmp ecx,16
    jbe .c
    mov ecx,16
.c: mov [chunk],ecx
    push ecx
    mov cl,[secshift]
    shl eax,cl
    mov [dap.lba],eax
    pop eax
    shl eax,cl
    mov [dap.cnt],ax
    mov word [dap.off],0
    mov word [dap.seg],0x1000
    mov si,dap
    mov dl,[drive]
    mov ah,0x42
    int 0x13
    jnc .ok
    popad                       ; reset the drive and try again, up to 5 times
    dec byte [tries]
    jz fail
    pushad
    xor ah,ah
    mov dl,[drive]
    int 0x13
    popad
    jmp load
.ok:mov byte [tries],5
    popad
    pushad
    push edi
    call unreal
    pop edi
    mov esi,0x10000
    mov ecx,[chunk]
    shl ecx,9
    a32 rep movsd
    sti
    popad
    mov edx,[chunk]
    add eax,edx
    sub ecx,edx
    shl edx,11
    add edi,edx
    jmp load
.done: ret
chunk dd 0
tries db 5
best  dw 0                  ; best video mode so far: number and score
score dw 0
%ifdef B32
m_cpu db "This processor is too old for TriOS (it needs SSE2).",0
%else
m_cpu db "TriOS needs a 64-bit PC, but this one is set to 32-bit.",13,10,10
      db "VirtualBox: Settings > General > Version: Other/Unknown (64-bit).",13,10
      db "If no 64-bit choice is listed, use the 32-bit version: trios-32.iso.",0
%endif
m_mem db "TriOS needs more memory: at least 128 MB, 512 MB is better.",13,10,10
      db "VirtualBox: Settings > System > Base Memory.",0
m_vid db "TriOS found no usable screen mode (800x600 or larger, 24 or 32-bit colour).",13,10,10
      db "VirtualBox: Settings > Display > Video Memory: 16 MB or more.",0
modeinfo:                   ; cx = mode; information at 0x6200; ZF set when usable
    push es
    xor ax,ax
    mov es,ax
    mov di,0x6200
    mov ax,0x4F01
    int 0x10
    pop es
    cmp ax,0x4F
    ret
nomem:mov si,m_mem
      jmp print
nocpu:mov si,m_cpu
      jmp print
novid:mov si,m_vid
      jmp print

stage2:
    mov word [params],30
    mov si,params
    mov dl,[drive]
    mov ah,0x48
    int 0x13
    jc .s
    cmp word [params+0x18],2048
    jne .s
    mov byte [secshift],0
.s: mov ax,0x2401
    int 0x15
    in al,0x92
    or al,2
    and al,0xFE
    out 0x92,al
%ifdef B32
    mov eax,1               ; needs large pages, FXSAVE and SSE2 (any PC since about 2003)
    cpuid
    and edx,0x05000008
    cmp edx,0x05000008
    jne nocpu
%else
    ; long mode available?
    mov eax,0x80000000
    cpuid
    cmp eax,0x80000001
    jb nocpu
    mov eax,0x80000001
    cpuid
    test edx,1<<29
    jz nocpu
%endif
    ; memory map
    xor ebx,ebx
    xor bp,bp
    mov di,BI+0x40
.m: mov eax,0xE820
    mov edx,0x534D4150
    mov ecx,24
    int 0x15
    jc .md
    inc bp
    add di,24
    test ebx,ebx
    jz .md
    cmp bp,60
    jb .m
.md: movzx eax,bp
    mov [BI+28],eax
    mov di,BI+0x40-24       ; at least 104 MB of memory in one piece?
.mc:dec bp
    js nomem
    add di,24
    cmp dword [di+16],1
    jne .mc
    cmp dword [di+4],0
    jne .mc
    cmp dword [di],0x2000000
    ja .mc
    cmp dword [di+12],0
    jne .mok
    mov eax,[di]
    add eax,[di+8]
    jc .mok
    cmp eax,0x6800000
    jb .mc
.mok:
    mov eax,[k_lba]
    mov ecx,[k_len]
    mov edi,0x100000
    call load
    mov eax,[a_lba]
    mov ecx,[a_len]
    mov edi,0x2000000
    call load
    ; video: prefer 1024x768, else the widest usable mode with a linear framebuffer
    mov di,0x6000
    mov dword [di],'VBE2'
    mov ax,0x4F00
    int 0x10
    cmp ax,0x4F
    jne novid
    mov si,[0x600E]
    mov ax,[0x6010]
    mov fs,ax
.v: mov cx,[fs:si]
    add si,2
    cmp cx,0xFFFF
    je .pick
    push si
    push fs
    push cx
    call modeinfo
    pop cx
    pop fs
    pop si
    jne .v
    test byte [0x6200],0x80
    jz .v
    mov ax,[0x6212]
    cmp ax,800
    jb .v
    cmp ax,1920
    ja .v
    cmp word [0x6214],600
    jb .v
    cmp word [0x6214],1200
    ja .v
    cmp ax,1024
    jne .s1
    cmp word [0x6214],768
    jne .s1
    mov ax,4000
.s1:cmp byte [0x6219],32
    je .s2
    cmp byte [0x6219],24
    jne .v
    dec ax
.s2:cmp ax,[score]
    jbe .v
    mov [score],ax
    mov [best],cx
    jmp .v
.pick:
    mov cx,[best]
    test cx,cx
    jz novid
    call modeinfo
    jne novid
    mov bx,[best]
    or bx,0x4000
    mov ax,0x4F02
    int 0x10
    cmp ax,0x4F
    jne novid
    mov eax,[0x6228]
    mov [BI],eax
    movzx eax,word [0x6210]
    mov [BI+4],eax
    movzx eax,word [0x6212]
    mov [BI+8],eax
    movzx eax,word [0x6214]
    mov [BI+12],eax
    movzx eax,byte [0x6219]
    mov [BI+16],eax
    mov dword [BI+20],0x2000000
    mov eax,[a_len]
    shl eax,11
    mov [BI+24],eax
    cli
    lgdt [gdtr]
    mov eax,cr0
    or al,1
    mov cr0,eax
    jmp 8:pm
bits 32
pm: mov ax,0x10
    mov ds,ax
    mov es,ax
    mov ss,ax
    mov esp,0x7C00
%ifdef B32
    ; 4 MB pages: first 4 MB in place for this jump, and 768 MB of memory seen at 0x40000000
    mov edi,0x70000
    xor eax,eax
    mov ecx,1024
    rep stosd
    mov dword [0x70000],0x83
    mov edi,0x70000+256*4
    mov eax,0x83
    mov ecx,192
.p: mov [edi],eax
    add eax,0x400000
    add edi,4
    loop .p
    mov eax,cr4
    or eax,0x610            ; PSE, FXSR, SSE
    mov cr4,eax
    mov eax,0x70000
    mov cr3,eax
    mov eax,0x80000003      ; PG, MP, PE
    mov cr0,eax
    mov edi,0x40000000+BI
    mov eax,0x40100000
    jmp eax
%else
    ; identity-map 4 GB with 2 MB pages
    mov edi,0x70000
    xor eax,eax
    mov ecx,0x6000/4
    rep stosd
    mov dword [0x70000],0x71003
    mov dword [0x71000],0x72003
    mov dword [0x71008],0x73003
    mov dword [0x71010],0x74003
    mov dword [0x71018],0x75003
    mov edi,0x72000
    mov eax,0x83
    mov ecx,2048
.p: mov [edi],eax
    add eax,0x200000
    add edi,8
    loop .p
    mov eax,0x70000
    mov cr3,eax
    mov eax,cr4
    or eax,0x620            ; PAE, FXSR, SSE
    mov cr4,eax
    mov ecx,0xC0000080
    rdmsr
    or eax,0x901            ; LME, NXE, SCE
    wrmsr
    mov eax,0x80000001      ; PG, PE (write-protect off: the kernel fixes up app pages)
    or eax,2                ; MP
    mov cr0,eax
    jmp 0x18:lm
bits 64
lm: mov edi,BI
    mov eax,0x100000
    jmp rax
%endif
times 8192-($-$$) db 0
