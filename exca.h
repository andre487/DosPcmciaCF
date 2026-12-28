// PD6729 data sheet, table 7: Chip Revision is shared at index 00h.
static u8 exca_index(int pd6729, u8 slot, u8 r)
{
    if (pd6729 && r==0) return 0;
    return slot*0x40+r;
}

// PD6729 sections 7.2 and 7.7: an I/O window can outlive card power.
static int dormant_io(int pd6729, u8 status, u8 maps)
{
    return pd6729 && (status&0x4c)==0x0c && maps==0x40;
}
