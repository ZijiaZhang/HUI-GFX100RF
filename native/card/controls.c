/* Guest touch controls for the GFX100RF photo Q page. */
#include "controls.h"
#include "ring_table.h"
#ifdef GFX_LIVE_PREVIEW
#include "live/preview.h"
#endif

/* The first eight words are shared with display.S. Only these private
   selections are changed. Physical camera settings are never saved here. */
struct Dials {
    volatile uint32_t pair, iris, ev, raw[4], latch;
};
struct Dials dials __attribute__((section(".dials"))) = {0};

static unsigned slot(const struct Interval *table,unsigned n,unsigned value) {
    for(unsigned i=0;i<n;i++)
        if(value>=table[i].lo && value<=table[i].hi) return i+1;
    return 0;
}
static unsigned center(struct Interval v) {return (v.lo+v.hi)/2;}
/* ISO positions are relative to the speed dial. The automatic speed
   position skips an extra detent. Output numbering starts at 1. */
static unsigned offset(unsigned ss) {return ss==16?16:ss-1;}
static unsigned output_to_option(unsigned j) {
    if(j<=17) return 17-j;
    return j==18?255:40-j;
}
static unsigned option_to_output(unsigned option) {return option<=16?17-option:40-option;}
static unsigned effective_pair(void) {
    unsigned pair=dials.pair;
    return pair?pair:((dials.raw[2]<<16)|dials.raw[1]);
}
void read_choices(unsigned *sel) {
    unsigned pair=effective_pair();
    unsigned f=slot(table_F,18,dials.iris?dials.iris:dials.raw[0]);
    unsigned ss=slot(table_SS,16,pair&65535);
    unsigned iso=slot(table_ISO,23,pair>>16);
    unsigned ev=slot(table_EV,20,dials.ev?dials.ev:dials.raw[3]);
    sel[0]=f==18?0:f && f<=16?f:255;
    sel[1]=ss==16?0:ss>=3?ss-2:255;
    sel[2]=ss && iso?output_to_option(1+(iso-1+offset(ss))%23):255;
    sel[3]=ev>=2?20-ev:255;
}
static void set_option(unsigned field,unsigned i) {
    if(field==IRIS && i<17) {
#ifdef GFX_LIVE_PREVIEW
        exposure_change(field,i);
#endif
        dials.iris=center(table_F[i?i-1:17]);
    }
    else if(field==COMP && i<19) dials.ev=center(table_EV[19-i]);
    else if((field==SPEED && i<14) || (field==SENSITIVITY && i<22)) {
        unsigned pair=effective_pair();
        unsigned s=slot(table_SS,16,pair&65535);
        unsigned r=slot(table_ISO,23,pair>>16);
        if(!s || !r) return;
        unsigned j=1+(r-1+offset(s))%23;
        if(field==SPEED) {
#ifdef GFX_LIVE_PREVIEW
            exposure_change(field,i);
#endif
            s=i?i+2:16;
        }
        else j=option_to_output(i);
        r=1+(j-1+23-offset(s))%23;
        unsigned next=(center(table_ISO[r-1])<<16)|center(table_SS[s-1]);
        __atomic_store_n(&dials.pair,next,__ATOMIC_RELEASE);
    } else return;
    screen.last_setting=field;
    screen.last_index=i;
    ++screen.applied;
}
static void route(unsigned x,unsigned y) {
    screen.to_x=x; screen.to_y=y;
    screen.held=1;
    ++screen.remapped;
}
struct Navigation nav __attribute__((section(".nav"))) = {0};
static int locked(void) {
    unsigned *s=screen.selected;
    return s[0] && s[0]!=255 && s[1] && s[1]!=255 && s[2] && s[2]!=255;
}
static void invalidate(void);
#ifdef GFX_LIVE_PREVIEW
#include "live/pager.h"
#include "live/physical.h"
static void open_grid(void) {
    editor.hub=nav.category=screen.field=0;
    nav.grid=1;
    invalidate();
}
#else
/* Navigation uses the native modal open/back sequence to request a fresh
   canvas. It never commits the size tile's value or simulates a swipe. */
static void open_grid(void) {
    editor.hub=0;
    nav.grid=1;
    nav.next=0;
    screen.field=0;
    route(384,305);
}
static void grid_contact(unsigned x, unsigned y) {
    if(y<88 && x>=120) return;
    unsigned choice=y<88?0:1+(y-88)/198*4+x/256;
    nav.next=choice<=11?choice:0;
    route(64,40);
}
#endif
#ifdef GFX_LIVE_PREVIEW
/* Keep photo Q as the owner. The physical slots and their touch strips
   may differ between custom Q layouts and AF modes. */
static void focus_open(unsigned group) {
    unsigned row=focus_choice(group);
    live_report.af=(struct FocusInput){.group=group,.first=row==5?1u:row==6?2u:0u};
    live_report.shot.modal=FOCUS;
    live_report.focus_delay=0;
    invalidate();
}
static void focus_select(unsigned row) {
    struct FocusInput *a=&live_report.af;
    if(a->pending==row+1) return;
    a->error=a->age=a->sent=live_report.focus_delay=0;
    __atomic_store_n(&a->pending,row+1,__ATOMIC_RELEASE);
    invalidate();
}
#endif
static void category_contact(unsigned x, unsigned y) {
    if(nav.category==2
#ifdef GFX_LIVE_PREVIEW
       && editor.hub
#endif
    ) {
        if(y<92 && x<250) {
            if(editor.hub) {
#ifdef GFX_LIVE_PREVIEW
                live_report.af.pending=live_report.af.error=0;
#endif
                editor.hub=nav.category=0;
                invalidate();
            } else open_grid();
        } else if(y>=92 && y<345 && x>=50 && x<974) {
            nav.routed|=1u<<1;
#ifdef GFX_LIVE_PREVIEW
            if(y>=166 && x>=128 && x<896) {
                live_report.af.group=0;
                focus_select((x-128)/192);
            } else focus_open(0);
#else
            route(384,181);
#endif
        } else if(y>=421 && y<628 && x>=50 && x<974) {
            nav.routed|=1u<<(x<444?13:14);
#ifdef GFX_LIVE_PREVIEW
            focus_open(x<444?1:2);
#else
            route(x<444?384:640,551);
#endif
        }
        return;
    }
    if(y<88) {
        if(x<120) open_grid();
        return;
    }
    unsigned c=nav.category;
#ifdef GFX_LIVE_PREVIEW
    if(y<CATEGORY_TOP) return;
    unsigned row=category_hit(c,(int)y+live_report.category_y);
    if(row>=category_rows(c)) return;
    unsigned action=preference(c,row);
    if(action) {
        if(action>=PREF_FIELD) settings_open_item(action-PREF_FIELD,row);
        else if(action>=PREF_GROUP) settings_open_group(action-PREF_GROUP);
        else if(action>=PREF_ADJUST) adjust_open(action-PREF_ADJUST);
        else if(action==PREF_MOTION) { nav.no_motion^=1; invalidate(); }
        else if(action==PREF_PROFILE) {
            if(!selector_disabled(selectors[CUSTOM].slot)) {
                nav.routed|=1;
                route(128,181);
            }
        }
        return;
    }
    if(c==10 || c==11) return;
    row=native_row(c,row);
#else
    unsigned row=(y-88)/96;
#endif
    if(c<1 || c>11) return;
    if(c==1) {
        if(row>=4) return;
        if(row==3 && locked()) return;
        screen.field=row+1;
        route(384,305);
        return;
    }
#ifndef GFX_LIVE_PREVIEW
    if(c==10 || c==11) {
        if(row) return;
        if(c==10) nav.hide_badge^=1;
        else nav.no_motion^=1;
        open_grid();
        return;
    }
#endif
    /* Default GFX100RF photo Q slots A..P. Empty rows are inert. */
    static const unsigned char tiles[8][4]={
        {2,14,15}, {7,6,5}, {4}, {8,11,12}, {3,9,10}, {13}, {16}, {1}
    };
#ifdef GFX_LIVE_PREVIEW
    /* The seven Color rows follow the original WB, Film and Tone entries.
       Keep physical slot numbers independent of the new menu positions. */
    unsigned tile;
    if(c==COLOR_MENU && row) {
        if(row>SHADOW-FILM+1) return;
        tile=selectors[FILM+row-1].slot+1;
    } else tile=row<4 && c<=9?tiles[c-2][row]:0;
#else
    unsigned tile=row<4 && c<=9?tiles[c-2][row]:0;
#endif
    if(!tile) return;
#ifdef GFX_LIVE_PREVIEW
    if(c==2) {
        if(row<3) {
            nav.routed|=1u<<(tile-1);
            focus_open(row);
        }
        return;
    }
    if(selector_disabled(tile-1)) return;
#endif
    static const unsigned centers[]={181,305,428,551};
    nav.routed|=1u<<(tile-1);
    route(128+256*((tile-1)%4),centers[(tile-1)/4]);
}
struct Editor editor __attribute__((section(".editor")))={0};

void slider_begin(unsigned field) {
    unsigned i=screen.selected[field-1];
    editor.tracking=editor.moved=editor.offset=0;
    editor.preview=i<steps(field)?i:255;
    editor.active=field;
}

/* Send at most one outstanding request to the display task. Reuse the
   active LCD output only. The touch task never enters the renderer. */
static void invalidate(void) {
#ifdef GFX_CAMERA_OSD
    extern int stock_post_frame(uintptr_t output,unsigned layer,uintptr_t callback);
    uintptr_t output=*(volatile uintptr_t *)0x20f0ff8;
    if(output!=0x1cc83f8 && output!=0x1cc8410 && output!=0x1cc8428) {
        ++editor.errors;
        return;
    }
    if(__atomic_exchange_n(&editor.queued,1,__ATOMIC_ACQ_REL)) return;
    ++editor.requests;
    if(stock_post_frame(output,1,0)) {
        __atomic_store_n(&editor.queued,0,__ATOMIC_RELEASE);
        ++editor.errors;
    }
#endif
}

#ifdef GFX_LIVE_PREVIEW
void live_refresh(void) { invalidate(); }
#endif
static void slider_down(unsigned x,unsigned y) {
    unsigned field=screen.field;
    if(!steps(field) || editor.active!=field) return;
    if(y>=HEADER) {
        editor.start=editor.preview<steps(field)?editor.preview:0;
        editor.moved=0;
        editor.tracking=1;
        return;
    }
#ifdef GFX_LIVE_PREVIEW
    if((field==IRIS || field==SPEED) && x<250) exposure_cancel();
    if(live_report.pager.dial) {
        if(x<250) {
            live_report.pager.dial=screen.field=0;
            invalidate();
        }
        return;
    }
#endif
    if(x<250) route(64,40);
}

static void slide(unsigned x,unsigned y,unsigned pressed) {
    if(!editor.tracking || screen.page!=PICK || editor.active!=screen.field) return;
    int dx=(int)screen.last_x-(int)x;
    int pos;
    if(pressed) {
        if(x>=1024 || y>=682) return;
        if(!editor.moved && dx>-18 && dx<18) {
            int dy=(int)screen.last_y-(int)y;
            if(dy>35 || dy<-35) editor.tracking=0;
            return;
        }
        editor.moved=1;
        ++editor.motions;
        pos=(int)editor.start*STEP_PX+dx;
    } else {
        /* Lift coordinates are not reliable on every panel. Snap the
           last pressed sample, or choose the label under a short tap. */
        editor.tracking=0;
        if(editor.moved) {
            ++editor.slides;
            pos=(int)editor.preview*STEP_PX;
        } else {
            if(screen.last_y<SCALE_TOP || screen.last_y>615) return;
            ++editor.ticks;
            pos=(int)editor.start*STEP_PX+(int)screen.last_x-TICK_CENTER;
        }
    }
    int end=((int)steps(editor.active)-1)*STEP_PX;
    if(pos<0) pos=0;
    if(pos>end) pos=end;
    unsigned preview=(pos+STEP_PX/2)/STEP_PX;
    int shift=pressed?(int)preview*STEP_PX-pos:0;
    int changed=editor.preview!=preview || editor.offset!=shift;
    editor.preview=preview;
    editor.offset=shift;
    /* One detent per completed gesture. Crossing AUTO can dismiss Q, so
       never submit intermediate values while the finger is still down.
       Never forward the lift (or a synthetic Back) to live view. */
    if(!pressed && (editor.active!=COMP || !locked()))
        set_option(editor.active,preview);
    if(changed || !pressed) invalidate();
}
static void focus_contact(unsigned x,unsigned y) {
#ifdef GFX_LIVE_PREVIEW
    if(live_report.shot.modal!=FOCUS) return;
    struct FocusInput *a=&live_report.af;
    if(y<HEADER && x<250) {
        live_report.shot.modal=a->pending=a->error=0;
        invalidate();
    } else if(y>=STRIP_TOP && y<STRIP_BOTTOM) {
        unsigned key=focus_key(a->group),col=focus_hit(key,x,y);
        if(col<focus_visible(key)) focus_select(a->first+col);
        else if(key==AF_SUBJECT) {
            if(x<STRIP_LEFT && a->first) --a->first;
            if(x>=STRIP_LEFT+STRIP_W && a->first<2) ++a->first;
            invalidate();
        }
    }
#else
    if(y<HEADER) {
        if(x<250) route(64,40);
        return;
    }
    unsigned item=screen.item;
    if(y<STRIP_TOP || y>=STRIP_BOTTOM) return;
    if(item==AF_SUBJECT && (x<STRIP_LEFT || x>=STRIP_LEFT+STRIP_W)) {
        /* Native arrows move the real cursor, including the two choices
           outside the window. Never write to the menu or a setting. */
        route(x<STRIP_LEFT?64:963,498);
        return;
    }
    unsigned col=focus_hit(item,x,y);
    unsigned choice=editor.first+col;
    if(col>=focus_visible(item) || choice>=focus_count(item)) return;
    static const unsigned centers[]={179,345,512,680,845};
    editor.requested=choice;
    editor.last_item=item;
    editor.valid=1;
    ++editor.picks;
    route(centers[col],item==AF_AREA?205:498);
#endif
}
#ifdef GFX_LIVE_PREVIEW
/* Focus, category and Back taps previously forwarded the press before
   its direction was known. Defer both edges together after a clean lift. */
void menu_tap(unsigned x,unsigned y) {
    if(screen.page==CATEGORY) {
        if(shoot_start(x,y)) { shoot_move(x,y,0); return; }
        category_contact(x,y);
    } else if(screen.page==FOCUS) focus_contact(x,y);
    else if(screen.page==PICK || screen.page==SPIRIT_PAGE) {
        screen.last_x=x;screen.last_y=y;
        if(live_start(x,y)) live_move(x,y,0);
        else if(screen.page==PICK) slider_down(x,y);
    }
    if(screen.held==1) menu_defer(screen.to_x,screen.to_y);
}
#endif
static void down(unsigned x,unsigned y) {
    ++screen.touches;
    editor.origin=screen.page;
    editor.switched=0;
    screen.last_x=x; screen.last_y=y;
#ifdef GFX_LIVE_PREVIEW
    struct MenuInput *m=&live_report.menu;
    m->focus_page=0;
    /* The camera may be between Q and idle after an exposure mode change.
       Consume both touch edges here. Never route a Back tap to live AF. */
    struct ExposureReturn *r=&live_report.exposure_return;
    if(screen.page==PICK && (screen.field==IRIS || screen.field==SPEED) &&
       (screen.mode==8 || (__atomic_load_n(&r->program,__ATOMIC_ACQUIRE) &&
                           r->field==screen.field && r->seen))) {
        if(x<250 && y<HEADER) r->back=1;
        editor.tracking=0;
        screen.held=2;
        return;
    }
    if((m->target || m->hold) &&
       !(m->hold && (screen.page==SELECT_PAGE || screen.page==WB_PAGE) && m->page!=screen.page)) {
        screen.held=2; return;
    }
    if(live_report.pager.remaining && (screen.page==HOME || screen.page==MAIN)) {
        page_begin();
        return;
    }
    if(screen.page==ADJUST_PAGE) { adjust_down(); return; }
    if(screen.page==SETTINGS_PAGE) { settings_down(y); return; }
    if(screen.page==SELECT_PAGE) {
        selector_down(x,y);
        return;
    }
    if(live_start(x,y)) return;
    /* Keep horizontal adjustments on the scale. Only the title and
       narrow left edge of the exposure picker start a Back gesture. */
    if((screen.page==PICK && ((y<HEADER && x>=250) || (y>=HEADER && x<36))) ||
       (screen.page==SPIRIT_PAGE && y<200)) {
        m->group=nav.category;
        m->kind=MENU_SWIPE;
        screen.held=9;
        return;
    }
    if(screen.page==CATEGORY || screen.page==FOCUS) {
        m->group=nav.category;
        m->kind=MENU_TAP;
        if(screen.page==CATEGORY && !editor.hub && y>=CATEGORY_TOP) {
            if(scroll_begin(CATEGORY,y)) m->kind=MENU_SCROLL;
        } else if(scroll_active()) scroll_cancel();
        screen.held=9;
        return;
    }
    if(shoot_start(x,y)) return;
    if(screen.page==WB_PAGE) {
        struct White *w=&live_report.white;
        screen.held=2;
        if(w->busy) return;
        if((w->target || w->hold || m->hold) && y<96 && x<220) {
            w->target=w->edit=0;
            screen.held=5;
            w->axis=4;
            return;
        }
        if(w->hold) return;
        if(scroll_active() && (y<96 || x>=WB_SPLIT)) {
            scroll_cancel();
            invalidate();
        }
        if(y<96 && x<220) {
            w->target=w->edit=0;
            route(64,40);
        } else if(!w->target && y>=96 && x<1024 && y<682) {
            screen.held=5;
            w->axis=x<WB_SPLIT?0:x<805?1:2;
            w->origin=w->first;
            w->moved=!w->axis && scroll_begin(WB_PAGE,y);
            w->start=w->axis==2?w->tint:w->temperature?w->temperature:(int)w->kelvin;
            if(w->axis==1 && (w->start<2500 || w->start>10000)) w->start=5500;
        }
        return;
    }
    if(screen.page==SPIRIT_PAGE) {
        struct Spirit *s=&live_report.spirit;
        screen.held=2;
        if(y>=200 && y<387 && x>=280 && x<=744) s->custom=x>=512;
        else if(s->custom && x>=381 && x<643 && y>=402 && y<489) {
            if(spirit_pose(s->zero,0)) {
                s->valid=1;
                ++s->calibrations;
            }
        } else return;
        invalidate();
        return;
    }
#endif
    /* A contact started on the stock screen belongs to it until release. */
    if(screen.page==PASS) {screen.held=3;return;}
    /* An inactive dashboard area cannot activate a hidden Q menu tile. */
    screen.held=2;
    if(x>=1024 || y>=682) return;
#ifdef GFX_LIVE_PREVIEW
    if(screen.page==MAIN || (screen.page==HOME &&
        (y<58 || (y<164 && x>=312) || (y>=164 && y<411) ||
         (y>=411 && y<564 && x<665) || (y>=564 && x>=710)))) {
        page_begin();
        return;
    }
#else
    if(screen.page==MAIN) {grid_contact(x,y);return;}
#endif
    if(screen.page==CATEGORY) {category_contact(x,y);return;}
    if(screen.page==PICK) {slider_down(x,y);return;}
    if(screen.page==FOCUS) {focus_contact(x,y);return;}
    screen.field=0;
    if(x>=18 && x<142 && y>=58 && y<161) route(896,181);
    else if(x>=148 && x<311 && y>=58 && y<161) {
#ifdef GFX_LIVE_PREVIEW
        focus_open(0);
#else
        route(384,181);
#endif
    }
    else if(x>=312 && x<444 && y>=58 && y<161) {
        nav.category=2;
        editor.hub=1;
        invalidate();
    }
    else if(x>=665 && x<1005 && y>=414 && y<483) {
#ifdef GFX_LIVE_PREVIEW
        if(selector_disabled(selectors[FILM].slot)) return;
#endif
        route(896,305);
    } else if(x>=820 && x<1005 && y>=487 && y<555) {
#ifdef GFX_LIVE_PREVIEW
        if(selector_disabled(selectors[SIZE].slot)) return;
#endif
        route(384,305);
    }
    else if(x>=445 && x<710 && y>=564) route(64,40);
    else if(x>=710 && x<1005 && y>=564) open_grid();
    else {
        unsigned f=0;
        if(x>=445 && y>=57 && y<164) f=SENSITIVITY;
        else if(y>=164 && y<411) f=x<512?IRIS:SPEED;
        else if(y>=411 && y<563 && x<554 && !locked()) f=COMP;
        if(f) {
            screen.field=f;
            /* Use the normal Q modal lifecycle, retaining the stock Back action. */
            route(384,305);
        }
    }
}
#ifndef GFX_LIVE_PREVIEW
/* HOME and MAIN use the same native open / back actions as a tap.
   A horizontal gesture across the large values changes the destination
   of the current action, never generates a second touch. */
static void page_swipe(unsigned x,unsigned y) {
    if(editor.switched || x>=1024 || y>=682) return;
    int dx=(int)x-(int)screen.last_x,dy=(int)y-(int)screen.last_y;
    if(dy>95 || dy<-95) return;
    if(editor.origin==HOME && dx<=-132 && screen.field && screen.to_x==384 && screen.to_y==305) {
        editor.switched=1;
        screen.field=0;
        nav.grid=1;
        nav.next=0;
        if(screen.page==PICK) invalidate();
    } else if(editor.origin==MAIN && dx>=132 && screen.to_x==64 && screen.to_y==40) {
        editor.switched=1;
        nav.next=0;
        if(screen.page==CATEGORY) {
            nav.category=0;
            invalidate();
        }
    }
}
#endif
void gfx_contact(void *contact) {
    uint8_t *packet=contact;
    if(!packet) return;
    uint16_t *xy=(uint16_t *)(void *)(packet+6);
    unsigned pressed=packet[4]&128;
#ifdef GFX_LIVE_PREVIEW
    unsigned first=pressed && !screen.held;
#endif
    if(pressed && !screen.held) down(xy[0],xy[1]);
#ifdef GFX_LIVE_PREVIEW
    /* Only intercepted contacts need reporting. Stock receives held=1/3.
       Ignore identical scans and panel jitter, but count slow drags too. */
    if(pressed && nav.covered && editor.origin!=PASS && screen.held!=1 &&
       screen.held!=3 && xy[0]<1024 && xy[1]<682) {
        struct MenuActivity *a=&live_report.activity;
        if(first || xy[0]+3u-a->x>6 || xy[1]+3u-a->y>6) {
            a->x=xy[0]; a->y=xy[1];
            menu_activity();
        }
    }
#endif
    if(screen.held==1) {
#ifndef GFX_LIVE_PREVIEW
        if(pressed) page_swipe(xy[0],xy[1]);
#endif
        xy[0]=(uint16_t)screen.to_x; xy[1]=(uint16_t)screen.to_y;
#ifdef GFX_LIVE_PREVIEW
    } else if(screen.held==SETTINGS_CONTACT) {
        settings_move(xy[0],xy[1],pressed);
        packet[4]&=127;
    } else if(screen.held==ADJUST_CONTACT) {
        adjust_move(xy[0],xy[1],pressed);
        packet[4]&=127;
    } else if(screen.held==9) {
        menu_drag(xy[0],xy[1],pressed);
        packet[4]&=127;
    } else if(screen.held==PAGE_CONTACT) {
        page_move(xy[0],xy[1],pressed);
        packet[4]&=127;
    } else if(screen.held==7) {
        selector_move(xy[0],xy[1],pressed);
        packet[4]&=127;
    } else if(screen.held==6) {
        shoot_move(xy[0],xy[1],pressed);
        packet[4]&=127;
    } else if(screen.held==5) {
        white_move(xy[0],xy[1],pressed);
        packet[4]&=127;
    } else if(screen.held==4) {
        live_move(xy[0],xy[1],pressed);
        packet[4]&=127;
#endif
    } else if(screen.held==2) {
        slide(xy[0],xy[1],pressed);
        packet[4]&=127;
    }
    if(!pressed) {
        if(screen.held) ++screen.releases;
        screen.held=0;
    }
}
