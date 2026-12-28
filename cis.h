// Only standard single-function ATA cards with relocatable 16-port mode 1.
static int ata_config(void)
{
    int base=-1, disk=0, mode=0;
    for (int i=0;i<2048;) {
        int code=cis(i++);
        if (code==255) break;
        if (!code) continue;
        if (i>=2048) return -1;
        int len=cis(i++);
        if (len>2048-i) return -1;
        if (code==0x21 && len>=2) disk=cis(i)==4;
        if (code==0x1b && len && (cis(i)&63)==1) mode=1;
        if (code==0x1a && len>=4) {
            int bytes=1+(cis(i)&3);
            if (bytes>2 || len<3+bytes || !(cis(i+2+bytes)&1)) return -1;
            base=cis(i+2);
            if (bytes==2) base|=cis(i+3)<<8;
        }
        i+=len;
    }
    return disk && mode && base>=2 && base<4096 && !(base&1) ? base : -1;
}
