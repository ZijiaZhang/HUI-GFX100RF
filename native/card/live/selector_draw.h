/* Opaque menu canvas, shared by the 12 Q selectors. The highlight follows
   the native selection. Only a moving scale has a provisional value. */
static unsigned selector_label(unsigned offset) {
    return (gfx_english()?IMG_D_SELECT_0_0:IMG_D_SELECT_1_0)+offset;
}
/* The same indices address parent captions and both sizes of wheel text. */
static unsigned wheel_label(unsigned kind,unsigned row) {
    static const uint8_t starts[SELECT_COUNT]={
        [SIZE]=0,[TIMER]=3,[RANGE_DR]=6,[QUALITY]=10,[FLASH]=17
    };
    return starts[kind]+row;
}
static unsigned option_name(unsigned i,unsigned j) {
    if(wheel_selector(i))
        return (gfx_english()?IMG_D_WHEEL_EN_0:IMG_D_WHEEL_0)+wheel_label(i,j);
    if(i==FILM) return IMG_D_VALUE_0+j;
    return j==7?selector_label(SEL_NONE):IMG_D_TAG_3+j;
}

static void preference_value(uint32_t *p,unsigned action,int x,int y) {
    const struct Shooting *s=&live_report.shot;
    const struct Selector *sel=&live_report.selector;
    unsigned base=gfx_english()?IMG_D_CURRENT_0_0:IMG_D_CURRENT_1_0;
    unsigned id=IMG_D_DASH,touch=touch_row(s->touch);
    if(action==PREF_OVERLAYS) {
        overlay_summary(p,x,y,~s->skip,COMBINED+1);
        return;
    }
    if(action==PREF_PROFILE) {
        if(sel->category==11 && sel->parent[CUSTOM]<8)
            id=base+15+sel->parent[CUSTOM];
    } else if(action==PREF_LEVEL) id=base+13+!!live_report.spirit.custom;
    else if(action==PREF_METER && s->meter<4) id=base+s->meter;
    else if(action==PREF_DRIVE && s->drive<6) id=base+4+s->drive;
    else if(action==PREF_TOUCH && touch<3) id=base+10+touch;
    ink(p,id,x,y,RIGHT,DIM_TEXT);
}

static void selector_value(uint32_t *p,int x,int y,unsigned category,unsigned title) {
    if(category==2) {
        unsigned group=title-menu_starts[1];
        if(group<3) focus_value(p,group,x,y,RIGHT);
        return;
    }
    if(category==COLOR_MENU && title==menu_starts[COLOR_MENU-1]) {
        const struct White *w=&live_report.white;
        unsigned row=white_row(w->type);
        if(row==WB_MANUAL && w->kelvin>=2500 && w->kelvin<=10000) {
            ink(p,sp_label(11),x,y,RIGHT,DIM_TEXT);
            digits(p,x-23,y,SENSITIVITY,w->kelvin,IMG_D_SCALE_0,RIGHT,DIM_TEXT);
        } else if(row<WB_COUNT)
            ink(p,(gfx_english()?IMG_D_WB_0_0:IMG_D_WB_1_0)+row,x,y,RIGHT,DIM_TEXT);
        return;
    }
    const struct Selector *s=&live_report.selector;
    if((s->category&~PARENT_REFRESH)!=category && !live_report.menu.dim) return;
    for(unsigned i=0;i<SELECT_COUNT;++i) {
        if(selectors[i].title!=title) continue;
        unsigned n=selectors[i].count;
        for(unsigned j=0;j<n;++j) {
            unsigned code=live_report.menu.dim && i==s->index?selector_code(i,s->prior):s->parent[i];
            if(selector_code(i,j)!=code) continue;
            if(numeric_selector(i))
                digits(p,x,y,COMP,40-(int)j*(n==13?5:10),IMG_D_SCALE_0,RIGHT,DIM_TEXT);
            else ink(p,option_name(i,j),x,y,RIGHT,DIM_TEXT);
            return;
        }
    }
}
static void selector_scale(uint32_t *p,const struct Selector *s,unsigned n) {
    if(s->preview>=n) { mark(p,IMG_D_DASH,512,278,CENTER); return; }
    int step=n==13?5:10;
    for(unsigned j=0;j<n;++j) {
        int value=40-(int)j*step;
        int x=512+s->offset+((int)j-(int)s->preview)*RULE_STEP;
        if(j==s->preview) digits(p,512,265,COMP,value,IMG_D_BIG_0,CENTER,WHITE_TEXT);
        if(x<48 || x>976) continue;
        int distance=x>512?x-512:512-x;
        int tone=j==s->preview?WHITE_TEXT:GRAY_0+15-distance/38;
        if(!(s->allowed&(1u<<j))) tone=GRAY_0+5;
        int h=value?40:66;
        rect(p,x-1,467-h/2,3,h,j==s->preview?ORANGE:INK);
        if(j+1<n && x<920) rect(p,x+RULE_STEP/2,456,1,22,RULE);
        digits(p,x,552,COMP,value,IMG_D_SCALE_0,CENTER,tone);
        if(j==s->prior && j!=s->preview) sp_disc(p,x,602,4,0,INK);
    }
    for(int j=0;j<9;++j) rect(p,504+j,392+j,17-2*j,1,INK);
}
/* Small identification bands, not colour previews or simulated LUTs.
   Codes keep the stock and filter distinguishable without colour. */
static void film_icon(uint32_t *p,int x,int y,unsigned row,int tone) {
    static const uint32_t band[]={
        0x55bc92,0xcb507e,0xf3a093,0x80a5be,0xe5c477,
        0x788bde,0xb1acdd,0xe1895f,0xebbd93,0x5ab3bf,0x89a198,
        0xffffff,0xffcf52,0xf0645c,0x65ca88,
        0xb0b0b0,0xffcf52,0xf0645c,0x65ca88,0xc1976c
    };
    _Static_assert(COUNT(band)==IMG_D_STOCK_19-IMG_D_STOCK_0+1,"film tags");
    if(row>=COUNT(band)) return;
    ink(p,IMG_D_CARTRIDGE,x,y,CENTER,tone);
    ink(p,IMG_D_STOCK_0+row,x-8,y-4,CENTER,tone);
    uint32_t color=tone==GRAY_0+6?RULE:BLACK|band[row];
    rect(p,x-29,y+9,42,8,color);
}
static void selector_rows(uint32_t *p,const struct Selector *s,unsigned n) {
    unsigned i=s->index;
    int first=s->first,offset=s->offset;
    clip_rows(LIST_TOP,LIST_TOP+LIST_STEP*LIST_ROWS);
    for(int r=offset>0?-1:0;r<LIST_ROWS+(offset<0);++r) {
        unsigned j=first+r;
        if(j>=n) continue;
        int y=LIST_TOP+LIST_STEP*r+LIST_STEP/2+offset;
        int selected=j==s->prior;
        int tone=selected?ON_ACCENT:s->allowed&(1u<<j)?WHITE_TEXT:GRAY_0+6;
        if(selected) rect(p,66,y-LIST_STEP/2,892,LIST_STEP,SELECTION_BG);
        if(j==s->preview && (s->waiting || s->target)) rect(p,68,y-27,5,54,ORANGE);
        film_icon(p,129,y,j,tone);
        ink(p,option_name(i,j),193,y,LEFT,tone);
    }
    int pos=first*LIST_STEP-offset;
    rect(p,982,LIST_TOP+pos*LIST_ROWS/(int)n,4,LIST_ROWS*LIST_ROWS*LIST_STEP/n,0xff888888u);
    clip_rows(0,H);
}

static void selector_tiles(uint32_t *p,const struct Selector *s,unsigned n) {
    unsigned i=s->index;
    for(unsigned j=0;j<n;++j) {
        int x=152+240*(j%4),y=218+260*(j/4);
        int on=s->prior==j,ok=(s->allowed&(1u<<j)) || profile_blank(s,j);
        int tone=on?ON_ACCENT:ok?WHITE_TEXT:GRAY_0+6;
        uint32_t line=ok?INK:0xff565656u;
        if(on) rect(p,x-62,y-50,124,100,SELECTION_BG);
        if(j==s->preview && (s->waiting || s->target)) rect(p,x-34,y+56,68,4,ORANGE);
        if(j<7) {
            sp_disc(p,x,y-16,16,13,line);
            for(int k=0;k<25;++k) {
                int a=0;
                while(a*a+(25-k)*(25-k)<900) ++a;
                rect(p,x-a,y+6+k,3,1,line);
                rect(p,x+a-2,y+6+k,3,1,line);
                if(!k) rect(p,x-a,y+6,2*a+1,2,line);
            }
            rect(p,x-29,y+30,59,2,line);
        } else ink(p,IMG_D_DASH,x,y,CENTER,tone);
        ink(p,option_name(i,j),x,y+94,CENTER,ok?WHITE_TEXT:GRAY_0+6);
        if(profile_blank(s,j))
            ink(p,selector_label(SEL_EMPTY),x,y+135,CENTER,DIM_TEXT);
        else if(!(s->allowed&(1u<<j)) && (s->registered&(1u<<j)))
            ink(p,selector_label(SEL_SAVED),x,y+135,CENTER,WHITE_TEXT);
    }
}
/* A mismatched photo menu must have no active choices. Back is the only
   control and uses the body's Back key, never an unidentified Q tile. */
void unavailable_dialog(uint32_t *p) {
    clear_screen(p);
    mark(p,IMG_D_BACK,44,50,CENTER);
    mark(p,selector_label(SEL_UNAVAILABLE),512,332,CENTER);
}
/* Draw the dimmed parent from menu state. Never sample the LCD. */
static void selector_wheel(uint32_t *p,const struct Selector *s,unsigned n) {
    unsigned i=s->index;
    unsigned row=i==SIZE?1:i==RANGE_DR?COLOR_DR_ROW:0;
    live_report.menu.dim=row+1;
    if(nav.category) gfx_menu(p,nav.category,screen.selected);
    else gfx_dashboard(p,screen.values,screen.selected);
    live_report.menu.dim=0;
    int width=WHEEL_END-WHEEL_X,height=WHEEL_BOTTOM-WHEEL_TOP;
    rect(p,WHEEL_X,WHEEL_TOP,width,height,BLACK);
    sp_border(p,WHEEL_X,WHEEL_TOP,width,height,3,0xff323232);
    if(!s->allowed || s->preview>=n) {
        ink(p,selector_label(SEL_UNAVAILABLE),652,WHEEL_MID,CENTER,DIM_TEXT);
        return;
    }
    rect(p,WHEEL_X+3,WHEEL_MID-WHEEL_STEP/2,width-6,WHEEL_STEP,ORANGE);
    for(unsigned j=0;j<n;++j) {
        int d=((int)j-(int)s->preview)*WHEEL_STEP+s->offset;
        int cy=WHEEL_MID+d;
        int dist=d<0?-d:d;
        int tone=(s->allowed&(1u<<j))?GRAY_0+(dist>174?4:dist>90?9:14):GRAY_0+4;
        int center=(s->allowed&(1u<<j))?ON_WHEEL:GRAY_0+6;
        int cut=WHEEL_MID-WHEEL_STEP/2;
        if(cy<WHEEL_TOP-48 || cy>WHEEL_BOTTOM+48) continue;
        int en=gfx_english();
        unsigned offset=wheel_label(i,j);
        unsigned label=(en?IMG_D_NEAR_EN_0:IMG_D_NEAR_0)+offset;
        unsigned active=(en?IMG_D_ACTIVE_EN_0:IMG_D_ACTIVE_0)+offset;
        clip_rows(WHEEL_TOP+3,cut);
        ink(p,label,652,cy,CENTER,tone);
        clip_rows(cut,cut+WHEEL_STEP);
        ink(p,active,652,cy,CENTER,center);
        clip_rows(cut+WHEEL_STEP,WHEEL_BOTTOM-3);
        ink(p,label,652,cy,CENTER,tone);
    }
    clip_rows(0,H);
    if(s->error) ink(p,sp_label(13),652,624,CENTER,WHITE_TEXT);
}
void selector_dialog(uint32_t *p) {
    struct Selector *s=&live_report.selector;
    unsigned i=s->index;
    if(i>=SELECT_COUNT) return;
    ++s->draws;
    if(wheel_selector(i)) { selector_wheel(p,s,selectors[i].count); return; }
    unsigned title=(gfx_english()?IMG_D_ROW_EN_0:IMG_D_ROW_0)+selectors[i].title;
    modal_heading(p,i==CUSTOM?selector_label(SEL_PROFILES):title);
    if(i==CUSTOM && s->empty==PROFILE_MANUAL && !s->prompt)
        ink(p,selector_label(SEL_UPDATE),902,50,CENTER,WHITE_TEXT);
    if(s->error) ink(p,sp_label(13),512,91,CENTER,DIM_TEXT);
    else if(!s->allowed && !s->empty && !(i==CUSTOM && s->registered))
        ink(p,selector_label(SEL_UNAVAILABLE),512,91,CENTER,DIM_TEXT);
    unsigned n=selectors[i].count;
    if(i==CUSTOM && (s->prompt&7)) {
        mark(p,selector_label(SEL_SAVE_PROMPT),480,266,CENTER);
        mark(p,IMG_D_TAG_3+(s->prompt&7)-1,659,266,LEFT);
        rect(p,528,330,332,90,SELECTION_BG);
        ink(p,selector_label(SEL_CANCEL),331,375,CENTER,WHITE_TEXT);
        ink(p,selector_label(s->prompt&PROFILE_REPLACE?SEL_UPDATE:SEL_SAVE),694,375,CENTER,ON_ACCENT);
    } else if(numeric_selector(i)) selector_scale(p,s,n);
    else if(i==FILM) selector_rows(p,s,n);
    else selector_tiles(p,s,n);
}
