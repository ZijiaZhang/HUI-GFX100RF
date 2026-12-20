#include "limits_values.h"

/* One value formatter for the actual readback and the provisional choice. */
static void adjust_value(uint32_t *p,unsigned k,unsigned row,int x,int y,enum Align align,int tone) {
    unsigned label=gfx_english()?IMG_D_BODY_EN_0:IMG_D_BODY_0;
    if(tone==ON_WHEEL) label=gfx_english()?IMG_D_BODY_ACTIVE_EN_0:IMG_D_BODY_ACTIVE_0;
    if(brightness(k)) {
        int v=(int)row-(k==BODY_LCD?5:7);
        int left=digits(p,x,y,SENSITIVITY,v,IMG_D_CELL_0,align,tone);
        if(v) ink(p,IMG_D_CELL_0+(v<0?11:12),left-2,y,RIGHT,tone);
    } else if(k>=ISO_MAX) {
        unsigned n=limits_value(k-ISO_MAX,row);
        if(!n) ink(p,label+26,x,y,align,tone);
        else if(tone==ON_WHEEL) {
            unsigned symbols[8],used=0,base=IMG_D_BODY_NUMBER_0;
            if(k==ISO_SLOW && row<18) {
                symbols[used++]=base+1;
                symbols[used++]=base+10;
            }
            unsigned unit=1;
            while(unit*10<=n) unit*=10;
            do { symbols[used++]=base+(n/unit)%10; } while((unit/=10));
            if(k==ISO_SLOW && row>=18) symbols[used++]=base+11;
            int width=0;
            for(unsigned i=0;i<used;i++) width+=masks[symbols[i]].w-8;
            x-=width/2;
            for(unsigned i=0;i<used;i++) {
                ink(p,symbols[i],x,y,LEFT,tone);
                x+=masks[symbols[i]].w-8;
            }
        } else if(k==ISO_SLOW && row>=18) {
            int end=align==RIGHT?x:x+(n<10?24:36);
            ink(p,IMG_D_SCALE_14,end,y,RIGHT,tone);
            digits(p,end-21,y,SENSITIVITY,n,IMG_D_CELL_0,RIGHT,tone);
        } else digits(p,x,y,k==ISO_SLOW?SPEED:SENSITIVITY,n,IMG_D_CELL_0,align,tone);
    } else {
        static const uint8_t start[ISO_BANK+1]={
            [BODY_AF_SOUND]=3,[BODY_MF_ASSIST]=7,[BODY_PEAK_COLOR]=11,
            [BODY_PEAK_STRENGTH]=15,[BODY_POWER]=17,[ISO_BANK]=23
        };
        ink(p,label+start[k]+row,x,y,align,tone);
    }
}
void adjust_dialog(uint32_t *p) {
    struct Adjustment *a=&live_report.adjust;
    unsigned k=a->kind,n=a->count;
    if(k>=ADJUST_COUNT || !n || n>32 || a->preview>=n) { unavailable_dialog(p);return; }
    if(brightness(k)) {
        modal_heading(p,(gfx_english()?IMG_D_ADJUST_EN_0:IMG_D_ADJUST_0)+k);
        adjust_value(p,k,a->preview,512,265,CENTER,WHITE_TEXT);
        int cursor=BRIGHT_LEFT+BRIGHT_WIDTH*a->preview/(n-1);
        rect(p,BRIGHT_LEFT,BRIGHT_Y-2,BRIGHT_WIDTH,4,RULE);
        rect(p,BRIGHT_LEFT,BRIGHT_Y-2,cursor-BRIGHT_LEFT,4,ORANGE);
        for(unsigned i=0;i<n;i++) {
            int x=BRIGHT_LEFT+BRIGHT_WIDTH*i/(n-1);
            int height=i==n-6?19:9;
            rect(p,x-1,BRIGHT_Y-height,3,height*2,(a->allowed&(1u<<i))?INK:RULE);
        }
        sp_disc(p,cursor,BRIGHT_Y,23,0,INK);
        sp_disc(p,cursor,BRIGHT_Y,17,0,ORANGE);
        adjust_value(p,k,0,BRIGHT_LEFT+10,522,CENTER,DIM_TEXT);
        adjust_value(p,k,n-1,BRIGHT_LEFT+BRIGHT_WIDTH+10,522,CENTER,DIM_TEXT);
    } else {
        unsigned row=0;
        while(row<category_rows(nav.category) &&
              preference(nav.category,row)!=PREF_ADJUST+k) ++row;
        live_report.menu.dim=row+1;
        gfx_menu(p,nav.category,screen.selected);
        live_report.menu.dim=0;
        int w=WHEEL_END-WHEEL_X,h=WHEEL_BOTTOM-WHEEL_TOP;
        rect(p,WHEEL_X,WHEEL_TOP,w,h,BLACK);
        sp_border(p,WHEEL_X,WHEEL_TOP,w,h,3,0xff323232);
        int cut=WHEEL_MID-WHEEL_STEP/2;
        if(a->allowed) rect(p,WHEEL_X+3,cut,w-6,WHEEL_STEP,ORANGE);
        for(unsigned j=0;j<n;++j) {
            int d=((int)j-(int)a->preview)*WHEEL_STEP+a->offset,y=WHEEL_MID+d;
            if(y<WHEEL_TOP-44 || y>WHEEL_BOTTOM+44) continue;
            int dist=d<0?-d:d;
            int ok=(a->allowed&(1u<<j))!=0;
            int tone=GRAY_0+(ok?(dist>174?5:11):4);
            clip_rows(WHEEL_TOP+3,cut);
            adjust_value(p,k,j,652,y,CENTER,tone);
            clip_rows(cut,cut+WHEEL_STEP);
            adjust_value(p,k,j,652,y,CENTER,ok?ON_WHEEL:GRAY_0+6);
            clip_rows(cut+WHEEL_STEP,WHEEL_BOTTOM-3);
            adjust_value(p,k,j,652,y,CENTER,tone);
        }
        clip_rows(0,H);
    }
    if(!a->allowed) ink(p,selector_label(SEL_UNAVAILABLE),652,615,CENTER,DIM_TEXT);
}
