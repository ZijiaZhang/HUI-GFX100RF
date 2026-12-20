/* GFX100RF 1.14 AF frame builder. Type 0 owns the active focus rectangle.
   Type 1 selects the camera's existing four-corner path (NSBM + MLL x 4).
   Only the path selection changes. The native object stays in its own slot. */
#include <stdint.h>
#ifdef GFX_LIVE_PREVIEW
#include "preview.h"
#endif

enum { WHITE=0x3f800000, GREY=0x3f43c3c4 };
struct FrameStyle {
    uint32_t x0, y0, x1, y1;
    uint32_t arms, width, red, green, blue;
    uint32_t opacity, rotation, output;
    uint8_t blend, mirror, layer, pad;
};
_Static_assert(sizeof(struct FrameStyle)==0x34, "Unexpected native frame style");

#ifndef GFX_LIVE_PREVIEW
int live_lcd(void);
#define live_display live_lcd
#endif
void stock_make_frame(unsigned type, const struct FrameStyle *style, void **path,
                      uint16_t *width, uint16_t *height, uint8_t *layout);

/* Coordinates are nonnegative binary32 on this LCD. Stay within the
   integer-only ABI, and decline off-panel or non-finite coordinates. */
static unsigned coordinate(uint32_t value) {
    if(value<WHITE) return 0;
    return (0x800000u|(value&0x7fffffu))>>(150-(value>>23));
}

static unsigned corner(const struct FrameStyle *s) {
    if(s->layer || s->blend!=1 || s->mirror || s->output || s->rotation ||
       s->arms || s->width!=0x40000000 || s->opacity!=WHITE ||
       (s->red!=GREY && s->red!=WHITE) || s->red!=s->green || s->red!=s->blue)
        return 0;
    if(s->x1>0x44800000u || s->y1>0x442a8000u || s->x1<=s->x0 || s->y1<=s->y0)
        return 0;
    unsigned w=coordinate(s->x1)-coordinate(s->x0);
    unsigned h=coordinate(s->y1)-coordinate(s->y0);
    unsigned side=w<h?w:h;
    if(side<24) return 0;
    return side>=90 ? 18 : side/5;
}

const struct FrameStyle *live_frame(unsigned type, const struct FrameStyle *s,
                                    void **path, uint16_t *w, uint16_t *h,
                                    uint8_t *layout, unsigned slot) {
    if(type==0 && slot==0 && live_display()) {
        unsigned arm=corner(s);
        if(arm) {
#ifdef GFX_LIVE_PREVIEW
            live_report.shot.frame=((coordinate(s->x0)+coordinate(s->x1))/2) |
                                   (((coordinate(s->y0)+coordinate(s->y1))/2)<<16);
#endif
            /* In the 1.14 caller, layout is sp+0x50. Its setter consumes
               0x48 bytes and the next local starts at sp+0xd8. Keep a copy
               alive there for the later native pen update at 0x15651d8. */
            struct FrameStyle *copy=(struct FrameStyle *)(layout+0x48);
            const uint8_t *source=(const uint8_t *)s;
            for(unsigned i=0;i<sizeof(*copy);++i) layout[0x48+i]=source[i];
            copy->arms=arm|(arm<<16);
            copy->red=copy->green=copy->blue=WHITE;
            s=copy;
            type=1;
        }
    }
    stock_make_frame(type,s,path,w,h,layout);
    return s;
}
