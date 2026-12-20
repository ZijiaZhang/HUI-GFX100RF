#ifndef GFX_COMPACT_MASKS_H
#define GFX_COMPACT_MASKS_H

_Static_assert(sizeof(struct Mask)==4, "Packed mask descriptor must be four bytes");
_Static_assert(sizeof mask_heights/sizeof *mask_heights<=64, "Oversize height table");
_Static_assert(sizeof coverage==COVERAGE_SPLIT+3 && sizeof font_tail<=0x18000, "Oversize mask bank");
_Static_assert(sizeof mask_codes/sizeof *mask_codes==256, "Invalid prefix table");

/* Include after the compact dashboard_assets.h. One LCD painter consumes
   the RLE bytes synchronously before unpacking another symbol. */
static uint8_t mask_buffer[MASK_WORKSPACE] __attribute__((section(".mask_buffer")));

/* The packer appends three guard bytes. Each peek returns at least 25 bits
   without assuming alignment of the variable-length records. */
static inline unsigned mask_peek(const uint8_t *src, unsigned bit) {
    const uint8_t *p=src+(bit>>3);
    unsigned word=p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24);
    return word>>(bit&7);
}

static const uint8_t *unpack_mask(const struct Mask *m,unsigned height) {
    unsigned start=4u*m->start;
    int tail=start>=COVERAGE_SPLIT;
    if(tail) start-=COVERAGE_SPLIT;
    unsigned bytes=tail?sizeof font_tail:sizeof coverage;
    if(start+2>=bytes-3) return 0;
    const uint8_t *src=(tail?font_tail:coverage)+start;
    unsigned limit=bytes-3-start;
    unsigned size=src[0]|((unsigned)src[1]<<8);
    if(!size || size>sizeof mask_buffer) return 0;
    unsigned at=0, bit=16;
    while(at<size) {
        if((bit>>3)>=limit) return 0;
        unsigned window=mask_peek(src,bit);
        unsigned entry=mask_codes[window&255];
        unsigned width=entry>>9, code=entry&511;
        bit+=width;
        if(code<256) {
            mask_buffer[at++]=code;
            continue;
        }
        window>>=width;
        if(code==256) {
            mask_buffer[at++]=window&255;
            bit+=8;
            continue;
        }
        unsigned length=code-254;
        if(length==18) {
            length+=window&255;
            bit+=8;
            if((bit>>3)>=limit) return 0;
            window=mask_peek(src,bit);
        }
        /* Low bit selects 7 or 10 distance bits, encoded minus one. */
        unsigned far=window&1;
        unsigned back=1+((window>>1)&(far?1023:127));
        bit+=far?11:8;
        if(back>at || length>size-at) return 0;
        while(length--) {
            mask_buffer[at]=mask_buffer[at-back];
            ++at;
        }
    }
    /* Reject truncated runs before ink consumes any of the image. */
    unsigned pixels=0;
    for(unsigned i=0;i<size;) {
        unsigned n=(mask_buffer[i++]&15)+1;
        if(n==16) {
            if(i>=size) return 0;
            n+=mask_buffer[i++];
        }
        pixels+=n;
    }
    return pixels==m->w*height?mask_buffer:0;
}
#endif
