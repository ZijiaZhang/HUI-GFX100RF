#ifndef GFX_LIVE_ABOUT_H
#define GFX_LIVE_ABOUT_H

/* Stock 1.14 0x15be778 and 0x15be784 both read counter 3.
   0x31b1a78 -> 0x15be59c counts mechanical shutter movements.
   Electronic releases and total captures use separate counters 20 and 24.
   Keep the raw cycle count, without guessing the stock rounding rule. */
static inline unsigned about_cycles(void) {
    return live_word(0x29a87bc);
}

/* 1.14 battery snapshot 0x14cfb80. Only the ready branch publishes
   percent (+0x2c) and degradation (+0x34). The slow path can start
   hardware I/O, so the LCD only reads the already published cache.
   0x30ee168 requires body presence 1 before using the age field. */
static inline int about_battery(unsigned *percent,unsigned *age) {
    if(live_word(0x20ec614)!=1 || live_word(0x20ec638)!=1) return 0;
    *percent=live_word(0x20ec6d8)&0xffff;
    if(*percent>100) *percent=0;
    *age=live_word(0x20ec6f0);
    if(*age>4) *age=5;
    return live_word(0x20ec638)==1 && live_word(0x20ec614)==1;
}

#endif
