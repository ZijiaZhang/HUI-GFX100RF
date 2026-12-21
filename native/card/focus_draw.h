/* The picker follows the native cursor. Parent pages show the applied settings. */
static void focus_title(uint32_t *p,int y,unsigned index) {
    mark(p,(gfx_english()?IMG_D_ROW_EN_4:IMG_D_ROW_4)+index,W/2,y,CENTER);
}
static void focus_back(uint32_t *p) {
    mark(p,IMG_D_BACK,56,46,CENTER);
#ifndef GFX_LIVE_PREVIEW
    mark(p,gfx_english()?IMG_D_BACK_EN:IMG_D_RETURN,91,46,LEFT);
#endif
}
static void focus_arrow(uint32_t *p,int x,int y,int direction) {
    for(int j=-16;j<=16;j++) {
        int k=j<0?-j:j;
        rect(p,x+direction*(8-k)-2,y+j,5,1,INK);
    }
}
static void focus_frame(uint32_t *p,int top,int bottom) {
    rect(p,50,top,924,1,RULE);
    rect(p,50,bottom,924,1,RULE);
    rect(p,50,top,1,bottom-top,RULE);
    rect(p,973,top,1,bottom-top,RULE);
}
#ifdef GFX_LIVE_PREVIEW
static void focus_value(uint32_t *p,unsigned group,int x,int y,enum Align side) {
    static const unsigned char base[]={0,4,9};
    unsigned row=focus_choice(group);
    unsigned labels=gfx_english()?IMG_D_AF_NAME_EN_0:IMG_D_AF_NAME_0;
    if(side==RIGHT) labels=gfx_english()?IMG_D_AF_VALUE_EN_0:IMG_D_AF_VALUE_0;
    ink(p,row==~0u?IMG_D_DASH:labels+base[group]+row,x,y,side,DIM_TEXT);
}
static void focus_feedback(uint32_t *p,int x,int y) {
    if(live_report.af.error) ink(p,sp_label(13),x,y,CENTER,WHITE_TEXT);
    else if(live_report.af.pending) mark(p,IMG_D_DASH,x,y,CENTER);
}
#endif
void gfx_focus_hub(uint32_t *p) {
    clear_screen(p);
    focus_back(p);
    focus_frame(p,92,628);
#ifdef GFX_LIVE_PREVIEW
    mark(p,shoot_label(13),580,46,LEFT);
    unsigned touch=touch_row(live_report.shot.touch);
    ink(p,touch<3?shoot_label(14+touch):IMG_D_DASH,910,46,RIGHT,DIM_TEXT);
    ink(p,IMG_D_NEXT,954,46,CENTER,DIM_TEXT);
    focus_feedback(p,207,132);
#endif
    focus_title(p,132,0);
    int dx=gfx_shift_x();
    /* One row opens the native Focus Point picker. The bottom two
       groups reflect the separate Fuji face/eye and object controls. */
    for(unsigned i=0;i<4;i++) {
        int x=224+192*(int)i+dx;
#ifdef GFX_LIVE_PREVIEW
        int selected=focus_choice(0)==i;
        if(selected) rect(p,x-63,177,126,110,SELECTION_BG);
        ink(p,IMG_D_AF_ICON_0+i,x,232,CENTER,selected?ON_ACCENT:WHITE_TEXT);
        ink(p,(gfx_english()?IMG_D_AF_NAME_EN_0:IMG_D_AF_NAME_0)+i,x,309,CENTER,
            selected?WHITE_TEXT:DIM_TEXT);
#else
        mark(p,IMG_D_AF_ICON_0+i,x,232,CENTER);
#endif
    }
    focus_arrow(p,912+dx,232,1);
    rect(p,88,345,848,1,RULE);
    focus_title(p,389,2);
    rect(p,443,432,1,151,RULE);
#ifdef GFX_LIVE_PREVIEW
    unsigned face=focus_choice(1),subject=focus_choice(2);
    mark(p,IMG_D_AF_ICON_4+(face<4?face:0),247+dx,483,CENTER);
    mark(p,gfx_english()?IMG_D_ROW_EN_5:IMG_D_ROW_5,247+dx,554,CENTER);
    focus_value(p,1,247+dx,600,CENTER);
    if(subject<6) mark(p,IMG_D_AF_ICON_9+subject,699+dx,483,CENTER);
    else for(int i=0;i<3;i++) mark(p,IMG_D_AF_ICON_9+i,579+i*120+dx,483,CENTER);
    mark(p,gfx_english()?IMG_D_OBJECTS_EN:IMG_D_OBJECTS,699+dx,554,CENTER);
    focus_value(p,2,699+dx,600,CENTER);
#else
    mark(p,IMG_D_AF_ICON_4,247+dx,489,CENTER);
    mark(p,gfx_english()?IMG_D_ROW_EN_5:IMG_D_ROW_5,247+dx,568,CENTER);
    for(int i=0;i<3;i++) mark(p,IMG_D_AF_ICON_9+i,579+i*120+dx,489,CENTER);
    mark(p,gfx_english()?IMG_D_OBJECTS_EN:IMG_D_OBJECTS,699+dx,568,CENTER);
#endif
    focus_arrow(p,395+dx,489,1);
    focus_arrow(p,912+dx,489,1);
}
void gfx_focus(uint32_t *p,unsigned item,unsigned selected) {
    unsigned n=focus_visible(item),base=item==AF_AREA?0:item==AF_FACE?4:9;
    if(!n) return;
    clear_screen(p);
    focus_back(p);
    focus_frame(p,144,533);
    focus_title(p,197,base==0?0:base==4?1:2);
    unsigned names=gfx_english()?IMG_D_AF_NAME_EN_0:IMG_D_AF_NAME_0;
#ifdef GFX_LIVE_PREVIEW
    unsigned first=live_report.af.first;
    focus_feedback(p,512,582);
#else
    unsigned first=editor.first;
#endif
    for(unsigned j=0;j<n;++j) {
        unsigned i=first+j;
        if(i>=focus_count(item)) break;
        int x=STRIP_LEFT+(2*j+1)*STRIP_W/(2*n);
#ifdef GFX_LIVE_PREVIEW
        if(i==selected) rect(p,x-63,260,126,110,SELECTION_BG);
        ink(p,IMG_D_AF_ICON_0+base+i,x,315,CENTER,i==selected?ON_ACCENT:WHITE_TEXT);
#else
        if(i==selected) rect(p,x-63,260,126,110,ORANGE);
        ink(p,IMG_D_AF_ICON_0+base+i,x,315,CENTER,i==selected?INVERTED_TEXT:WHITE_TEXT);
#endif
        mark(p,names+base+i,x,411,CENTER);
    }
    if(item==AF_SUBJECT) {
        focus_arrow(p,74,316,-1);
        focus_arrow(p,950,316,1);
        for(unsigned k=0;k<7;++k) rect(p,427+25*k,483,19,4,k==selected?ORANGE:RULE);
    }
}
