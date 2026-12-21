/* Touch starts on a visible control, never on a framebuffer colour. Reuse
   the 1.14 Q press lifecycle, including the camera's own menu permissions. */
#include "preview.h"
#include "../controls.h"

enum { EDGE_IN=1, EDGE_OUT, GAIN, BALANCE, DRAG, CALIBRATION };
enum { Q_LINE=0xf000a, Q_SAMPLES=12, WAIT_ROOT=380 };
extern unsigned stock_switch(unsigned line);
extern void stock_gesture(unsigned event,const unsigned *points);

static int in_menu(void) {
    return live_word(0x28e50ac)==49 && live_word(0x28e97c8)==44;
}

#include "metering.h"
#include "drive.h"
#include "exposure_value.h"
#include "shooting.h"
#include "exposure_return.h"

static unsigned touch_target(unsigned x,unsigned y) {
    if(x>=1024 || y>=682) return 0;
    if(screen.page==SPIRIT_PAGE && in_menu()) {
        if((x<170 && y<115) || x<174 || x>850 || y<120 || y>520)
            return EDGE_OUT;
        return 0;
    }
    if(screen.page==PICK && live_report.input.direct && x<250 && y<HEADER && in_menu())
        return EDGE_OUT;
    if(screen.page==HOME || screen.page==MAIN || screen.page==CATEGORY)
        return y>=649 && in_menu()?EDGE_OUT:0;
    if(screen.page!=PASS || !live_lcd()) return 0;
    unsigned visible=__atomic_load_n(&live_report.input.targets,__ATOMIC_ACQUIRE);
    unsigned display=live_word(0x2849518);
    if(y<40 && (display==8 || display==2)) return EDGE_IN;
    if(display!=8) return 0;
    unsigned graph=__atomic_load_n(&live_report.view.shown,__ATOMIC_ACQUIRE);
    if(graph && x-(graph&65535)<GRAPH_W && y-(graph>>16)<GRAPH_H) return DRAG;
    if((visible&0xffff) && x+20>=(visible&0xffff) && x<1015 && y>=55 && y<123)
        return GAIN;
    if((live_layers(live_report.view.preset)&16) && x<110 && y>=48 && y<162)
        return CALIBRATION;
    if((visible>>16) && x<100 && y>=55 && y<155) return BALANCE;
    return 0;
}

int live_start(unsigned x,unsigned y) {
    struct LiveInput *p=&live_report.input;
    unsigned action=touch_target(x,y);
    if(!action) return 0;
    if(action==DRAG) {
        struct Guides *v=&live_report.view;
        v->origin=v->shown;
        v->start=v->ticks;
    }
    screen.held=4;
    p->action=action;
    p->origin=screen.page;
    p->moved=screen.page==PICK || screen.page==SPIRIT_PAGE;
    if(screen.page==CATEGORY) {
        live_report.menu.group=nav.category;
        if(scroll_active()) { scroll_cancel(); p->moved=2; }
    }
    return 1;
}

void live_move(unsigned x,unsigned y,int down) {
    struct LiveInput *p=&live_report.input;
    unsigned a=p->action;
    if(!a) return;
    if(a==DRAG) {
        struct Guides *v=&live_report.view;
        /* The LCD task can temporarily select a different output while
           redrawing the captured chart. Only cancel on an actual change
           of page, display mode or guide selection. */
        if(!(live_layers(v->preset)&2) || screen.page!=PASS ||
           live_word(0x28e50ac)!=8 || live_word(0x28e97c8) ||
           live_word(0x2849518)!=8) goto cancel;
        if(!down) {
            if(p->moved) { ++v->drags; live_refresh(); }
            p->action=0;
            return;
        }
        if(x>=1024 || y>=682 || v->ticks-v->start<18) return;
        int left=(int)(v->origin&65535)+(int)x-(int)screen.last_x;
        int top=(int)(v->origin>>16)+(int)y-(int)screen.last_y;
        if(left<8) left=8;
        if(left>1016-GRAPH_W) left=1016-GRAPH_W;
        if(top<166) top=166;
        if(top>590-GRAPH_H) top=590-GRAPH_H;
        unsigned pos=left|(top<<16);
        if(pos!=v->origin || p->moved) {
            p->moved=1;
            __atomic_store_n(&v->hist,pos,__ATOMIC_RELEASE);
            live_refresh();
        }
        return;
    }
    if(p->origin!=screen.page || touch_target(screen.last_x,screen.last_y)!=a) goto cancel;
    if(down) {
        int dx=(int)x-(int)screen.last_x,dy=(int)y-(int)screen.last_y;
        if(x>=1024 || y>=682) goto cancel;
        if((a==EDGE_IN || a==EDGE_OUT) && screen.page!=PICK && screen.page!=SPIRIT_PAGE) {
            if(dx>115 || dx< -115) goto cancel;
            if((a==EDGE_OUT?-dy:dy)>=105) p->moved=1;
            else if(p->moved || dx>12 || dx< -12 || dy>12 || dy< -12) p->moved=2;
        } else if(a==EDGE_OUT && dx>25 && dy> -82 && dy<82) {
            p->moved=dx>=120;
        } else if(dx>25 || dx< -25 || dy>25 || dy< -25) goto cancel;
        return;
    }
    if(__atomic_load_n(&p->request,__ATOMIC_ACQUIRE)) goto cancel;
    /* The Subject Detection row can be centred inside the bottom swipe
       strip. A stationary tap belongs to the visible row, never a swipe. */
    if(a==EDGE_OUT && screen.page==CATEGORY && !p->moved &&
       live_report.menu.group==nav.category && !editor.hub) {
        p->action=0;
        menu_tap(screen.last_x,screen.last_y);
        return;
    }
    if(a<=EDGE_OUT && p->moved!=1) goto cancel;
    if(a==EDGE_OUT && screen.page==SPIRIT_PAGE && nav.category) {
        p->action=live_report.spirit.dialog=0;
        live_refresh();
        return;
    }
    if(a==CALIBRATION) ++live_report.spirit.presses;
    else ++p->accepted[a-1];
    __atomic_store_n(&p->request,a,__ATOMIC_RELEASE);
    p->action=0;
    return;
cancel:
    ++p->cancelled;
    p->action=0;
}

static int input_clip(int v,int low,int high) {
    return v<low?low:v>high?high:v;
}
#include "scroll.h"
#include "activity.h"
#include "settings_input.h"
#include "white_input.h"
#include "selector_input.h"
#include "menu_input.h"
#include "adjust_input.h"
#include "command.h"
#include "body_pose.h"

/* The GPIO reader is shared by all digital keys. Sample it first. Only the
   Q input can also be held low by a single, time-bounded touch request. */
unsigned live_switch(unsigned line) {
    unsigned raw=stock_switch(line);
    if(line!=Q_LINE) return drive_switch(line,raw);
    ++live_report.view.ticks;
    /* A fast LCD can finish its allotted phases before the next scan.
       Wake the existing display task, never wait or draw in the input task. */
    if(scroll_active()) live_refresh();
    dial_poll();
    raw=exposure_switch(raw);
    command_poll();
    activity_poll();
    menu_poll();
    struct Spirit *level=&live_report.spirit;
    if((live_layers(live_report.view.preset)&16) || level->dialog) {
        unsigned pose=body_sample();
        if(pose!=level->observed) {
            level->observed=pose;
            live_refresh();
        }
    }
    struct LiveInput *p=&live_report.input;
    unsigned a=__atomic_load_n(&p->request,__ATOMIC_ACQUIRE);
    if(!a) {
        shoot_poll();
        settings_poll();
        white_poll();
        selector_poll();
        adjust_poll();
        return raw;
    }
    unsigned points[6]={1,0,896|(181u<<16),0,0,0};
    if(p->wb_hold) {
        if(--p->wb_hold) return raw;
        points[0]=3;
        stock_gesture(4,points);
        ++p->wb_taps;
        goto finish;
    }
    if(!raw || (!p->age && !(a==EDGE_OUT?in_menu():live_lcd()))) goto finish;
    if(++p->age<=Q_SAMPLES) {
        ++p->pulses;
        return 0;
    }
    if(a<=EDGE_OUT || p->age>WAIT_ROOT) goto finish;
    if(!in_menu()) return raw;
    if(live_word(0x28e76e4)!=1 || live_word(0x28e76f8)!=10 ||
       live_word(0x28e7700)!=16) return raw;
    if(a==CALIBRATION) {
        if(screen.page!=SPIRIT_PAGE) return raw;
    } else if(a==GAIN) {
        if(screen.page!=PICK) return raw;
    } else {
        /* A single native WB tap, only after the default photo Q page has
           completed a display pass. Never transfer a finger into live view. */
        if(screen.page!=HOME || p->age<Q_SAMPLES+44) return raw;
        if(screen.held || live_word(0x20f02e0)) goto finish;
        p->wb_hold=14;
        stock_gesture(2,points);
        return raw;
    }
finish:
    p->last_age=p->age;
    p->age=0;
    __atomic_store_n(&p->request,0,__ATOMIC_RELEASE);
    return raw;
}

/* The ISO slider owns the root Q page when entered from live, so the
   ordinary Back action returns straight to shooting. */
int live_picker(int root) {
    struct LiveInput *p=&live_report.input;
    struct Spirit *s=&live_report.spirit;
    s->dialog=root && (s->dialog ||
           __atomic_load_n(&p->request,__ATOMIC_ACQUIRE)==CALIBRATION);
    if(s->dialog) return SPIRIT_PAGE;
    p->direct=root && (p->direct || __atomic_load_n(&p->request,__ATOMIC_ACQUIRE)==GAIN);
    if(!root) {
        live_report.shot.modal=0;
        live_report.af.pending=live_report.af.error=0;
        live_report.settings.request=0;
    }
    return p->direct?PICK:(int)live_report.shot.modal;
}

/* A short DISP selects an exposure layout. After Combined, pass the
   switch to the camera to enter its own clean and INFO pages. */
unsigned live_disp(unsigned sample) {
    struct Guides *v=&live_report.view;
    if(sample>=2639 && sample<=3110) exposure_cancel();
    /* The ladder's idle sample may be a few counts below full scale.
       Never substitute DISP over a pressed button on the same ADC. */
    int idle=sample>=4000 && sample<=4095;
    if(live_report.guard_back) {
        /* A tap on Back must not become DISP after the camera returns to
           shooting, or dismiss another menu that arrived in the meantime. */
        if(!idle || screen.page!=UNAVAILABLE_PAGE ||
           live_word(0x28e50ac)!=screen.mode || live_word(0x28e97c8)!=screen.key ||
           live_word(0x28e76e4)!=screen.depth || live_word(0x28e76f8)!=screen.item)
            live_report.guard_back=0;
        else { --live_report.guard_back; return 2874; }
    }
    if(live_report.back) {
        if(!idle || !drive_menu_ready()) live_report.back=0;
        else { --live_report.back; return 2874; }
    }
    if(sample<2639 || sample>3110) {
        v->key_down=0;
        return sample;
    }
    if(!v->key_down) {
        if(live_report.shot.modal==FOCUS && photo_root()) {
            v->key_down=1;
            live_report.shot.modal=live_report.af.pending=live_report.af.error=0;
            live_refresh();
            return 4095;
        }
        if(screen.page==SETTINGS_PAGE && photo_root()) {
            v->key_down=1;
            settings_request(SETTINGS_BACK);
            return 4095;
        }
        if(screen.page==DRIVE_PAGE && drive_menu_ready()) drive_return();
        unsigned next=v->preset+1;
        while(next<=COMBINED && (live_report.shot.skip&(1u<<next))) ++next;
        if(!live_lcd() || live_word(0x2849518)!=8 || next>COMBINED)
            v->key_down=2;
        else {
            v->key_down=1;
            v->preset=next;
            ++v->changes;
            live_refresh();
        }
    }
    return v->key_down==1?4095:sample;
}
