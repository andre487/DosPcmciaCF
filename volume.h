typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

static u16 word(const u8 *p) { return p[0] | (p[1] << 8); }
static u32 dword(const u8 *p) { return word(p) | ((u32)word(p+2) << 16); }

static u32 volume_size(const u8 *b, u32 limit)
{
    if (word(b+510) != 0xaa55 || word(b+11) != 512 ||
        (b[0] != 0xeb && b[0] != 0xe9) || !b[13] || (b[13] & (b[13]-1)) ||
        !word(b+14) || !b[16] || b[16] > 2 || b[21] < 0xf0)
        return 0;
    u32 n = word(b+19) ? word(b+19) : dword(b+32);
    u32 fat = word(b+22) ? word(b+22) : dword(b+36);
    if (!n || n > limit || !fat || fat >= n / b[16]) return 0;
    u32 data = word(b+14) + fat*b[16] + (word(b+17)+15)/16;
    if (data >= n) return 0;
    u32 clusters = (n-data)/b[13];
    if (clusters < 4085) return 0;
    if (clusters < 65525)
        return word(b+17) && word(b+22) && clusters+2 <= fat*256 ? n : 0;
    u32 root = dword(b+44);
    return !word(b+17) && !word(b+22) && root >= 2 && root < clusters+2 &&
           (clusters+129)/128 <= fat ? n : 0;
}

static u32 partition(const u8 *b, u32 capacity, u32 *size)
{
    if (word(b+510) != 0xaa55) return 0;
    for (int i=446; i<510; i+=16) {
        u8 type = b[i+4];
        if (type!=4 && type!=6 && type!=11 && type!=12 && type!=14) continue;
        u32 start = dword(b+i+8), n = dword(b+i+12);
        if (start && n && start < capacity && n <= capacity-start) {
            *size = n;
            return start;
        }
    }
    return 0;
}
