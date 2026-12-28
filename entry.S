.intel_syntax noprefix
.code16
.section .header,"ax"
.global header, request
.extern dispatch, stacktop
header:
.long -1
.word 2
.word strategy, interrupt
.byte 1
.ascii "DOSCF  "
strategy:
mov cs:[packet],bx
mov cs:[packet+2],es
retf

interrupt:
pushf
pushad
push ds
push es
push fs
push gs
cli
mov cs:[oldstack],esp
mov cs:[oldstack+4],ss
mov ax,cs
mov ss,ax
mov esp,offset stacktop
mov es,ax
cld
lds si,cs:[packet]
xor cx,cx
mov cl,[si]
cmp cx,30
jbe 1f
mov cx,30
1:
push cx
mov di,offset request
rep movsb
push cs
pop ds
sti
.code16gcc
call dispatch
.code16
cli
pop cx
les di,[packet]
mov si,offset request
rep movsb
lss esp,[oldstack]
pop gs
pop fs
pop es
pop ds
popad
popf
retf
packet: .long 0
oldstack: .space 6
request: .space 30

# PCI BIOS: first Cirrus PD6729, I/O decoding enabled, BAR0.
.code16gcc
.global pci_command
pci_command: .word 0
.global pci_port
pci_port:
pushad
mov ax,0xb101
int 0x1a
jc absent
cmp edx,0x20494350
jne absent
mov ax,0xb102
mov cx,0x1100
mov dx,0x1013
xor si,si
int 0x1a
jc absent
mov ax,0xb109
mov di,4
int 0x1a
jc absent
test cl,1
jz absent
mov [pci_command],cx
mov ax,0xb10a
mov di,0x10
int 0x1a
jc absent
test cl,1
jz absent
cmp ecx,0xffff
ja absent
and ecx,-4
jmp found
absent:
xor ecx,ecx
found:
mov [esp+28],ecx
popad
ret
.section .note.GNU-stack,"",@progbits
