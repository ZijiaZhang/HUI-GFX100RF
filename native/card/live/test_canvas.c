/* Test the converter input ABI directly, without reading an LCD frame.
   Compile both with and without -DGFX_CAMERA_OSD. */
#include <assert.h>
#include <stdio.h>
#include "../canvas.h"

int main(void) {
    const uint32_t pairs[][2]={
        {0xff000000,0x000000ff}, {0xffffffff,0xffffffff},
        {0xff333333,0x333333ff}, {0xff444444,0x444444ff},
        {0xff4c4c4c,0x4c4c4cff}, {0xffa5a5a5,0xa5a5a5ff},
        {0xff39b54a,0x39b54aff}, {0xffdc4400,0xdc4400ff},
        {0x102080e0,0x2080e010}
    };
    for(unsigned i=0;i<sizeof pairs/sizeof *pairs;i++) {
#ifdef GFX_CAMERA_OSD
        assert(gfx_canvas_word(pairs[i][0])==pairs[i][1]);
#else
        assert(gfx_canvas_word(pairs[i][0])==pairs[i][0]);
#endif
    }
    for(unsigned grey=0;grey<256;grey++) {
        uint32_t word=gfx_canvas_word(0xff000000u|grey*0x10101u);
#ifdef GFX_CAMERA_OSD
        assert((word&255)==255 && (word>>8)==grey*0x10101u);
#else
        assert((word>>24)==255 && (word&0xffffff)==grey*0x10101u);
#endif
    }
    puts("OK: menu colour words, opaque background, neutral ramp, green and orange");
}
