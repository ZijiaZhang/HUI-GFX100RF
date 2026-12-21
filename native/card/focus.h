#ifndef GFX_FOCUS_H
#define GFX_FOCUS_H
/* Subject detection shows a five-column window onto seven choices. */
enum { AF_AREA=2088, AF_FACE=1701, AF_SUBJECT=1723 };
static inline unsigned focus_count(unsigned item) {
    return item==AF_AREA?4:item==AF_FACE?5:item==AF_SUBJECT?7:0;
}
/* Convert the 1.14 Q parameter code to the same row as the open picker.
   The area codes are sparse, and subject detection skips code 6. */
static inline unsigned focus_key(unsigned group) {
    static const unsigned short keys[]={AF_AREA,AF_FACE,AF_SUBJECT};
    return keys[group];
}
static inline unsigned focus_code(unsigned item,unsigned row) {
    static const unsigned char area[]={2,3,0,7};
    return item==AF_AREA?area[row]:row==6?7:row;
}
static inline unsigned focus_row(unsigned item,unsigned code) {
    for(unsigned i=0;i<focus_count(item);++i)
        if(focus_code(item,i)==code) return i;
    return ~0u;
}
enum { STRIP_LEFT=97, STRIP_W=830, STRIP_TOP=236, STRIP_BOTTOM=468 };
static inline unsigned focus_visible(unsigned item) {
    unsigned n=focus_count(item);
    return n>5?5:n;
}
static inline unsigned focus_hit(unsigned item,unsigned x,unsigned y) {
    unsigned n=focus_visible(item);
    if(!n || x<STRIP_LEFT || x>=STRIP_LEFT+STRIP_W ||
       y<STRIP_TOP || y>=STRIP_BOTTOM) return n;
    return (x-STRIP_LEFT)*n/STRIP_W;
}
void gfx_focus(uint32_t *p,unsigned item,unsigned selected);
void gfx_focus_hub(uint32_t *p);
#endif
