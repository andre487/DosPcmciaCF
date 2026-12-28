#include <assert.h>
#include "volume.h"
#include "exca.h"

static u8 tuples[2048]={0x21,2,4,1, 0x1a,5,1,7,0,2,1, 0x1b,1,0xc1,255};
static u8 cis(int i) { assert(i>=0 && i<2048); return tuples[i]; }
#include "cis.h"

int main(void)
{
    assert(dormant_io(1,0x9f,0x40));
    assert(!dormant_io(1,0xdf,0x40));
    assert(!dormant_io(1,0x9f,0x41));
    assert(!dormant_io(1,0x93,0x40));
    assert(!dormant_io(0,0x9f,0x40));
    assert(exca_index(1,0,0)==0);
    assert(exca_index(1,1,0)==0);
    assert(exca_index(1,1,1)==0x41);
    assert(exca_index(1,1,6)==0x46);
    assert(exca_index(0,1,0)==0x40);
    assert(ata_config()==512);
    tuples[2]=6;
    assert(ata_config()==-1);
    tuples[2]=4;
    tuples[9]=16;
    assert(ata_config()==-1);
    u8 b[512]={ [510]=85,[511]=170,[450]=6,[454]=63,[459]=128 };
    u32 size;
    assert(partition(b,33000,&size)==63 && size==32768);
    assert(!partition(b,32768,&size));
    b[0]=0xeb; b[12]=2; b[13]=2; b[14]=1; b[16]=2; b[18]=2;
    b[20]=128; b[21]=248; b[22]=64;
    assert(volume_size(b,32768)==32768);
    assert(!volume_size(b,32767));
    b[18]=b[20]=b[22]=0;
    b[34]=4; b[37]=4; b[44]=2;
    assert(volume_size(b,262144)==262144);
    b[13]=0;
    assert(!volume_size(b,262144));
}
