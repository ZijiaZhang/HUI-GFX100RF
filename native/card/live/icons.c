#include "preview.h"

struct Shape {
    uint32_t id, original;
    uint16_t offset;
    uint8_t layer, kind;
};
#include "live_shapes.h"
#define SHAPES (sizeof(shapes)/sizeof(shapes[0]))
_Static_assert(SHAPES<=LIVE_CAPACITY,"Not enough diagnostics");
struct LiveReport live_report __attribute__((section(".live_report")))={.spirit.marker=LEVEL_MAGIC,.shot.version=8};

#ifndef LIVE_TEST
unsigned live_word(uintptr_t address) {
    return *(const volatile uint32_t *)address;
}
#else
unsigned live_word(uintptr_t address);
#endif

static int rear_lcd(void) {
    return live_word(0x20f0e08)==1 && live_word(0x20f0e04)==1 &&
           live_word(0x21217c8)==1 && !live_word(0x28e97c8);
}
int live_lcd(void) {
    return rear_lcd() && live_word(0x28e50ac)==8;
}
/* Still-photo half-press (17) and touch AF (15) keep the idle layout.
   Input continues to use live_lcd() on screen 8 only. */
static int display_mode(unsigned mode) {
    return mode==8 || ((mode==17 || (mode==15 && live_word(0x28e4f44)==3)) &&
                       photo_program());
}
int live_display(void) {
    return rear_lcd() && display_mode(live_word(0x28e50ac));
}

/* The scratch record belongs below the fixed control state at 0xf40000.
   The next page (0xf41000) holds the stock 1.14 runtime resource table.
   vgAppendPathData consumes the command and coordinate arrays synchronously. */
static uint32_t workspace[SHAPE_WORKSPACE/4] __attribute__((section(".live_buffer"),aligned(8)));

/* Convert signed 1/64 units to binary32 bits with the integer-only UI ABI. */
static uint32_t scalar(int16_t n) {
    if(!n) return 0;
    unsigned v=n<0 ? -(int)n : n;
    unsigned bit=31-__builtin_clz(v);
    return ((uint32_t)(n<0)<<31) | ((bit+121)<<23) | ((v<<(23-bit))&0x7fffffu);
}

#ifdef LIVE_TEST
const uint32_t *stock_record(uint32_t address);
#else
static const uint32_t *stock_record(uint32_t address) {
    return (const uint32_t *)(uintptr_t)address;
}
#endif

static int expand(const struct Shape *shape) {
    const uint32_t *src=stock_record(shape->original);
    const uint16_t *p=geometry+shape->offset;
    const uint16_t *end=geometry+sizeof geometry/sizeof *geometry;
    unsigned at=*p++;
    if(src[0]!=0x46465647 || src[5]<2 || src[5]>8 || src[7] || at>192 ||
       at>sizeof workspace/4) return 0;
    for(unsigned i=0;i<at;++i) workspace[i]=src[i];
    if(shape->id==0xff000640 || shape->id==0xff000642 ||
       (shape->id>=0xff000662 && shape->id<=0xff000674)) {
        workspace[12]=scalar(216*64);
        workspace[13]=scalar(-40*64);
    }
    if(shape->id>=0xff000534 && shape->id<=0xff000538) workspace[5]=2;
    src+=at;
    for(unsigned i=1;i<workspace[5];++i) {
        if(end-p<3) return 0;
        unsigned cmds=*p++, count=*p++, words=cmds/4+1;
        if(at+13+words+count>sizeof(workspace)/4 || (unsigned)(end-p)<1+2*words) return 0;
        for(unsigned j=0;j<11;++j) workspace[at+j]=src[j];
        workspace[at+9]=scalar((int16_t)*p++);
        workspace[at+11]=cmds;
        workspace[at+12]=4*count;
        at+=13;
        src+=13+src[11]/4+1+src[12]/4;
        for(unsigned j=0;j<words;++j) {
            workspace[at++]=p[0]|((uint32_t)p[1]<<16);
            p+=2;
        }
        /* Delta coding restarts for each path. X and Y have separate
           origins, and every value expands to the original 1/64 unit. */
        const uint8_t *data=(const uint8_t *)p,*q=data;
        int axis[2]={0,0};
        for(unsigned j=0;j<count;++j) {
            if(q>=(const uint8_t *)end) return 0;
            unsigned code=*q++;
            if(code&128) {
                if(q>=(const uint8_t *)end) return 0;
                code=(code&127)|((unsigned)*q++<<7);
            }
            int n=axis[j&1]+((int)(code>>1)^-(int)(code&1));
            if(n< -32768 || n>32767) return 0;
            axis[j&1]=n;
            workspace[at++]=scalar((int16_t)n);
        }
        p+=(q-data+1)/2;
    }
    return 1;
}

/* Re-map the native neutral, dial, metering and gauge paints only.
   Unexpected palettes (including alerts) retain the camera's colours. */
static void ink(struct IconSource *src, unsigned id) {
    uint32_t *c=src->colours;
    const uint32_t white=0x3f800000;
    if(src->kind!=2 || c[7]!=white) return;
    int mode=(id>=0xff000700 && id<=0xff000703);
    int cursor=(id>=0xff000662 && id<=0xff000674);
    if((c[4]==white && c[5]==white && c[6]==white) ||
       (c[4]==0x3f0c8c8d && c[5]==0x3f48c8c9 && c[6]==white) ||
       (c[4]==white && c[5]==0x3f028283 && c[6]==0x3eb4b4b5) ||
       (mode && !c[4] && !c[5] && !c[6]) ||
       (cursor && c[4]==white && c[5]==0x3f70f0f1 && c[6]==0x3ec8c8c9)) {
        c[4]=c[5]=c[6]=white;
        c[12]=c[13]=c[14]=0;
        c[15]=0x3f666666;
    }
}

/* Change the geometry before the camera builds its own OpenVG paths.
   No destination canvas, secondary drawing pass or global table edits. */
int live_create(void *obj, const struct IconSource *source, const struct IconLayout *layout) {
    ++live_report.calls;
    unsigned output=live_word(0x20f0e08), pending=live_word(0x20f0e04);
    unsigned target=live_word(0x21217c8);
    unsigned mode=live_word(0x28e50ac), key=live_word(0x28e97c8);
    live_report.last_output=output|(pending<<8)|(target<<16);
    live_report.last_mode=mode;
    live_report.last_key=key;
    if(output!=1 || pending!=1 || target!=1) ++live_report.other_screen;
    else if(key || !display_mode(mode)) ++live_report.other_mode;
    else {
        /* Native grid paint is resolved once when the OpenVG object is
           created. Respect all other layer 16 paints, including masks. */
        if(layout->id==0xff000000 && layout->layer==16 &&
           source->colours[7]==0x3efefeff && !source->colours[4] &&
           !source->colours[5] && !source->colours[6]) {
            struct IconSource grid;
            grid.prefix=source->prefix;
            grid.vector=source->vector;
            grid.reserved=source->reserved;
            grid.kind=source->kind;
            for(unsigned i=0;i<24;++i) grid.colours[i]=source->colours[i];
            grid.colours[4]=grid.colours[5]=grid.colours[6]=0x3f800000;
            ++live_report.view.grid_paints;
            return stock_create_icon(obj,&grid);
        }
        unsigned lo=0,hi=SHAPES;
        while(lo<hi) {
            unsigned mid=lo+(hi-lo)/2;
            if(shapes[mid].id<layout->id) lo=mid+1;
            else hi=mid;
        }
        if(lo==SHAPES || shapes[lo].id!=layout->id) ++live_report.unknown;
        else {
            const struct Shape *s=shapes+lo;
            if(layout->layer==s->layer && source->kind==s->kind &&
               source->vector==s->original &&
               !__atomic_exchange_n(&live_report.busy,1,__ATOMIC_ACQUIRE)) {
                if(!expand(s)) {
                    __atomic_store_n(&live_report.busy,0,__ATOMIC_RELEASE);
                    ++live_report.mismatch;
                    return stock_create_icon(obj,source);
                }
                struct IconSource alternate;
                alternate.prefix=source->prefix;
                alternate.vector=(uintptr_t)workspace;
                alternate.reserved=source->reserved;
                alternate.kind=source->kind;
                for(unsigned i=0;i<24;++i) alternate.colours[i]=source->colours[i];
                ink(&alternate,layout->id);
                int status=stock_create_icon(obj,&alternate);
                __atomic_store_n(&live_report.busy,0,__ATOMIC_RELEASE);
                if(status) ++live_report.failed;
                else {
                    ++live_report.replaced;
                    ++live_report.hits[lo];
                }
                return status;
            }
            ++live_report.mismatch;
        }
    }
    return stock_create_icon(obj,source);
}
