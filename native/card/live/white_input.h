/* White balance is a 14-entry native selector with five touch columns.
   Scrolling the translated list alone must never commit a preset. */
#include "white_settings.h"
static void white_request(unsigned row,int close) {
    struct White *w=&live_report.white;
    if(row>=WB_COUNT || w->target || w->hold) return;
    w->sent_from=0;
    w->age=0;
    __atomic_store_n(&w->target,(row+1)|(close?0x100:0),__ATOMIC_RELEASE);
    live_refresh();
}
void white_move(unsigned x,unsigned y,int pressed) {
    struct White *w=&live_report.white;
    int top=screen.last_y;
    if(screen.page!=WB_PAGE || !in_menu()) {
        w->axis=3;
        live_report.wb_offset=0;
        return;
    }
    if(w->axis==4) {
        if(!pressed) { w->target=0x200; w->edit=w->age=0; w->axis=3; }
        return;
    }
    if(w->axis>=3) return;
    int d=top-(int)y,dx=(int)x-(int)screen.last_x;
    if(pressed && x<1024 && y<682 && !w->axis && w->moved!=2 &&
       dx>130 && d<75 && d> -75) {
        w->axis=4;
        scroll_cancel();
        return;
    }
    if(pressed && (x>=1024 || y>=682 || dx>130 || dx< -130)) {
        w->axis=3;
        scroll_cancel();
        white_restore(w);
        live_refresh();
        return;
    }
    if(!w->axis) {
        if(pressed && (d>=18 || d<=-18)) w->moved=2;
        else if(pressed && !w->moved && (dx>=18 || dx<=-18)) w->moved=1;
        if(w->moved) {
            if(pressed) scroll_drag(y);
            else {
                ++w->scrolls;
                scroll_release();
            }
        } else if(!pressed) {
            if(top<WB_TOP || top>=WB_TOP+WB_STEP*WB_ROWS) {
                w->first=input_clip((int)w->first+(top<WB_TOP?-1:1),0,WB_COUNT-WB_ROWS);
                ++w->scrolls;
                live_refresh();
            } else white_request(w->first+(top-WB_TOP)/WB_STEP,1);
        }
        return;
    }
    /* Draw provisional values during the drag. Release sends at most one
       operation, after the firmware confirms the manual preset. */
    if(pressed && (d>18 || d< -18)) w->moved=1;
    if(pressed && !w->moved) return;
    if(pressed || !w->moved) {
        int step=w->moved?(d+(d>0?15:-15))/30:input_clip((top-383+(top>383?37:-37))/75,-3,3);
        if(!step && !w->moved) return;
        if(w->axis==1) w->temperature=input_clip(w->start+step*100,2500,10000);
        else w->tint=input_clip(w->start+step,-9,9);
        live_refresh();
    }
    if(!pressed) {
        w->first=WB_MANUAL-2;
        w->edit=w->axis;
        white_request(WB_MANUAL,0);
        live_refresh();
    }
}

/* Dispatch the stock arrow/selection gesture only in the exact WB menu.
   Release a sent edge even if the body already closed the selector. */
static void white_poll(void) {
    struct White *w=&live_report.white;
    unsigned target=__atomic_load_n(&w->target,__ATOMIC_ACQUIRE);
    /* The release scan can be the only scan outside WB before reopening. */
    if(screen.page!=WB_PAGE) {
        w->active=0;
        live_report.wb_offset=0;
    }
    if(!target && !w->hold) {
        if(screen.page==WB_PAGE && !w->active && !screen.held && in_menu() &&
           live_word(0x28e76f8)==WB_ITEM) {
            white_load(w);
            live_refresh();
        }
        return;
    }
    unsigned points[6]={1,0,w->point,0,0,0};
    if(w->hold) {
        if(--w->hold) return;
        points[0]=3;
        stock_gesture(4,points);
        ++live_report.wb_routes;
        if(screen.page==WB_PAGE) live_refresh();
        if(!target) return;
        w->age=0;
        return;
    }
    if(screen.page!=WB_PAGE || !in_menu() || live_word(0x28e76e4)!=2 ||
       live_word(0x28e76f8)!=WB_ITEM || live_word(0x28e7700)!=WB_ROWS ||
       editor.focus_slot!=3 || editor.first>WB_COUNT-WB_ROWS ||
       editor.cursor-editor.first>=WB_ROWS || ++w->age>64) {
        ++w->errors;
        w->target=w->edit=0;
        white_restore(w);
        w->result=2;
        if(screen.page==WB_PAGE) live_refresh();
        return;
    }
    if(screen.held || live_report.menu.hold || live_word(0x20f02e0) || w->age<6) return;
    if(target==0x200) {
        w->target=0;
        menu_defer(64,40);
        return;
    }
    unsigned row=(target&255)-1;
    int close=target&0x100;
    if(!close && editor.cursor==row) {
        if(w->type!=13) return;
        w->busy=1;
        white_commit(w);
        w->busy=w->edit=0;
        w->target=0;
        w->sent_from=0;
        live_refresh();
        return;
    }
    if(w->sent_from==editor.cursor+1) {
        if(!(w->age&7)) live_refresh();
        return;
    }
    static const unsigned centers[]={179,345,512,680,845};
    unsigned tx=row<editor.cursor?64:963;
    if(close && row-editor.first<WB_ROWS) {
        tx=centers[row-editor.first];
        w->target=0;
    }
    w->sent_from=editor.cursor+1;
    w->point=points[2]=tx|(205u<<16);
    w->hold=8;
    stock_gesture(2,points);
}
