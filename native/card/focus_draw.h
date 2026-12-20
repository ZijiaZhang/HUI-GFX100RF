/* Use the actual menu cursor for the selected tile. No cached focus setting
   is presented as a camera readback. */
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
void gfx_focus_hub(uint32_t *p) {
    clear_screen(p);
    focus_back(p);
    focus_frame(p,92,628);
#ifdef GFX_LIVE_PREVIEW
    mark(p,shoot_label(13),910,46,RIGHT);
    ink(p,IMG_D_NEXT,954,46,CENTER,DIM_TEXT);
#endif
    focus_title(p,132,0);
    int dx=gfx_shift_x();
    /* One row opens the native Focus Point picker. The bottom two
       groups reflect the separate Fuji face/eye and object controls. */
    for(int i=0;i<4;i++) ink(p,IMG_D_AF_ICON_0+i,224+192*i+dx,232,CENTER,WHITE_TEXT);
    focus_arrow(p,912+dx,232,1);
    rect(p,88,345,848,1,RULE);
    focus_title(p,389,2);
    rect(p,443,432,1,151,RULE);
    mark(p,IMG_D_AF_ICON_4,247+dx,489,CENTER);
    mark(p,gfx_english()?IMG_D_ROW_EN_5:IMG_D_ROW_5,247+dx,568,CENTER);
    for(int i=0;i<3;i++) mark(p,IMG_D_AF_ICON_9+i,579+i*120+dx,489,CENTER);
    mark(p,gfx_english()?IMG_D_OBJECTS_EN:IMG_D_OBJECTS,699+dx,568,CENTER);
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
    for(unsigned j=0;j<n;++j) {
        unsigned i=editor.first+j;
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
