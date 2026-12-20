/* The new fields share their typography, scroll position, controls and
   dimmed popover background with the existing shooting categories. */
#include "catalog.h"

static unsigned settings_caption(unsigned label) {
    return IMG_D_SETTING_0+2*label+!gfx_english();
}
static unsigned settings_heading(unsigned group) {
    return (gfx_english()?IMG_D_LINK_EN_0:IMG_D_LINK_0)+group;
}

#ifdef LIVE_TEST
unsigned settings_test_width(unsigned label,unsigned zh) {
    return masks[IMG_D_SETTING_0+2*label+zh].w;
}
#endif

static void settings_check(uint32_t *p,int x,int y,int checked,int locked) {
    uint32_t color=locked?0xff666666u:INK;
    if(!checked) { sp_border(p,x-25,y-25,50,50,3,color); return; }
    rect(p,x-25,y-25,50,50,color);
    /* Rounded ends and a short left arm, as on the multi-select lists. */
    for(int k=-11;k<=21;k++) {
        int dy=k<0?k:-k;
        rect(p,x-7+k,y+7+dy,6,6,BLACK);
    }
}

static void settings_field(uint32_t *p,unsigned id,int y,int dx,int highlighted) {
    const struct SettingRows *f=&live_report.fields;
    const struct SettingsPanel *s=&live_report.settings;
    const struct SettingItem *it=&setting_items[id];
    unsigned v=f->category==nav.category?f->values[id]:255;
    int locked=v>=it->count || f->locked[id];
    ink(p,settings_caption(it->label),51+dx,y,LEFT,locked?GRAY_0+8:WHITE_TEXT);
    if(v>=it->count) ink(p,IMG_D_DASH,972+dx,y,RIGHT,GRAY_0+8);
    else if(it->style==SETTING_SWITCH) {
        if(!locked) menu_switch(p,dx,y,v==0,gfx_english());
        else {
            unsigned dim=live_report.menu.dim;
            live_report.menu.dim=1;
            menu_switch(p,dx,y,v==0,gfx_english());
            live_report.menu.dim=dim;
        }
    } else if(it->style==SETTING_CHECK) settings_check(p,947+dx,y,v==0,locked);
    else {
        int arrow=it->style==SETTING_LIST;
        unsigned label=setting_options[it->first+v].label;
        ink(p,settings_caption(label),(arrow?917:972)+dx,y,RIGHT,
            locked?GRAY_0+8:highlighted?WHITE_TEXT:DIM_TEXT);
        if(arrow) ink(p,IMG_D_NEXT,960+dx,y,CENTER,DIM_TEXT);
    }
    if(s->error && s->item==id) rect(p,20+dx,y-18,5,36,ORANGE);
}

static void settings_rows(uint32_t *p,const struct SettingsPanel *s,int choices) {
    const struct SettingGroup *g=&setting_groups[s->group];
    const struct SettingItem *it=&setting_items[s->item];
    clear_screen(p);
    mark(p,IMG_D_BACK,42,58,CENTER);
    mark(p,settings_caption(choices?it->label:g->label),512,55,CENTER);
    unsigned n=choices?it->count:g->count;
    int pos=s->pos[choices?2:1];
    if(pos) rect(p,0,SETTINGS_TOP-1,W,1,RULE);
    clip_rows(SETTINGS_TOP,H);
    for(unsigned i=pos/SETTINGS_STEP;i<n;i++) {
        int top=SETTINGS_TOP+(int)i*SETTINGS_STEP-pos;
        if(top>=H) break;
        int y=top+SETTINGS_STEP/2;
        if(choices) {
            int active=i==s->current;
            if(active) rect(p,36,top,952,SETTINGS_STEP,SELECTION_BG);
            ink(p,settings_caption(setting_options[it->first+i].label),512,y,CENTER,
                active?ON_ACCENT:s->enabled[i]?WHITE_TEXT:GRAY_0+7);
        } else {
            int active=live_report.menu.dim==i+1;
            if(active) rect(p,0,top,W,SETTINGS_STEP,0xffb03800u);
            settings_field(p,g->first+i,y,0,active);
        }
    }
    clip_rows(0,H);
}

static void settings_wheel(uint32_t *p,const struct SettingsPanel *s) {
    const struct SettingRows *f=&live_report.fields;
    const struct SettingItem *it=&setting_items[s->item];
    live_report.menu.dim=f->row+1;
    if(f->direct) gfx_menu(p,nav.category,screen.selected);
    else settings_rows(p,s,0);
    live_report.menu.dim=0;
    int w=WHEEL_END-WHEEL_X,h=WHEEL_BOTTOM-WHEEL_TOP;
    rect(p,WHEEL_X,WHEEL_TOP,w,h,BLACK);
    sp_border(p,WHEEL_X,WHEEL_TOP,w,h,3,0xff323232);
    int cut=WHEEL_MID-WHEEL_STEP/2;
    rect(p,WHEEL_X+3,cut,w-6,WHEEL_STEP,ORANGE);
    for(unsigned j=0;j<it->count;++j) {
        int d=((int)j-(int)f->preview)*WHEEL_STEP+f->offset,y=WHEEL_MID+d;
        if(y<WHEEL_TOP-46 || y>WHEEL_BOTTOM+46) continue;
        unsigned option=it->first+j;
        unsigned label=settings_caption(setting_options[option].label);
        int dist=d<0?-d:d;
        int ok=s->enabled[j] || s->current==j;
        int tone=GRAY_0+(ok?(dist>174?5:11):4);
        clip_rows(WHEEL_TOP+3,cut);
        ink(p,label,652,y,CENTER,tone);
        clip_rows(cut,cut+WHEEL_STEP);
        ink(p,IMG_D_MAG_EN_0+option*2+!gfx_english(),652,y,CENTER,ok?ON_WHEEL:GRAY_0+6);
        clip_rows(cut+WHEEL_STEP,WHEEL_BOTTOM-3);
        ink(p,label,652,y,CENTER,tone);
    }
    clip_rows(0,H);
}

void settings_dialog(uint32_t *p) {
    const struct SettingsPanel *s=&live_report.settings;
    if(s->depth==2 && live_report.fields.wheel) settings_wheel(p,s);
    else settings_rows(p,s,s->depth==2);
}
