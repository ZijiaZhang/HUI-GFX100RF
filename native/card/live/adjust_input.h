/* On the Q scan, recheck the owner of the gesture before every change.
   Keep camera calls out of the renderer and touch callbacks. */
#include "body_options.h"
#include "auto_limits.h"

enum { ADJUST_OPEN=64, ADJUST_BACK=65, ADJUST_INLINE=128, ADJUST_DRAG=1, ADJUST_CANCEL=2, ADJUST_RETURN=3, ADJUST_SWIPE=4 };
static unsigned adjust_read(unsigned k,unsigned bank) {
    if(k==ISO_BANK) return bank;
    return k<ISO_BANK?body_read(k):limits_read(bank,k-ISO_MAX);
}

static void adjust_load(struct Adjustment *a,unsigned c) {
    unsigned loaded=0;
    for(unsigned i=0;i<category_rows(c);++i) {
        unsigned k=preference(c,i)-PREF_ADJUST;
        if(k>=ADJUST_COUNT) continue;
        a->values[k]=adjust_read(k,a->bank);
        loaded|=1u<<k;
    }
    a->category=c;
    ++a->reads;
    __atomic_store_n(&a->loaded,loaded,__ATOMIC_RELEASE);
    live_refresh();
}

void adjust_open(unsigned k) {
    struct Adjustment *a=&live_report.adjust;
    if(k>=ADJUST_COUNT || a->category!=nav.category || a->request ||
       !(a->loaded&(1u<<k)) || a->values[k]==~0u) return;
    a->kind=k;
    a->error=0;
    __atomic_store_n(&a->request,ADJUST_OPEN,__ATOMIC_RELEASE);
}

/* The slider belongs to the current page. A vertical swipe starting
   on it still scrolls the list until a horizontal drag takes ownership. */
int adjust_track(unsigned x,unsigned y,int pressed) {
    struct Adjustment *a=&live_report.adjust;
    unsigned px=screen.last_x,py=screen.last_y;
    if(py<CATEGORY_TOP || a->category!=10 || a->request || !in_menu()) return 0;
    int dx=(int)x-(int)px,dy=(int)y-(int)py;
    for(unsigned i=0;i<2;++i) {
        int line=category_y(10,i*2)+INLINE_TOP-live_report.category_y;
        if((int)py<line-32 || (int)py>=line+32) continue;
        unsigned k=i?BODY_EVF:BODY_LCD;
        if(a->values[k]==~0u || !(a->loaded&(1u<<k))) return 0;
        if(pressed) {
            if(!a->dragging && (dx<8 && dx> -8)) return 0;
            if(!a->dragging && (dy<0?-dy:dy)>(dx<0?-dx:dx)) return 0;
            a->dragging=k+1;
            if(dy>90 || dy< -90) {
                a->dragging=0;
                live_report.menu.kind=MENU_CANCEL;
                live_refresh();
                return 0;
            }
        }
        /* The camera may send an invalid coordinate in the lift packet. */
        if(pressed || !a->dragging) {
            int pos=input_clip((int)(pressed?x:px)-INLINE_LEFT,0,INLINE_WIDTH);
            a->position=(pos*(body_count(k)-1)+INLINE_WIDTH/2)/INLINE_WIDTH;
        }
        if(!pressed) {
            a->dragging=a->error=0;
            a->kind=k;
            __atomic_store_n(&a->request,ADJUST_INLINE+a->position,__ATOMIC_RELEASE);
        }
        live_refresh();
        return 1;
    }
    return 0;
}

static void adjust_poll(void) {
    struct Adjustment *a=&live_report.adjust;
    unsigned req=__atomic_load_n(&a->request,__ATOMIC_ACQUIRE);
    unsigned c=nav.category;
    int editing=screen.page==ADJUST_PAGE;
    if(screen.page==SETTINGS_PAGE && live_report.fields.direct && a->category==c) return;
    if((!editing && (screen.page!=CATEGORY || editor.hub)) ||
       (c!=1 && c!=2 && c!=10 && c!=POWER_MENU) || !photo_owner()) {
        a->category=a->request=a->loaded=a->dragging=0;
        live_report.adjust_wait=0;
        return;
    }
    if(req==ADJUST_BACK && editing) {
        a->request=live_report.adjust_wait=live_report.shot.modal=0;
        live_refresh();
        return;
    }
    if(screen.held || !photo_root() || live_word(0x20f02e0) || live_report.menu.target) {
        if(req && ++live_report.adjust_wait>=32) {
            a->error=a->kind+1;
            a->request=live_report.adjust_wait=live_report.shot.modal=0;
            ++a->failed;
            live_refresh();
        }
        return;
    }
    live_report.adjust_wait=0;
    if(c!=a->category) {
        a->request=a->error=0;
        if(c==1) a->bank=limits_active();
        adjust_load(a,c);
        return;
    }
    unsigned k=a->kind;
    if(!req) {
        if(!editing && a->error && !live_word(0x28e4fc4) && readback_due(&live_report.adjust_retry)) {
            unsigned v=adjust_read(k,a->bank);
            /* The first reload may already have caught up. Peaking also
               has an active pair distinct from its saved menu index. */
            int applied=v==live_report.adjust_target;
            if(applied && (k==BODY_PEAK_COLOR || k==BODY_PEAK_STRENGTH ||
                           (k==BODY_MF_ASSIST && v==3)))
                applied=body_peak_active(body_index(BODY_PEAK_COLOR));
            if(applied && k==BODY_MF_ASSIST && v==1) applied=live_word(0x2849980)<2;
            if(applied) {
                live_report.adjust_retry=a->error=0;
                if(k==BODY_POWER && activity_ready()) stock_reset_power_off();
            }
            if(applied || v!=a->values[k]) adjust_load(a,c);
        }
        return;
    }
    live_report.adjust_retry=0;
    if(req==ADJUST_BACK || k>=ADJUST_COUNT || !(a->loaded&(1u<<k)) ||
       editing!=(req!=ADJUST_OPEN && req<ADJUST_INLINE) || live_word(0x28e4fc4)) goto close;
    if(a->values[k]!=adjust_read(k,a->bank)) goto reject;
    if(req==ADJUST_OPEN && !toggle_adjustment(k)) {
        a->count=k<ISO_BANK?body_count(k):k==ISO_BANK?3:limits_count(k-ISO_MAX);
        a->preview=a->values[k];
        if(a->preview>=a->count || a->count>32) goto reject;
        a->offset=a->allowed=0;
        for(unsigned j=0;j<a->count;++j) {
            if(k==ISO_BANK || (k<ISO_BANK?body_allowed(k,j):limits_allowed(a->bank,k-ISO_MAX,j)))
                a->allowed|=1u<<j;
        }
        live_report.shot.modal=ADJUST_PAGE;
        a->request=0;
        live_refresh();
        return;
    }
    unsigned row=toggle_adjustment(k)?1-a->values[k]:req-1;
    if(req>=ADJUST_INLINE) {
        row=req-ADJUST_INLINE;
        if(!brightness(k) || row>=body_count(k)) goto reject;
    } else if(!toggle_adjustment(k) && (row>=a->count || !(a->allowed&(1u<<row)))) goto reject;
    if(row==a->values[k]) goto close;
    if(k==ISO_BANK) a->bank=row;
    else {
        if(!photo_root()) goto reject;
        if(!(k<ISO_BANK?body_commit(k,row):limits_commit(a->bank,k-ISO_MAX,row)) ||
           adjust_read(k,a->bank)!=row) {
            live_report.adjust_retry=READBACK_SCANS;
            live_report.adjust_target=row;
            goto reject;
        }
        /* The touch-down restarted the old duration. Apply the newly
           confirmed interval even when coming back from Never. */
        if(k==BODY_POWER && activity_ready()) stock_reset_power_off();
        a->last=k;
        a->verified[k]=row+1;
        ++a->written;
    }
    goto close;
reject:
    ++a->failed;
    a->error=k+1;
close:
    live_report.shot.modal=0;
    a->request=0;
    if(photo_root()) adjust_load(a,c);
}
static unsigned adjust_slider(int x,unsigned n) {
    return (input_clip(x-BRIGHT_LEFT,0,BRIGHT_WIDTH)*(n-1)+BRIGHT_WIDTH/2)/BRIGHT_WIDTH;
}
void adjust_down(void) {
    struct Adjustment *a=&live_report.adjust;
    screen.held=ADJUST_CONTACT;
    a->start=a->preview;
    if(a->request && screen.last_x<160 && screen.last_y<96)
        __atomic_store_n(&a->request,0,__ATOMIC_RELEASE);
    a->moved=a->request || !a->count?ADJUST_CANCEL:0;
}
static void adjust_select(unsigned row) {
    struct Adjustment *a=&live_report.adjust;
    if(row<a->count && (a->allowed&(1u<<row))) {
        __atomic_store_n(&a->request,row+1,__ATOMIC_RELEASE);
    } else {
        a->preview=a->values[a->kind];
        live_refresh();
    }
}
void adjust_move(unsigned x,unsigned y,int pressed) {
    struct Adjustment *a=&live_report.adjust;
    if(a->moved==ADJUST_CANCEL || a->request || screen.page!=ADJUST_PAGE ||
       editor.origin!=ADJUST_PAGE || !in_menu()) return;
    unsigned px=screen.last_x,py=screen.last_y;
    int dx=(int)x-(int)px,dy=(int)y-(int)py;
    int scale=brightness(a->kind);
    int inside=scale?(py>=BRIGHT_Y-100 && py<BRIGHT_Y+125):wheel_contains(px,py);
    if(pressed) {
        if(x>=1024 || y>=682 || (scale && inside && (dy>105 || dy< -105))) {
            a->moved=ADJUST_CANCEL;
            a->preview=a->values[a->kind];
            a->offset=0;
            live_refresh();
            return;
        }
        if(a->moved==ADJUST_RETURN) return;
        int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
        if(a->moved!=ADJUST_DRAG && ax<18 && ay<18) return;
        if(a->moved!=ADJUST_DRAG && (!inside || !scale) && dx>135 && ay<90) {
            a->moved=ADJUST_RETURN;
            return;
        }
        if(!inside || (a->moved!=ADJUST_DRAG && (scale?ay>ax:ax>ay))) {
            a->moved=ADJUST_SWIPE; /* horizontal swipe can still become Back */
            return;
        }
        a->moved=ADJUST_DRAG;
        if(scale) a->preview=adjust_slider(x,a->count);
        else {
            int pos=input_clip((int)a->start*WHEEL_STEP-dy,0,(a->count-1)*WHEEL_STEP);
            a->preview=(pos+WHEEL_STEP/2)/WHEEL_STEP;
            a->offset=(int)a->preview*WHEEL_STEP-pos;
        }
        live_refresh();
        return;
    }
    a->offset=0;
    if(a->moved==ADJUST_RETURN || (!a->moved && !inside && (!scale || (px<224 && py<96)))) {
        __atomic_store_n(&a->request,ADJUST_BACK,__ATOMIC_RELEASE);
        return;
    }
    if(!inside || (a->moved && a->moved!=ADJUST_DRAG)) return;
    unsigned row=a->moved?a->preview:scale?adjust_slider(px,a->count):
        a->start+wheel_tap_delta(py);
    adjust_select(row);
}
