/* All status values come from controls. The LCD layer is output only. */
#include <stdint.h>
#include "controls.h"
#include "canvas.h"
#include "dashboard_assets.h"
#ifdef GFX_LIVE_PREVIEW
#include "live/preview.h"
enum { LIVE_EV=9, ON_ACCENT=32, ON_WHEEL=33 };
static void shoot_badges(uint32_t *p);
static unsigned shoot_label(unsigned index);
static unsigned sp_label(unsigned index);
static void preference_value(uint32_t *p,unsigned action,int x,int y);
static void selector_value(uint32_t *p,int x,int y,unsigned category,unsigned title);
#ifdef MASK_WORKSPACE
#include "live/compact_masks.h"
#endif
#endif

enum { W=1024, H=682 };
#define INK 0xfffafafau
#ifdef GFX_LIVE_PREVIEW
#define RULE 0xff444444u
#define ORANGE 0xffdc4400u
#define SELECTION_BG 0xff333333u
static void clip_rows(int top,int bottom) {
    live_report.pager.clip_top=top;
    live_report.pager.clip_bottom=bottom;
}
#else
#define RULE 0xff444447u
#define ORANGE 0xffff602fu
#endif
#define BLACK 0xff000000u
enum Align { LEFT, CENTER, RIGHT };
enum Tone { WHITE_TEXT, INVERTED_TEXT, ORANGE_TEXT, DIM_TEXT, BLACK_TEXT, GRAY_0 };

int gfx_english(void) {
    /* Both Chinese system locales use the simplified labels. */
    return editor.language!=5 && editor.language!=6;
}

static void fill_words(uint32_t *dst, unsigned n, uint32_t color) {
    for (unsigned j=0;j<n;++j) dst[j]=color;
}
static void fill(uint32_t *dst, unsigned n, uint32_t argb) {
    fill_words(dst,n,gfx_canvas_word(argb));
}
static void rect(uint32_t *p, int x,int y,int w,int h,uint32_t ink) {
#ifdef GFX_LIVE_PREVIEW
    const struct Pager *g=&live_report.pager;
    int top=g->clip_top, bottom=g->clip_bottom?(int)g->clip_bottom:H;
    x+=g->paint_x;
    if(x<0) { w+=x; x=0; }
    if(x+w>W) w=W-x;
    if(y<top) { h+=y-top; y=top; }
    if(y+h>bottom) h=bottom-y;
    if(w<=0 || h<=0) return;
    if(live_report.menu.dim) ink=BLACK|((ink&0xfcfcfcu)>>2);
    ink=gfx_canvas_word(ink);
    /* Large selection bands use paired stores. Keep short runs and
       clipped row ends on the exact-width fill path. */
    for(int j=y;j<y+h;++j) {
        uint32_t *d=p+j*W+x;
        int i=0;
        for(;i+8<=w;i+=8) {
            d[i]=ink; d[i+1]=ink; d[i+2]=ink; d[i+3]=ink;
            d[i+4]=ink; d[i+5]=ink; d[i+6]=ink; d[i+7]=ink;
        }
        fill_words(d+i,w-i,ink);
    }
#else
    for(int j=y;j<y+h;++j) fill(p+j*W+x,w,ink);
#endif
}

#ifdef HAS_PHRASES
#ifdef PHRASE_11_COUNT
enum { PHRASE_COUNT=PHRASE_11_COUNT };
_Static_assert(sizeof phrases==(PHRASE_COUNT*11+7)/8+1,"Invalid packed phrase size");
static inline unsigned phrase_code(unsigned i) {
    unsigned bit=i*11, at=bit>>3;
    unsigned word=phrases[at]|((unsigned)phrases[at+1]<<8)|((unsigned)phrases[at+2]<<16);
    return (word>>(bit&7))&2047;
}
#else
enum { PHRASE_COUNT=sizeof phrases/sizeof *phrases };
static inline unsigned phrase_code(unsigned i) { return phrases[i]; }
#endif
#endif

/* Four-bit coverage on a known, solid background. The painter only writes
 * to the canvas. A mask can span scanlines, including transparent runs. */
static void ink(uint32_t *p, enum Symbol id, int x, int y, enum Align side, int tone) {
    const struct Mask *m=&masks[id];
#ifdef MASK_WORKSPACE
    if(m->height_index>=sizeof mask_heights/sizeof *mask_heights || !m->w) return;
    int height=mask_heights[m->height_index];
#else
    int height=m->h;
#endif
    if(side==RIGHT) x-=m->w-4;
    else if(side==CENTER) x-=m->w/2;
    else x-=4;
#ifdef HAS_PHRASES
    if(!height) {
        for(unsigned i=m->start;i<PHRASE_COUNT;++i) {
            unsigned code=phrase_code(i);
            if(!code) break;
            unsigned glyph=IMG_D_LETTER_0+code-1;
            if(i+1>=PHRASE_COUNT || glyph>=sizeof masks/sizeof *masks) return;
#ifdef MASK_WORKSPACE
            if(!masks[glyph].height_index) return;
#else
            if(!masks[glyph].h) return;
#endif
            ink(p,glyph,x+4,y,LEFT,tone);
            x+=masks[glyph].w-8;
        }
        return;
    }
#endif
    y-=height/2;
#ifdef GFX_LIVE_PREVIEW
    const struct Pager *g=&live_report.pager;
    int top=g->clip_top, bottom=g->clip_bottom?(int)g->clip_bottom:H;
    x+=g->paint_x;
    if(x+m->w<=0 || x>=W || y+height<=top || y>=bottom) return;
#else
    if(x<0 || y<0 || x+m->w>W || y+height>H) return;
#endif
#ifdef MASK_WORKSPACE
    const uint8_t *in=unpack_mask(m,height);
    if(!in) return;
#else
    const uint8_t *in=coverage+m->start;
#endif
    unsigned left=0,level=0;
    uint32_t color=BLACK;
    for(unsigned j=0;j<(unsigned)height;++j) {
#ifdef GFX_LIVE_PREVIEW
        int row=y+(int)j;
        uint32_t *d=(row>=top && row<bottom)?p+row*W:0;
#else
        uint32_t *d=p+(y+j)*W+x;
#endif
        for(unsigned i=0;i<m->w;) {
            if(!left) {
                unsigned run=*in++;
                left=(run&15)+1;
                if(left==16) left+=*in++;
                level=run>>4;
                if(level) {
#ifdef GFX_LIVE_PREVIEW
                    if(tone==ON_WHEEL) {
                        color=BLACK|((220+35*level/15)<<16)|((68+187*level/15)<<8)|(17*level);
                    } else if(tone==ON_ACCENT) {
                        color=BLACK | ((51+(204*level+7)/15)*0x10101u);
                    } else
#endif
                    if(tone==INVERTED_TEXT || tone==ORANGE_TEXT) {
                        unsigned a=tone==INVERTED_TEXT?15-level:level;
#ifdef GFX_LIVE_PREVIEW
                        color=tone==INVERTED_TEXT?BLACK|(17*a*0x10101u):
                              BLACK|(((220*a+7)/15)<<16)|(((68*a+7)/15)<<8);
#else
                        color=BLACK|(17*a<<16)|(((96*a+7)/15)<<8)|((47*a+7)/15);
#endif
                    } else {
                        /* GRAY_0 + 0..17 tints the moving dial labels. */
                        unsigned gain=tone==BLACK_TEXT?0:tone>=GRAY_0?tone-GRAY_0:tone==DIM_TEXT?12:17;
                        color=BLACK|level*gain*0x10101u;
                    }
#ifdef GFX_LIVE_PREVIEW
                    if(live_report.menu.dim) color=BLACK|((color&0xfcfcfcu)>>2);
#endif
                }
            }
            unsigned n=m->w-i;
            if(n>left) n=left;
#ifdef GFX_LIVE_PREVIEW
            if(level && d) {
                int a=x+(int)i,b=a+(int)n;
                if(a<0) a=0;
                if(b>W) b=W;
                if(b>a) fill(d+a,b-a,color);
            }
#else
            if(level) fill(d+i,n,color);
#endif
            left-=n; i+=n;
        }
    }
}
static void mark(uint32_t *p, enum Symbol id, int x, int y, enum Align side) {
    ink(p,id,x,y,side,0);
}

#ifndef GFX_LIVE_PREVIEW
void gfx_boot_badge(uint32_t *p) {
    enum { X=12, Y=10, BW=92, BH=38 };
    static const uint8_t corner[]={5,3,2,1,1};
    for(int y=0;y<BH;y++) {
        unsigned edge=y<BH/2?y:BH-1-y;
        int inset=edge<sizeof(corner)?corner[edge]:0;
        fill(p+(Y+y)*W+X+inset,BW-2*inset,ORANGE);
    }
    /* Clipped SD card silhouette, with four contacts. */
    for(int y=0;y<24;y++) {
        int clip=y<6?6-y:0;
        fill(p+(Y+7+y)*W+X+8+clip,19-clip,BLACK);
    }
    for(int j=0;j<4;j++) rect(p,X+14+3*j,Y+9,2,6,ORANGE);
    ink(p,IMG_D_MOD,X+58,Y+BH/2,CENTER,1);
}
#endif

static void clear_screen(uint32_t *p) {
#ifdef GFX_LIVE_PREVIEW
    if(live_report.pager.drawing) return;
#endif
    typedef uint64_t Wide __attribute__((may_alias));
    Wide *d=(Wide *)p;
    const Wide black=(Wide)gfx_canvas_word(BLACK)*0x100000001ull;
#ifdef GFX_LIVE_PREVIEW
    /* Clang -Oz otherwise branches after every 64-bit store. This
       produces eight consecutive STP instructions on the Cortex-A53. */
    _Static_assert(W*H%32==0,"Partial LCD clear block");
    Wide *end=d+W*H/2;
    do {
        d[0]=black; d[1]=black; d[2]=black; d[3]=black;
        d[4]=black; d[5]=black; d[6]=black; d[7]=black;
        d[8]=black; d[9]=black; d[10]=black; d[11]=black;
        d[12]=black; d[13]=black; d[14]=black; d[15]=black;
        d+=16;
    } while(d!=end);
#else
    for(unsigned i=0;i<W*H/2;i+=8) {
        for(unsigned j=0;j<8;++j) d[i+j]=black;
    }
#endif
}

/* Different scales share a contiguous digit sequence in the baked masks. */
static const uint8_t stops[]={0,40,45,50,56,64,71,80,90,100,110,130,140,160,180,200,220};
static const uint16_t speeds[]={0,1,2,4,8,15,30,60,125,250,500,1000,2000,4000};
static const uint16_t sensitivities[]={
    0,80,100,125,160,200,250,320,400,500,640,800,1000,1250,1600,2000,2500,3200,
    4000,5000,6400,8000
};
#define COUNT(a) (sizeof(a)/sizeof(*(a)))
static const uint8_t counts[]={COUNT(stops),COUNT(speeds),COUNT(sensitivities),19};

static int value(unsigned field,unsigned index) {
    if(field==IRIS) return stops[index];
    if(field==SPEED) return speeds[index];
    if(field==SENSITIVITY) return sensitivities[index];
    int third=(int)index-9;
    return (third*10+(third<0?-1:1))/3;
}

/* IRIS and compensation use tenths. For shutter and ISO, n is an integer. */
static int digits(uint32_t *p,int x,int y,unsigned field,int n,enum Symbol base,
                  enum Align side,int tone) {
    enum Symbol s[10];
    unsigned len=0;
    int scale=base==IMG_D_SCALE_0;
    int cell=scale || base==IMG_D_CELL_0;
    int space=cell?0:base==IMG_D_BIG_0?-6:-2;
    if(cell && field==IRIS) s[len++]=scale?IMG_D_SCALE_F:IMG_D_CELL_F;
    if(cell && field==SPEED && n!=1) {
        s[len++]=base+1;
        s[len++]=base+13;
    }
#ifdef GFX_LIVE_PREVIEW
    int readout=field==LIVE_EV;
    if(readout) field=COMP;
    if(field==COMP && n!=0 && (!readout || n<0))
#else
    if(field==COMP && n!=0)
#endif
        s[len++]=base+(n<0?11:12);
    unsigned a=n<0?0u-(unsigned)n:(unsigned)n;
    unsigned whole=(field==COMP || field==IRIS)?a/10:a;
    unsigned step=1;
    while(step<10000 && step*10<=whole) step*=10;
    do {
        s[len++]=base+(whole/step)%10;
        step/=10;
    } while(step);
    if(field==COMP || (field==IRIS && a%10)) {
        s[len++]=base+10;
        s[len++]=base+a%10;
    }
    if(scale && field==SPEED && n==1) s[len++]=IMG_D_SCALE_14;
    int w=-space;
    for(unsigned i=0;i<len;i++) w+=masks[s[i]].w-8+space;
    if(side==RIGHT) x-=w;
    if(side==CENTER) x-=w/2;
    int start=x;
    for(unsigned i=0;i<len;i++) {
        ink(p,s[i],x,y,LEFT,tone);
        x+=masks[s[i]].w-8+space;
    }
    return start;
}

/* Compose one large preview and its unit as a single centred line. The
 * fraction prefix sits high, the ISO and EV labels share the baseline. */
static void dial_value(uint32_t *p,unsigned field,unsigned preview) {
    enum { Y=278 };
    if(!preview && field!=COMP) {
        mark(p,IMG_D_DIAL_AUTO,W/2,Y,CENTER);
        return;
    }
    int n=value(field,preview);
    enum Symbol unit=field==IRIS?IMG_F:field==SPEED?(n==1?IMG_D_DIAL_SEC:IMG_D_DIAL_SS):
                     field==SENSITIVITY?IMG_D_DIAL_ISO:IMG_D_DIAL_EV;
    int suffix=field==COMP || unit==IMG_D_DIAL_SEC;
    int low=field==SENSITIVITY || field==COMP;
    int gap=low?18:5;
    int half=(masks[unit].w-8+gap)/2;
    int center=W/2+(suffix?-half:half);
    int start=digits(p,center,Y,field,n,IMG_D_BIG_0,CENTER,WHITE_TEXT);
    mark(p,unit,suffix?2*center-start+gap:start-gap,Y+(low?34:-34),suffix?LEFT:RIGHT);
}

static void dial_tick(uint32_t *p,int x,int part) {
    if(x<16 || x>=W-16) return;
    int distance=x<W/2?W/2-x:x-W/2;
    int height=part?(part==2?25:16)-distance/48:58-distance/16;
    unsigned shade=248-distance*2/5;
    if(part) shade=shade*3/5;
    rect(p,x-1,464-height/2,part?2:3,height,BLACK|shade*0x10101u);
}

void gfx_picker(uint32_t *p,unsigned field,unsigned selected,unsigned preview,int offset) {
    if(field<IRIS || field>COMP) return;
    clear_screen(p);
    mark(p,IMG_D_BACK,56,57,CENTER);
#ifndef GFX_LIVE_PREVIEW
    mark(p,gfx_english()?IMG_D_BACK_EN:IMG_D_RETURN,91,57,LEFT);
#endif
    mark(p,(gfx_english()?IMG_D_TITLE_0:IMG_D_ROW_0)+field-1,W/2,57,CENTER);
    rect(p,24,115,W-48,1,RULE);
    unsigned count=counts[field-1];
    if(preview>=count) preview=selected;
    if(preview>=count) {
        mark(p,IMG_D_DASH,W/2,278,CENTER);
        return;
    }
    dial_value(p,field,preview);
    enum { STEP=STEP_PX, LABEL_Y=559 };
    if(offset>STEP/2) offset=STEP/2;
    if(offset<-STEP/2) offset=-STEP/2;
    for(unsigned i=0;i<count;i++) {
        int x=W/2+offset+((int)i-(int)preview)*STEP;
        dial_tick(p,x,0);
        if(i+1<count)
            for(int j=1;j<4;j++) dial_tick(p,x+j*(STEP/4),j);
        /* Leave enough room for a complete 1/4000 at either edge. */
        if(x<STEP/2 || x>W-STEP/2) continue;
        int distance=x<W/2?W/2-x:x-W/2;
        int tone=i==preview?ORANGE_TEXT:GRAY_0+17-distance/31;
        if(!i && field!=COMP) ink(p,IMG_D_SCALE_AUTO,x,LABEL_Y,CENTER,tone);
        else digits(p,x,LABEL_Y,field,value(field,i),IMG_D_SCALE_0,CENTER,tone);
        if(i==selected && i!=preview) {
            /* A white dot marks the previous setting while dragging. */
            rect(p,x-3,599,7,7,INK);
            rect(p,x-4,600,9,5,INK);
            rect(p,x-2,598,5,9,INK);
        }
    }
    for(int i=0;i<10;i++) rect(p,W/2-10+i,400+i,21-2*i,1,ORANGE);
    rect(p,W/2-2,417,5,95,ORANGE);
}

/* Zero in the first three dial slots denotes AUTO. Unavailable slots use
   index 255. Keep whole stops and fractional tenths in the diagnostic ABI. */
static int choice(unsigned field, unsigned index) {
    return index<counts[field-1]?value(field,index):0;
}
void read_values(int *v, const unsigned *selected) {
    int f=choice(IRIS,selected[0]);
    v[FIELD_F]=f%10?f:f/10;
    v[FIELD_SS]=choice(SPEED,selected[1]);
    v[FIELD_ISO]=choice(SENSITIVITY,selected[2]);
    v[FIELD_EV]=choice(COMP,selected[3]);
    v[FIELD_MODE]=selected[0]>=counts[0] || selected[1]>=counts[1]?0:
                  selected[1]?(selected[0]?'M':'S'):(selected[0]?'A':'P');
}

#ifdef GFX_LIVE_PREVIEW
static void white_badge(uint32_t *p);
#include "live/status_draw.h"

/* The two positions stay fixed while the pages travel underneath them. */
static void page_indicator(uint32_t *p,int offset) {
    status_power(p);
    static const unsigned char inset[]={4,2,1,1,0,0,0};
    for(int y=-6;y<=6;y++) {
        int k=inset[6-(y<0?-y:y)];
        unsigned right=76+(179*offset+512)/1024;
        rect(p,486+k,24+y,13-2*k,1,BLACK|(331-right)*0x10101u);
        rect(p,508+k,24+y,29-2*k,1,BLACK|right*0x10101u);
    }
}
#endif
void gfx_dashboard(uint32_t *p,const int *v,const unsigned *selected) {
    clear_screen(p);
#ifdef GFX_LIVE_PREVIEW
    if(!live_report.pager.drawing) page_indicator(p,0);
    rect(p,0,48,W,1,RULE);
    rect(p,0,157,W,1,RULE);
    rect(p,0,573,W,1,RULE);
    for(int i=0;i<3;i++) {
        int x=(int[]){132,311,444}[i];
        rect(p,x,49,1,108,RULE);
        rect(p,x,574,1,108,RULE);
    }
#else
    mark(p,IMG_D_BODY,120,29,LEFT);
    rect(p,487,24,14,11,INK);
    rect(p,489,22,10,15,INK);
    rect(p,512,24,31,11,RULE);
    mark(p,IMG_D_CARD,992,29,RIGHT);
    rect(p,25,56,974,1,RULE);
    rect(p,25,163,974,1,RULE);
    rect(p,25,563,974,1,RULE);
    for(int i=0;i<3;i++) {
        int x=(int[]){147,311,444}[i];
        rect(p,x,69,1,81,RULE);
        rect(p,x,576,1,93,RULE);
    }
#endif
#ifdef GFX_LIVE_PREVIEW
    white_badge(p);
    unsigned sample=lcd_status();
    status_focus(p,sample);
    static const unsigned area_icons[]={IMG_FOCUS,IMG_D_FOCUS_ZONE,IMG_D_FOCUS_WIDE,IMG_D_FOCUS_ALL};
    unsigned area=focus_choice(0);
    mark(p,area<4?area_icons[area]:IMG_D_DASH,377,110,CENTER);
#else
    mark(p,IMG_D_WHITE_BALANCE,84,110,CENTER);
    rect(p,194,89,70,42,INK);
    ink(p,IMG_D_AF_BOX,229,110,CENTER,BLACK_TEXT);
    mark(p,IMG_FOCUS,377,110,CENTER);
#endif
    int f=choice(IRIS,selected[0]);
    int ss=v[FIELD_SS],iso=v[FIELD_ISO];
    int left;
#ifdef GFX_LIVE_PREVIEW
    if(!selected[0]) f=live_report.auto_f;
    if(!selected[1]) ss=live_report.auto_ss;
    if(!selected[2]) iso=live_report.auto_iso;
    int iris_tone=selected[0]?WHITE_TEXT:DIM_TEXT;
    int speed_tone=selected[1]?WHITE_TEXT:DIM_TEXT;
#else
    const int iris_tone=0,speed_tone=0;
#endif
    if(iso>0 && iso<=99999)
        left=digits(p,992,109,SENSITIVITY,iso,IMG_D_ISO_0,RIGHT,0);
    else {
        enum Symbol s=selected[2]==0?IMG_D_AUTO:IMG_D_DASH;
        mark(p,s,992,109,RIGHT);
        left=1000-masks[s].w;
    }
#ifdef GFX_LIVE_PREVIEW
    if(!selected[2] && iso>0) mark(p,IMG_D_SCALE_AUTO,left-20,90,RIGHT);
    mark(p,IMG_ISO,left-20,!selected[2] && iso>0?128:114,RIGHT);
#else
    mark(p,IMG_ISO,left-20,114,RIGHT);
#endif
    mark(p,IMG_F,32,250,LEFT);
    if(f>=10 && f<=220) digits(p,111,285,IRIS,f,IMG_D_BIG_0,LEFT,iris_tone);
    else mark(p,selected[0]==0?IMG_D_AUTO:IMG_D_DASH,111,285,LEFT);
    if(ss>0 && ss<=99999) digits(p,992,285,SPEED,ss,IMG_D_BIG_0,RIGHT,speed_tone);
    else mark(p,selected[1]==0?IMG_D_AUTO:IMG_D_DASH,992,285,RIGHT);
    for(int i=0;i<=30;++i) {
        int x=62+(i*365+15)/30;
        int h=i==15?29:i%3==0?19:8;
        rect(p,x-1,512-h/2,2,h,INK);
    }
    int locked=v[FIELD_MODE]=='M' && selected[2]>0 && selected[2]<COUNT(sensitivities);
    int ev=v[FIELD_EV];
#ifdef GFX_LIVE_PREVIEW
    if(locked && live_report.meter_valid) {
        int delta=live_report.meter10;
        int bounded=delta< -50?-50:delta>50?50:delta;
        int x=62+((bounded+50)*365+50)/100;
        rect(p,x-2,493,4,38,ORANGE);
        digits(p,x,468,COMP,delta,IMG_D_CELL_0,CENTER,0);
    } else
#endif
    if(locked) mark(p,gfx_english()?IMG_D_METER:IMG_D_LOCK_ZH,245,467,CENTER);
    else if(selected[3]<counts[COMP-1]) {
        int tick=15+(ev*3+(ev<0?-5:5))/10;
        rect(p,60+(tick*365+15)/30,493,4,38,ORANGE);
        digits(p,245,468,COMP,ev,IMG_D_CELL_0,CENTER,0);
    } else mark(p,IMG_D_DASH,245,468,CENTER);
    mark(p,IMG_EV,460,513,LEFT);
#ifdef GFX_LIVE_PREVIEW
    if(live_report.shot.valid)
        digits(p,526,511,LIVE_EV,live_report.shot.ev10,IMG_D_CELL_0,LEFT,0);
    else mark(p,IMG_D_DASH,526,511,LEFT);
    status_picture(p);
#else
    mark(p,gfx_english()?IMG_D_FILM:IMG_D_FILM_ZH,992,450,RIGHT);
    mark(p,IMG_CROP,851,514,CENTER);
    mark(p,gfx_english()?IMG_D_SIZE:IMG_D_SIZE_ZH,900,514,CENTER);
    mark(p,IMG_D_DASH,992,514,RIGHT);
#endif
    mark(p,v[FIELD_MODE]=='A'?IMG_MODE:v[FIELD_MODE]=='M'?IMG_D_M:
           v[FIELD_MODE]=='P'?IMG_D_P:v[FIELD_MODE]=='S'?IMG_D_S:IMG_D_DASH,83,622,CENTER);
#ifdef GFX_LIVE_PREVIEW
    shoot_badges(p);
    if(!status_storage(p,sample))
#else
    mark(p,IMG_METER,229,622,CENTER);
    mark(p,IMG_SINGLE,377,622,CENTER);
#endif
    {
        mark(p,IMG_D_Q,495,621,CENTER);
        mark(p,gfx_english()?IMG_D_EXIT:IMG_D_LIVE_ZH,522,622,LEFT);
    }
    rect(p,710,576,1,93,RULE);
    ink(p,IMG_D_GRID,811,622,CENTER,WHITE_TEXT);
    mark(p,gfx_english()?IMG_D_MENU_EN:IMG_D_MENU,855,622,LEFT);
}

#ifdef GFX_LIVE_PREVIEW
/* A short focus mark avoids obscuring the selection or enclosing a tile. */
void menu_cursor(uint32_t *p,unsigned page) {
    if(page==ADJUST_PAGE || (page==SETTINGS_PAGE && live_report.settings.depth==2 &&
       live_report.fields.wheel)) return;
    unsigned point=menu_point(page,live_report.menu.selected);
    int x=point&65535,y=point>>16;
    if(page==CATEGORY || page==SETTINGS_PAGE || page==WB_PAGE || page==MIX_PAGE || page==VIEWS_PAGE ||
       (page==DRIVE_PAGE && x<550)) rect(p,18,y-23,6,46,ORANGE);
    else if(page==SELECT_PAGE) {
        unsigned i=live_report.selector.index;
        if(i==CUSTOM) rect(p,x-38,y+125,76,5,ORANGE);
        else if(!wheel_selector(i) && !numeric_selector(i)) rect(p,43,y-23,6,46,ORANGE);
    } else if(page==MAIN) rect(p,x-40,y+112,80,5,ORANGE);
    else if(page!=PICK) rect(p,x-34,y+(page==HOME?30:50),68,5,ORANGE);
}
#endif
#ifdef GFX_LIVE_PREVIEW
static void sp_disc(uint32_t *p,int cx,int cy,int radius,int inner,uint32_t colour);
static void menu_switch(uint32_t *p,int dx,int y,unsigned enabled,int english);
static void sp_border(uint32_t *p,int x,int y,int w,int h,int thick,uint32_t color);
#include "live/settings_draw.h"
static void adjust_value(uint32_t *p,unsigned k,unsigned row,int x,int y,enum Align align,int tone);
#endif
#include "menu_draw.h"
#include "focus_draw.h"
#ifdef GFX_LIVE_PREVIEW
#include "live/modal.h"
#include "live/shoot_draw.h"
#include "live/selector_draw.h"
#include "live/adjust_draw.h"
#endif

#ifdef GFX_LIVE_PREVIEW
/* Draw both neighbours at their actual positions on the one Q canvas.
   No frame snapshots, alpha planes or reads from the LCD are involved. */
void gfx_pages(uint32_t *p,int offset) {
    struct Pager *g=&live_report.pager;
    clear_screen(p);
    g->drawing=1;
    if(offset<W) {
        g->paint_x=-offset;
        gfx_dashboard(p,screen.values,screen.selected);
    }
    if(offset>0) {
        g->paint_x=W-offset;
        gfx_menu(p,0,0);
    }
    g->paint_x=0;
    g->drawing=0;
    page_indicator(p,offset);
    ++g->frames;
}
#endif
