// SPDX-License-Identifier: MIT
#include "volume.h"
#include "exca.h"

extern u8 request[], stacktop[];
extern u32 pci_port(void);
extern u16 pci_command;
static u16 port, io, page, pci;
static u8 socket, sector[512], bpb[64];
static u16 bpb_offset;
static u32 start, count;

static u8 input(u16 p)
{
    u8 v;
    asm volatile("inb %w1,%0" : "=a"(v) : "d"(p));
    return v;
}
static void output(u16 p, u8 v)
{
    asm volatile("outb %0,%w1" :: "a"(v), "d"(p));
}
static u8 reg(u8 r)
{
    output(port, exca_index(port==pci,socket,r));
    return input(port+1);
}
static void set(u8 r, u8 v)
{
    output(port, exca_index(port==pci,socket,r));
    output(port+1,v);
}
static void pair(u8 r, u16 v)
{
    set(r,v);
    set(r+1,v>>8);
}
static void print(const char *s)
{
    while (*s) {
        u16 ch = 0xe00 | (u8)*s++;
        asm volatile("int $0x10" : "+a"(ch) : "b"(7) : "cc","memory");
    }
}
static void hex(u16 n)
{
    char buf[5];
    buf[4]=0;
    for (int i=3;i>=0;i--,n>>=4) buf[i]="0123456789ABCDEF"[n&15];
    print(buf);
}
static u8 key(void)
{
    u16 k=0;
    asm volatile("int $0x16" : "+a"(k) :: "cc","memory");
    return k;
}
static int number(const char *label, u16 *value)
{
    print(label);
    u16 v=0;
    int digits=0;
    for (;;) {
        u8 c=key();
        if (c==27) return 0;
        if (c==13 && digits) { *value=v; return 1; }
        if (c==8 && digits) {
            print("\b \b"); digits--; v>>=4; continue;
        }
        if (c>='a' && c<='f') c-=32;
        if (digits==4 || !((c>='0' && c<='9') || (c>='A' && c<='F'))) continue;
        char echo[]={c,0};
        print(echo);
        v=v*16+(c<='9'?c-'0':c-'A'+10);
        digits++;
    }
}
static u16 ticks(void)
{
    u16 t;
    asm volatile("pushw %%fs; movw %w1,%%fs; movw %%fs:0x6c,%0; popw %%fs"
                 : "=r"(t) : "r"((u16)0x40) : "memory");
    return t;
}
static void delay(u16 n)
{
    u16 t=ticks();
    while ((u16)(ticks()-t)<n) asm volatile("hlt");
}
static u8 attr(u16 addr)
{
    u8 data;
    asm volatile("pushw %%fs; movw %w1,%%fs; movb %%fs:(%2),%0; popw %%fs"
                 : "=q"(data) : "r"((u16)(page<<8)), "r"((u32)addr) : "memory");
    return data;
}
static void configure(u16 addr, u8 val)
{
    asm volatile("pushw %%fs; movw %w1,%%fs; movb %0,%%fs:(%2); popw %%fs"
                 :: "q"(val), "r"((u16)(page<<8)), "r"((u32)addr) : "memory");
}
static u8 cis(int i) { return attr(2*i); }
#include "cis.h"

static int present(void) { return (reg(1)&12)==12; }
static int ready(u8 mask, u8 want)
{
    u16 t=ticks();
    do {
        u8 s=input(io+7);
        if (!s || s==255 || (!(s&128) && (s&0x21))) return 0;
        if ((s&mask)==want) return 1;
    } while ((u16)(ticks()-t)<55);
    return 0;
}

// Single-sector LBA28 PIO. No write commands.
static int transfer(u32 lba, u8 cmd)
{
    if (!present() || lba>=0x10000000 || !ready(0x88,0)) return 0;
    output(io+6,0xe0|(lba>>24));
    for (int i=0;i<4;i++) input(io+7);
    if (!ready(0xc8,0x40)) return 0;
    output(io+2,1);
    output(io+3,lba);
    output(io+4,lba>>8);
    output(io+5,lba>>16);
    output(io+7,cmd);
    for (int i=0;i<4;i++) input(io+7);
    if (!ready(0x88,8)) return 0;
    u8 *dst=sector;
    u32 words=256;
    asm volatile("addr32 rep insw" : "+D"(dst), "+c"(words) : "d"(io) : "memory");
    return ready(0x88,0);
}
static int mount(void)
{
    if (!transfer(0,0xec) || !(sector[99]&2)) return 0;
    u32 capacity=dword(sector+120);
    if (capacity>0x10000000) capacity=0x10000000;
    if (!transfer(0,0x20)) return 0;
    start=0;
    count=volume_size(sector,capacity);
    if (!count) {
        u32 size;
        start=partition(sector,capacity,&size);
        if (!start || !transfer(start,0x20)) return 0;
        count=volume_size(sector,size);
        if (!count) return 0;
    }
    for (unsigned i=0;i<sizeof bpb;i++) bpb[i]=sector[11+i];
    return 1;
}

static int free_page(void)
{
    for (int j=0;j<4096;j++) if (attr(j)!=255) return 0;
    return 1;
}
static int free_ports(void)
{
    if (port>=io && port<io+16) return 0;
    for (int i=0;i<16;i++) if (input(io+i)!=255) return 0;
    return 1;
}

static int probe(int automatic)
{
    print("\r\n socket "); hex(socket);
    u8 id=reg(0);
    if ((id&0xc0)!=0x80) { print(" invalid ID "); hex(id); return 0; }
    u8 status=reg(1), maps=reg(6);
    print(" status "); hex(status);
    if ((status&12)!=12) { print(" empty"); return 0; }
    int dormant=dormant_io(port==pci,status,maps);
    if ((maps&0xdf) && !dormant) { print(" active maps "); hex(maps); return 0; }
    u16 offset=0;
    u8 saved[22];
    for (int i=0;i<22;i++) if (i!=4) saved[i]=reg(i);
    if (dormant) {
        print(" inactive IO "); hex(saved[8]|(saved[9]<<8));
        offset=reg(0x36)|(reg(0x37)<<8);
        if ((reg(1)&0x4c)!=0x0c || reg(6)!=maps) return 0;
        set(6,0);
        if (reg(6)&0xdf) { set(6,maps); print(" window locked"); return 0; }
    }
    set(5,0);
    set(3,0);
    set(2,0x10);
    delay(7);
    set(2,0x90);
    delay(2);
    set(3,0x40);
    delay(3);
    for (int i=0;i<40 && !(reg(1)&32);i++) delay(1);
    int cor=-1;
    u8 old=0;
    if ((reg(1)&0x6c)!=0x6c) { print(" not ready"); goto fail; }
    if (automatic) page=0xd0;
    while (!free_page()) {
        if (automatic && ++page<0xe0) continue;
        print(" memory busy"); goto fail;
    }
    pair(0x10,page);
    pair(0x12,page);
    pair(0x14,0x4000|((-page)&0x3fff));
    set(6,1);
    int addr=ata_config();
    if (addr<0) {
        print(" no ATA CIS at "); hex(page<<8);
        print(" first bytes "); hex((cis(0)<<8)|cis(1));
        goto fail;
    }
    print(" ATA");
    if (automatic) io=0x150;
    while (!free_ports()) {
        if (automatic && io==0x150) { io=0x160; continue; }
        print(" ports busy"); goto fail;
    }
    print(" IO "); hex(io); print(" MEM "); hex(page<<8);
    cor=addr;
    old=attr(cor);
    configure(cor,1);
    delay(2);
    set(3,0x60);
    set(7,2);
    if (dormant) pair(0x36,0);
    pair(8,io);
    pair(10,io+15);
    set(6,0x41);
    delay(2);
    if (mount()) { set(6,0x40); return 1; }
    print(" ATA or FAT error");
fail:
    if (cor>=0 && present()) configure(cor,old);
    set(6,0);
    if (dormant) pair(0x36,offset);
    for (int i=7;i<22;i++) set(i,saved[i]);
    set(3,saved[3]);
    set(2,saved[2]);
    set(6,saved[6]);
    set(5,saved[5]);
    return 0;
}

static int detect(void)
{
    pci=pci_port();
    u16 bases[]={pci,0x3e0,0x3e2};
    page=0xd0;
    io=0x150;
    for (int i=0;i<3;i++) {
        port=bases[i];
        if (port<0x100 || port==0xffff || (pci && i>0)) continue;
        print("\r\nCFATA ExCA "); hex(port);
        if (pci) { print(" PCI command "); hex(pci_command); }
        for (socket=0;socket<2;socket++) if (probe(1)) return 1;
    }
    for (;;) {
        print("\r\nCFATA unavailable. M: manual setup, Enter: skip ");
        if ((key()|32)!='m') return 0;
        u16 s;
        if (!number("\r\nHex values, Esc cancels. ExCA base: ",&port) ||
            !number(" socket (0/1): ",&s) || !number(" ATA base (150): ",&io) ||
            !number(" memory segment (D000): ",&page)) return 0;
        if (port<0x100 || (port&1) || s>1 || io<0x100 || io>0x3e0 ||
            (io&15) || io==0x170 || io==0x1f0 || (port>=io && port<io+16) ||
            page<0xd000 || page>0xdf00 || (page&255)) {
            print(" invalid parameters"); continue;
        }
        page>>=8;
        socket=s;
        if (probe(0)) return 1;
    }
}

static void put(u8 *p, u16 val) { p[0]=val; p[1]=val>>8; }
static void pointer(u8 *p, void *offset)
{
    u16 seg;
    asm("movw %%cs,%0" : "=r"(seg));
    put(p,(u32)offset);
    put(p+2,seg);
}
static int read_request(u8 *r)
{
    u32 n=word(r+18), lba=word(r+20);
    put(r+18,0);
    if (lba==65535 && r[0]>=30) lba=dword(r+26);
    if (lba>=count || n>count-lba) return 0x8108;
    u32 dst=((u32)word(r+16)<<4)+word(r+14);
    for (u32 i=0;i<n;i++,dst+=512) {
        if (dst>0xffe00 || !transfer(start+lba+i,0x20)) return 0x810b;
        u32 off=dst&15, len=256;
        u8 *src=sector;
        asm volatile("pushw %%es; movw %w3,%%es; addr32 rep movsw; popw %%es"
                     : "+D"(off), "+S"(src), "+c"(len) : "r"(dst>>4) : "memory");
        put(r+18,i+1);
    }
    return 0x100;
}
void dispatch(void)
{
    u8 *r=request;
    u16 status=0x100;
    switch (r[2]) {
    case 0:
        bpb_offset=(u32)bpb;
        r[13]=detect();
        if (r[13]) {
            print("\r\nCFATA read-only drive ");
            char drive[]={'A'+r[22],':',13,10,0};
            print(drive);
            pointer(r+14,stacktop);
            pointer(r+18,&bpb_offset);
        } else {
            print("\r\nCFATA skipped\r\n");
            pointer(r+14,0);
            status=0x810c;
        }
        break;
    case 1: r[14]=present()?1:255; break;
    case 2: pointer(r+18,bpb); break;
    case 4: status=read_request(r); break;
    case 8: case 9: put(r+18,0); status=0x8100; break;
    default: status=0x8103;
    }
    put(r+3,status);
}
