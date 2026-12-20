#ifndef GFX_FOCUS_H
#define GFX_FOCUS_H
/* The stock AF strip has four choices. Subject detection shows a five
   column window onto seven choices, driven by the camera's own arrows. */
enum { AF_AREA=2088, AF_FACE=1701, AF_SUBJECT=1723 };
static inline unsigned focus_count(unsigned item) {
    return item==AF_AREA?4:item==AF_FACE?5:item==AF_SUBJECT?7:0;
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
