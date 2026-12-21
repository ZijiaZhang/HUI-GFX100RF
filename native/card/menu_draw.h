/* Included by dashboard.c to share the small font and mask renderer.
 * The touch controller owns navigation and the signed transition offset. */

#if defined(GFX_LIVE_PREVIEW) && defined(GFX_CAMERA_OSD)
#include "live/about.h"
static void about_body(uint32_t *p,int dx,int y,int english) {
    unsigned percent,age;
    int battery=about_battery(&percent,&age) && (percent || age<=4);
    unsigned n=about_cycles();
    if(n!=~0u) {
        int cy=y+(battery?22:0),x=731+dx;
        ink(p,english?IMG_D_CYCLES_EN:IMG_D_CYCLES,338+dx,cy,LEFT,DIM_TEXT);
        /* digits() is limited to five places for exposure values. */
        do {
            ink(p,IMG_D_SCALE_0+n%10,x,cy,RIGHT,DIM_TEXT);
            x-=17;
            n/=10;
        } while(n);
        y-=22;
    }
    if(!battery) return;
    if(percent) {
        int x=338+dx;
        sp_border(p,x,y-12,46,24,2,INK);
        rect(p,x+47,y-5,4,10,INK);
        rect(p,x+4,y-8,(38*percent+99)/100,16,INK);
        digits(p,456+dx,y,SENSITIVITY,percent,IMG_D_SCALE_0,RIGHT,DIM_TEXT);
        ink(p,IMG_D_PERCENT,459+dx,y,LEFT,DIM_TEXT);
    }
    if(age<=4) {
        ink(p,english?IMG_D_AGE_EN:IMG_D_AGE,659+dx,y,RIGHT,DIM_TEXT);
        digits(p,674+dx,y,SENSITIVITY,age,IMG_D_SCALE_0,LEFT,DIM_TEXT);
        ink(p,IMG_D_SCALE_13,702+dx,y,CENTER,DIM_TEXT);
        ink(p,IMG_D_SCALE_4,720+dx,y,CENTER,DIM_TEXT);
    }
}
#endif

static void menu_switch(uint32_t *p,int dx,int y,unsigned enabled,int english) {
    if(enabled>1) return;
#ifdef GFX_LIVE_PREVIEW
    (void)english;
    /* White track outline and thumb, coloured only when switched on. */
    for(int j=-30;j<=30;++j) {
        int k=30;
        while(k*k+j*j>30*30) --k;
        int x=863+dx;
        rect(p,x-k,y+j,80+2*k,1,INK);
        if(j>=-28 && j<=28)
            rect(p,x-k+2,y+j,76+2*k,1,enabled?ORANGE:BLACK);
        rect(p,x+(enabled?79:0)-k,y+j,1+2*k,1,INK);
    }
#else
    enum Symbol on=english?IMG_D_ON_EN:IMG_D_ON;
    enum Symbol off=english?IMG_D_OFF_EN:IMG_D_OFF;
    mark(p,enabled?on:off,873+dx,y,RIGHT);
    ink(p,enabled?IMG_D_ENABLED:IMG_D_DISABLED,938+dx,y,CENTER,
        enabled?ORANGE_TEXT:DIM_TEXT);
#endif
}

static void menu_exposure(uint32_t *p,int x,int y,unsigned field,const unsigned *selected) {
    unsigned index=selected[field-1];
    if(index>=counts[field-1]) return;
    if(field==COMP) {
        /* Manual aperture, speed and sensitivity disable compensation. */
        if(choice(IRIS,selected[0]) && choice(SPEED,selected[1]) &&
           choice(SENSITIVITY,selected[2])) {
            mark(p,gfx_english()?IMG_D_METER:IMG_D_LOCK_ZH,x,y,RIGHT);
            return;
        }
    } else if(!index) {
        mark(p,IMG_D_CELL_AUTO,x,y,RIGHT);
        return;
    }
    digits(p,x,y,field,value(field,index),IMG_D_CELL_0,RIGHT,0);
}

void gfx_menu(uint32_t *p,unsigned category,const unsigned *selected) {
    clear_screen(p);
    int dx=gfx_shift_x();
    int english=gfx_english();
    if(category>=COUNT(menu_starts)) category=0;
    if(!category) {
#ifdef GFX_LIVE_PREVIEW
        if(!live_report.pager.drawing) page_indicator(p,W);
        unsigned caption=english?IMG_D_CAT_EN_0:IMG_D_CAT_0;
        for(int i=0;i<MAIN_COUNT;i++) {
            int x=151+241*(i%4),y=136+196*(i/4);
            mark(p,IMG_D_ICON_0+i,x,y,CENTER);
            mark(p,caption+i,x,y+79,CENTER);
        }
#else
        mark(p,IMG_D_BACK,56,32,CENTER);
        /* The menu is the second page beside the control screen. */
        rect(p,481,24,31,11,RULE);
        rect(p,523,24,14,11,INK);
        rect(p,525,22,10,15,INK);
        unsigned caption=english?IMG_D_CAT_EN_0:IMG_D_CAT_0;
        /* The icon and caption share one 256 x 198 contact region. */
        for(int i=0;i<12;i++) {
            int x=128+256*(i%4)+dx, y=88+198*(i/4);
            mark(p,IMG_D_ICON_0+i,x,y+74,CENTER);
            mark(p,caption+i,x,y+148,CENTER);
        }
#endif
        return;
    }
    unsigned group=category-1;
    unsigned heading=english?IMG_D_HEAD_EN_0:IMG_D_HEAD_0;
    unsigned entry=english?IMG_D_ROW_EN_0:IMG_D_ROW_0;
#ifdef GFX_LIVE_PREVIEW
    unsigned cell=0;
    while(cell<MAIN_COUNT && main_categories[cell]!=category) ++cell;
    if(cell==MAIN_COUNT) return;
    mark(p,IMG_D_BACK,42,58,CENTER);
    mark(p,heading+cell,512,55,CENTER);
    int scroll=live_report.category_y;
    if(scroll) rect(p,0,CATEGORY_TOP-1,W,1,RULE);
    clip_rows(CATEGORY_TOP,H);
    unsigned begin=menu_starts[group];
    unsigned pref=english?IMG_D_PREF_EN_0:IMG_D_PREF_0;
    for(unsigned row=0;row<category_rows(category);++row) {
        const struct CategoryRow *line=&category_layout[category][row];
        int y=line->y-scroll;
        if(y<CATEGORY_TOP-110) continue;
        if(y>H+152) break;
        /* Paint the whole source row once, underneath its own value and
           note. The popover is drawn afterwards, independently of scroll. */
        if(live_report.menu.dim==row+1) {
            int radius=category_radius(category);
            rect(p,0,y-radius,W,radius+category_bottom(category,row),0xffb03800u);
        }
        if(row && line->y-line[-1].y>=155 && !(category==10 && row==1))
            rect(p,51+dx,y-(line->group?152:77),973,2,RULE);
        if(line->group) {
            unsigned section=line->group>=CATALOG_HEADING?
                settings_caption(setting_groups[line->group-CATALOG_HEADING].label):
                (english?IMG_D_GROUP_EN_0:IMG_D_GROUP_0)+line->group-1u;
            ink(p,section,51+dx,y-92,LEFT,GRAY_0+15);
        }
        if(line->note)
            ink(p,(english?IMG_D_NOTE_EN_0:IMG_D_NOTE_0)+line->note-1,
                51+dx,y+CATEGORY_NOTE_Y,LEFT,GRAY_0+11);
        if(y<CATEGORY_TOP-(category==10?110:50) || y>H+50) continue;
        unsigned action=line->action;
        int arrow=category!=11;
        if(action>=PREF_FIELD) {
            settings_field(p,action-PREF_FIELD,y,dx,live_report.menu.dim==row+1);
            continue;
        } else if(action>=PREF_GROUP) {
            if(category==11) mark(p,IMG_D_PREF_ICON_0+row,74+dx,y,CENTER);
            mark(p,settings_heading(action-PREF_GROUP),(category==11?149:51)+dx,y,LEFT);
        } else if(action>=PREF_ADJUST) {
            unsigned k=action-PREF_ADJUST;
            const struct Adjustment *a=&live_report.adjust;
            int ready=a->category==category && (a->loaded&(1u<<k)) && a->values[k]!=~0u;
            unsigned label=(english?IMG_D_ADJUST_EN_0:IMG_D_ADJUST_0)+k;
            ink(p,label,51+dx,y,LEFT,ready?WHITE_TEXT:GRAY_0+8);
            arrow=0;
            if(!ready) ink(p,IMG_D_DASH,972+dx,y,RIGHT,GRAY_0+8);
            else if(toggle_adjustment(k)) menu_switch(p,dx,y,a->values[k],english);
            else {
                unsigned v=a->dragging==k+1?a->position:a->values[k];
                adjust_value(p,k,v,972+dx,y,RIGHT,DIM_TEXT);
                if(brightness(k)) {
                    int cy=y+INLINE_TOP,left=INLINE_LEFT+dx;
                    int length=INLINE_WIDTH*v/(k==BODY_LCD?10:12);
                    rect(p,left,cy-2,INLINE_WIDTH,4,RULE);
                    rect(p,left,cy-2,length,4,ORANGE);
                    sp_disc(p,left+length,cy,23,0,INK);
                }
            }
            if(a->error==k+1) rect(p,22+dx,y-20,5,40,ORANGE);
        } else if(action) {
            unsigned id=action==PREF_OVERLAYS?entry+menu_starts[9]:
                        action==PREF_PROFILE?entry+menu_starts[8]:
                        action==PREF_MOTION?entry+menu_starts[10]:pref+action-1;
            if(category==11) {
                mark(p,IMG_D_PREF_ICON_0+row,74+dx,y,CENTER);
            }
            mark(p,id,(category==11?149:51)+dx,y,LEFT);
            if(action==PREF_MOTION) {
                menu_switch(p,dx,y,!nav.no_motion,english);
                arrow=0;
            } else if(action==PREF_ABOUT) {
#ifdef GFX_CAMERA_OSD
                about_body(p,dx,y,english);
#endif
                ink(p,IMG_D_VERSION,972+dx,y,RIGHT,DIM_TEXT);
            } else preference_value(p,action,(arrow?918:972)+dx,y);
        } else {
            unsigned index=native_row(category,row);
            int locked=category==1 && index==3 && selected &&
                       choice(IRIS,selected[0]) && choice(SPEED,selected[1]) &&
                       choice(SENSITIVITY,selected[2]);
            ink(p,entry+begin+index,51+dx,y,LEFT,locked?GRAY_0+10:WHITE_TEXT);
            if(category==1 && selected) {
                if(locked) arrow=0;
                menu_exposure(p,(arrow?918:972)+dx,y,IRIS+index,selected);
            } else {
                if((category==3 && row<=1) || (category==COLOR_MENU && row==COLOR_DR_ROW) ||
                   category==7 || category==8)
                    arrow=0;
                selector_value(p,(arrow?918:972)+dx,y,category,begin+index);
            }
        }
        if(arrow) for(int j=-15;j<=15;++j)
            rect(p,967+dx-(j<0?-j:j),y+j,6,1,INK);
    }
    clip_rows(0,H);
#else
    mark(p,IMG_D_BACK,56,44,CENTER);
    mark(p,IMG_D_SMALL_0+group,130+dx,44,CENTER);
    mark(p,heading+group,174+dx,44,LEFT);
    rect(p,24,87,976,1,RULE);
    unsigned begin=menu_starts[group],rows=menu_starts[category]-begin;
    for(unsigned row=0;row<rows;++row) {
        int y=136+96*row;
        rect(p,42,y+47,940,1,RULE);
        mark(p,entry+begin+row,56+dx,y,LEFT);
        if(category==10 || (category==11 && !row)) {
            if(selected) menu_switch(p,dx,y,selected[category==10?4:5],english);
        } else if(category==11) {
            enum Symbol factory=english?IMG_D_FACTORY_EN:IMG_D_FACTORY;
            ink(p,row==1?factory:IMG_D_VERSION,976+dx,y,RIGHT,DIM_TEXT);
        } else {
            if(category==1 && selected) menu_exposure(p,915+dx,y,IRIS+row,selected);
            ink(p,IMG_D_NEXT,960+dx,y,CENTER,DIM_TEXT);
        }
    }
    if(rows==1 && category!=10)
        ink(p,english?IMG_D_TIP_EN:IMG_D_TIP,56+dx,226,LEFT,DIM_TEXT);
#endif
}
