/* All controls share the stock menu canvas. Live view has no extra plane. */
#include "interval_layout.h"
static unsigned shoot_label(unsigned index) {
    return (gfx_english()?IMG_D_SH_0_0:IMG_D_SH_1_0)+index;
}
static void meter_icon(uint32_t *p,int x,int y,unsigned index) {
    if(index>3) { mark(p,IMG_D_DASH,x,y,CENTER); return; }
    sp_border(p,x-28,y-21,57,43,2,INK);
    if(index==0) {
        for(int i=-1;i<=1;i+=2) {
            rect(p,x+i*13-1,y-18,2,37,INK);
            rect(p,x+i*20-6,y-1,13,2,INK);
        }
        sp_disc(p,x,y,9,7,INK);
    } else if(index==1) sp_disc(p,x,y,16,13,INK);
    if(index!=3) sp_disc(p,x,y,5,0,INK);
}
static void drive_icon(uint32_t *p,int x,int y,unsigned index,int selected) {
    if(index>=6) { mark(p,IMG_D_DASH,x,y,CENTER); return; }
    if(!index) { ink(p,IMG_SINGLE,x,y,CENTER,selected?ON_ACCENT:WHITE_TEXT); return; }
    for(int i=index>=3?2:1;i>=0;--i) {
        int dx=7*i-5,dy=7*i-5;
        rect(p,x-22+dx,y-16+dy,45,33,selected?SELECTION_BG:BLACK);
        sp_border(p,x-22+dx,y-16+dy,45,33,2,INK);
    }
    if(index==1 || index==2) {
        rect(p,x-12,y-13,2,17,INK);
        rect(p,x-12,y+(index==1?-6:2),14,2,INK);
        if(index==1) rect(p,x,y-13,2,17,INK);
    } else ink(p,index==3?IMG_D_OPT_0:index==4?IMG_D_WBC_TAG:IMG_D_SCALE_12,
               x-5,y-5,CENTER,selected?ON_ACCENT:WHITE_TEXT);
}
static unsigned drive_detail(unsigned mode,unsigned slot) {
    unsigned base=mode==1?1:mode==3?4:mode==4?6:9;
    return IMG_D_OPT_0+(mode==1 && live_report.electronic && slot?3:base+slot);
}
static void shoot_badges(uint32_t *p) {
    const struct Shooting *s=&live_report.shot;
    meter_icon(p,229,622,s->meter);
    drive_icon(p,377,622,s->drive,0);
    if(s->timer<2) ink(p,shoot_label(25-s->timer),378,659,CENTER,WHITE_TEXT);
    else if(s->drive_slot<option_count(s->drive))
        ink(p,drive_detail(s->drive,s->drive_slot),378,659,CENTER,WHITE_TEXT);
}
/* One marker per row in the child list, including the fixed first preset. */
static void overlay_summary(uint32_t *p,int x,int y,unsigned mask,unsigned n) {
    for(unsigned i=0;i<n;i++)
        sp_disc(p,x-10-34*(n-1-i),y,10,(mask>>i)&1?0:8,(mask>>i)&1?INK:0xff888888u);
}
static void shot_choices(uint32_t *p,int meter) {
    const struct Shooting *s=&live_report.shot;
    int width=meter?232:300,left=meter?48:62;
    unsigned n=meter?4:3;
    unsigned selected=meter?s->meter:touch_row(s->touch);
    for(unsigned i=0;i<n;++i) {
        int x=left+width*i+width/2;
        if(selected==i) rect(p,x-62,248,124,100,SELECTION_BG);
        if(meter) meter_icon(p,x,298,i);
        else if(i) {
            sp_border(p,x-28,275,57,47,3,INK);
            if(i==2) sp_disc(p,x,298,10,0,INK);
            else {
                rect(p,x-10,297,21,3,INK);
                rect(p,x-1,288,3,21,INK);
            }
        } else ink(p,IMG_D_DASH,x,298,CENTER,selected==i?ON_ACCENT:WHITE_TEXT);
        mark(p,shoot_label((meter?1:14)+i),x,402,CENTER);
    }
}
static void interval_fields(uint32_t *p,unsigned second) {
    const struct IntervalPanel *t=&live_report.interval;
    struct IntervalValues v=t->value;
    unsigned choice=live_report.shot.choice;
    int changing=t->valid && !t->status && choice/16==INTERVAL_EDIT && choice%16<12;
    unsigned field=choice%16%6;
    if(changing) v=interval_step(v,field,t->steps);
    unsigned parts[]={v.seconds/3600,v.seconds/60%60,v.seconds%60,v.frames,v.delay/60,v.delay%60};
    int first=INTERVAL_LEFT+INTERVAL_CELL/2;
    int split=INTERVAL_LEFT+INTERVAL_CELL;
    if(second) {
        rect(p,split,133,1,312,RULE);
        ink(p,shoot_label(28),first,151,CENTER,DIM_TEXT);
        ink(p,shoot_label(29),split+INTERVAL_CELL,151,CENTER,DIM_TEXT);
    }
    for(unsigned i=3*second;i<3*second+3;++i) {
        int x=first+INTERVAL_CELL*(i%3);
        int y=INTERVAL_TIME_Y;
        if(!second) ink(p,shoot_label(i?35+i:27),x,151,CENTER,DIM_TEXT);
        int tone=changing && field==i?ON_ACCENT:WHITE_TEXT;
        if(!t->valid) { mark(p,IMG_D_DASH,x,y,CENTER); continue; }
        if(tone==ON_ACCENT) {
            int half=INTERVAL_TIME_HALF-2;
            rect(p,x-INTERVAL_CELL/2+14,y-half,INTERVAL_CELL-28,2*half,SELECTION_BG);
        }
        if(!t->status) {
            for(int d=-1;d<=1;d+=2)
                for(int k=0;k<18;k++) {
                    int top=y+d*(111-k)-2;
                    rect(p,x-2-k,top,5,5,INK);
                    rect(p,x-2+k,top,5,5,INK);
                }
        }
        if(i==3) {
            if(parts[i]) digits(p,x,y,SENSITIVITY,parts[i],IMG_D_BIG_0,CENTER,tone);
            else {
                sp_disc(p,x-39,y,43,32,INK);
                sp_disc(p,x+39,y,43,32,INK);
            }
        } else {
            if(i==1 || i==2 || i==5) {
                sp_disc(p,x-INTERVAL_CELL/2,y-23,8,0,INK);
                sp_disc(p,x-INTERVAL_CELL/2,y+23,8,0,INK);
            }
            ink(p,IMG_D_BIG_0+parts[i]/10,x-45,y,CENTER,tone);
            ink(p,IMG_D_BIG_0+parts[i]%10,x+45,y,CENTER,tone);
        }
    }
}

static void interval_dialog(uint32_t *p) {
    const struct IntervalPanel *t=&live_report.interval;
    struct Pager *g=&live_report.pager;
    int offset=g->offset;
    for(int page=0;page<2;++page) {
        g->paint_x=page*W-offset;
        if(g->paint_x>-W && g->paint_x<W) interval_fields(p,page);
    }
    g->paint_x=0;
    for(int i=0;i<2;i++) {
        int x=490+44*i,extent=(i?offset:W-offset)*10/W;
        uint32_t tone=extent>=5?INK:0xff595959;
        rect(p,x-extent,INTERVAL_DOTS_Y-7,2*extent,15,tone);
        sp_disc(p,x-extent,INTERVAL_DOTS_Y,7,0,tone);
        sp_disc(p,x+extent,INTERVAL_DOTS_Y,7,0,tone);
    }
    if(live_report.shot.error) ink(p,sp_label(13),512,97,CENTER,DIM_TEXT);
    if(t->status==1 || (!t->status && t->valid)) {
        int pressed=live_report.shot.choice==INTERVAL_EDIT*16+14+t->status;
        rect(p,INTERVAL_ACTION_X,INTERVAL_ACTION_Y,INTERVAL_ACTION_W,INTERVAL_ACTION_H,
             pressed?ORANGE:SELECTION_BG);
        ink(p,shoot_label(t->status?31:30),512,INTERVAL_ACTION_Y+INTERVAL_ACTION_H/2,
            CENTER,pressed?ON_WHEEL:ON_ACCENT);
    }
}

static void overlay_checkbox(uint32_t *p,int y,unsigned checked) {
    if(!checked) {
        sp_border(p,928,y-22,45,45,3,INK);
        return;
    }
    rect(p,928,y-22,45,45,INK);
    for(int i=0;i<11;i++) rect(p,934+i,y-3+i,5,5,BLACK);
    for(int i=0;i<21;i++) rect(p,944+i,y+7-i,5,5,BLACK);
}

void shooting_dialog(uint32_t *p,unsigned page) {
    const struct Shooting *s=&live_report.shot;
    unsigned title=page==METER_PAGE?0:page==DRIVE_PAGE?5:
                   page==TOUCH_PAGE?13:page==VIEWS_PAGE?17:page==INTERVAL_PAGE?26:23;
    modal_heading(p,shoot_label(title));
    if(s->error && page!=INTERVAL_PAGE) ink(p,sp_label(13),512,88,CENTER,DIM_TEXT);
    if(page==DRIVE_PAGE) {
        for(unsigned i=0;i<6;++i) {
            int y=153+90*i;
            if(i==s->drive) rect(p,42,y-45,480,90,SELECTION_BG);
            drive_icon(p,106,y,i,i==s->drive);
            ink(p,shoot_label(6+i),180,y,LEFT,i==s->drive?ON_ACCENT:WHITE_TEXT);
        }
        rect(p,538,121,1,510,RULE);
        ink(p,shoot_label(12),765,216,CENTER,DIM_TEXT);
        for(unsigned i=0;i<3;++i) {
            int x=625+i*140;
            if(2-i==s->timer) rect(p,x-66,282,132,94,SELECTION_BG);
            ink(p,shoot_label(i?23+i:14),x,329,CENTER,2-i==s->timer?ON_ACCENT:WHITE_TEXT);
        }
        unsigned n=option_count(s->drive);
        if(n) {
            int w=420/n;
            for(unsigned i=0;i<n;++i) {
                int x=555+w*i;
                int tone=s->drive==1 && live_report.electronic && !i?DIM_TEXT:WHITE_TEXT;
                if(i==s->drive_slot) {
                    rect(p,x+4,465,w-8,94,SELECTION_BG);
                    tone=ON_ACCENT;
                }
                ink(p,drive_detail(s->drive,i),x+w/2,512,CENTER,tone);
            }
        }
        rect(p,555,576,420,1,RULE);
        mark(p,shoot_label(26),765,616,CENTER);
        ink(p,IMG_D_NEXT,934,616,CENTER,DIM_TEXT);
    } else if(page==INTERVAL_PAGE) interval_dialog(p);
    else if(page==VIEWS_PAGE || page==MIX_PAGE) {
        int mix=page==MIX_PAGE;
        for(unsigned i=0;i<(mix?5u:6u);++i) {
            int y=153+90*i;
            mark(p,shoot_label(mix && i?31+i:18+i),51,y,LEFT);
            if(i==COMBINED) {
                overlay_summary(p,695,y,live_layers(COMBINED),COMBINED);
                ink(p,IMG_D_NEXT,744,y,CENTER,DIM_TEXT);
            }
            overlay_checkbox(p,y,((mix?live_layers(COMBINED):~s->skip)>>i)&1);
        }
    } else shot_choices(p,page==METER_PAGE);
}
