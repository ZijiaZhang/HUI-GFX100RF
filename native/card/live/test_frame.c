/* Host contract tests for the native AF frame adapter. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "frame.c"

#ifdef NDEBUG
#error "Enable assertions for frame tests"
#endif

static unsigned lcd=1, calls, received_type;
static const struct FrameStyle *received;
static struct FrameStyle paint;
static const struct FrameStyle normal={
    .x0=0x43e68000,.y0=0x43910000,.x1=0x440cc000,.y1=0x43c40000,
    .width=0x40000000, .red=GREY,.green=GREY,.blue=GREY,
    .opacity=WHITE,.blend=1
};

int live_lcd(void) {return lcd;}

void stock_make_frame(unsigned type,const struct FrameStyle *style,void **path,
                      uint16_t *width,uint16_t *height,uint8_t *layout) {
    ++calls;
    received_type=type;
    received=style;
    paint=*style;
    *path=&paint;
    *width=123;
    *height=234;
    memset(layout,0x37,0x48);
}

static void check(struct FrameStyle s,unsigned type,unsigned slot,unsigned arm) {
    struct FrameStyle before=s;
    _Alignas(8) uint8_t stack[0x90];
    memset(stack,0xcd,sizeof stack);
    uint16_t w=0,h=0;
    void *path=NULL;
    calls=0;
    const struct FrameStyle *result=live_frame(type,&s,&path,&w,&h,stack,slot);
    assert(calls==1 && path==&paint && w==123 && h==234);
    assert(!memcmp(&s,&before,sizeof s));
    assert(result==received && !memcmp(&paint,result,sizeof paint));
    if(arm) {
        assert(received_type==1 && (const uint8_t *)result==stack+0x48);
        before.arms=arm|(arm<<16);
        before.red=before.green=before.blue=WHITE;
    } else {
        assert(received_type==type && result==&s);
    }
    assert(!memcmp(result,&before,sizeof before));
    for(unsigned i=0;i<0x48;++i) assert(stack[i]==0x37);
    for(unsigned i=arm?0x7c:0x48;i<sizeof stack;++i) assert(stack[i]==0xcd);
}

int main(void) {
    check(normal,0,0,18);
    struct FrameStyle s=normal;
    s.red=s.green=s.blue=WHITE;
    check(s,0,0,18);
    s=normal; s.x0=s.y0=0; s.x1=s.y1=0x42480000;
    check(s,0,0,10);
    s.x1=0x41800000; check(s,0,0,0);
    s.x1=0x7fc00000; check(s,0,0,0);
    s.x1=0x7f800000; check(s,0,0,0);
    s.x1=0x44800000; s.y1=0x442a8000; check(s,0,0,18);
    s.x1=0x44800001; check(s,0,0,0);
    s=normal; s.y0=s.y1; check(s,0,0,0);
    s=normal; s.x0=0xbf800000; check(s,0,0,0);
    s=normal; s.red=s.blue=0; s.green=WHITE; check(s,0,0,0);
    s=normal; s.green=s.blue=0; s.red=WHITE; check(s,0,0,0);
    s=normal; s.opacity=0; check(s,0,0,0);
    s=normal; s.layer=1; check(s,0,0,0);
    s=normal; s.width=WHITE; check(s,0,0,0);
    s=normal; s.arms=5; check(s,0,0,0);
    s=normal; s.mirror=1; check(s,0,0,0);
    s=normal; s.output=2; check(s,0,0,0);
    check(normal,0,1,0);
    for(unsigned i=1;i<=8;++i) check(normal,i,0,0);
    lcd=0; check(normal,0,0,0);
    puts("OK: AF corners, native pen, moved and resized frames, status colours, display and slot gates");
    return 0;
}
