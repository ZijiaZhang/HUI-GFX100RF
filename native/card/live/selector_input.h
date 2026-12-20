/* 1.14 photo Q. The firmware builds a menu on entry, hiding options as a
   function of ISO, attached flash, shooting mode and registered profiles.
   Native Q gestures load settings. An explicit profile save uses the
   stock photo editor on the Q scan, never the LCD thread. */
const struct SelectorMenu selectors[SELECT_COUNT]={
    {1876,6,7,7}, {1870,5,8,3}, {1675,4,9,9}, {1908,7,11,20},
    {1982,10,12,9}, {1985,11,13,9}, {1968,2,14,4}, {1990,8,15,13},
    {1993,9,16,13}, {2175,12,17,3}, {3148,15,18,7}, {226,0,19,8}
};
enum { Q_RAW=0x24d1c1c, Q_ROWS=0x24d1c2c, Q_VISIBLE=0x24d1c30, Q_STATUS=0x24d1c34 };
enum { SELECT_TAP, SELECT_DRAG, SELECT_BACK, SELECT_CANCEL, SELECT_SCROLL };
enum { OPTION_CONFIRM=32, VERIFY_OPTION=1, VERIFY_AND_CLOSE=2 };
_Static_assert(OPTIONS+2<OPTION_CONFIRM,"confirmation flag overlaps an option target");

static unsigned option_status(unsigned row) {
    return live_word(Q_STATUS+4*row);
}
static unsigned clamp_row(int n,int max) {
    return n<0?0:n>max?(unsigned)max:(unsigned)n;
}
static void begin_selector(unsigned i,unsigned current,unsigned allowed) {
    struct Selector *s=&live_report.selector;
    unsigned count=selectors[i].count;
    if(screen.page!=SELECT_PAGE || s->index!=i) {
        s->opened|=1u<<i;
        s->index=i;
        s->initial[i]=current<count?selector_code(i,current):~0u;
        s->error=s->prompt=s->empty=s->offset=0;
        s->prior=~0u;
    }
    s->allowed=allowed;
    if(s->prior!=current && !s->target) {
        scroll_cancel();
        if(screen.held==7) s->moved=SELECT_CANCEL;
        if(i==CUSTOM) { s->empty=PROFILE_SCAN; s->prompt=0; }
        s->offset=0;
        s->preview=s->prior=current;
        s->first=count>LIST_ROWS?clamp_row((int)current-2,count-LIST_ROWS):0;
    }
}

/* A disabled parent tile has no stock submenu to enter. Show the
   unavailable controls without fabricating a profile or a hardware mode. */
int selector_disabled(unsigned slot) {
    if(!photo_root() || live_word(Q_ROWS)!=16 || slot>=16 || !option_status(slot)) return 0;
    for(unsigned i=0;i<SELECT_COUNT;++i) {
        if(selectors[i].slot!=slot) continue;
        struct Selector *s=&live_report.selector;
        begin_selector(i,selectors[i].count,0);
        s->blocked|=1u<<i;
        live_report.shot.modal=SELECT_PAGE;
        live_refresh();
        return 1;
    }
    return 0;
}
int selector_open(unsigned key,unsigned slot) {
    for(unsigned i=0;i<SELECT_COUNT;++i) {
        const struct SelectorMenu *m=&selectors[i];
        if(m->key!=key || m->slot!=slot) continue;
        unsigned n=m->count,raw=live_word(Q_RAW),mask=0;
        if(live_word(Q_ROWS)!=n || raw>=n) return 0;
        if(selector_code(i,raw)!=editor.code) {
            /* The body can publish the moved cursor before its option
               code. Keep the previous list read-only during our own
               transaction, never accept a mismatched menu on entry. */
            struct Selector *s=&live_report.selector;
            return screen.page==SELECT_PAGE && s->index==i && s->origin==i &&
                   ((s->sent && s->target) || s->waiting);
        }
        for(unsigned j=0;j<n;++j) if(!option_status(j)) mask|=1u<<j;
        begin_selector(i,raw,mask);
        return 1;
    }
    return 0;
}
static int selector_list(unsigned i) {
    return i==FILM;
}

void selector_down(unsigned x,unsigned y) {
    struct Selector *s=&live_report.selector;
    screen.held=2;
    if(s->hold || s->target || s->waiting || x>=1024 || y>=682) return;
    s->origin=s->index;
    s->start=selector_list(s->index)?s->first:s->preview;
    s->moved=SELECT_TAP;
    if(selector_list(s->index) && y>=LIST_TOP && y<LIST_TOP+LIST_ROWS*LIST_STEP) {
        if(scroll_begin(SELECT_PAGE,y)) s->moved=SELECT_SCROLL;
    } else if(scroll_active()) {
        scroll_cancel();
        live_refresh();
    }
    screen.held=7;
}
static void request_option(struct Selector *s,unsigned target) {
    s->sent=s->age=s->error=0;
    __atomic_store_n(&s->target,target,__ATOMIC_RELEASE);
}

void selector_move(unsigned x,unsigned y,int pressed) {
    struct Selector *s=&live_report.selector;
    unsigned i=s->origin,px=screen.last_x,py=screen.last_y;
    if(screen.page!=SELECT_PAGE || i!=s->index || !in_menu()) {
        s->moved=SELECT_CANCEL;
        s->offset=0;
        return;
    }
    if(s->moved==SELECT_CANCEL) return;
    int dx=(int)x-(int)px,dy=(int)y-(int)py;
    unsigned n=selectors[i].count;
    int wheel=wheel_selector(i);
    int scale=numeric_selector(i) && py>=170;
    int list=selector_list(i) && py>=LIST_TOP && py<LIST_TOP+LIST_ROWS*LIST_STEP;
    if(pressed) {
        if(x>=1024 || y>=682 || (scale && (dy>100 || dy< -100))) {
            s->moved=SELECT_CANCEL;
            s->preview=s->prior;
            s->offset=0;
            live_refresh();
            return;
        }
        if(s->moved==SELECT_BACK) return;
        /* Lock the vertical gesture once acquired. Crossing back through
           the touch origin must not commit the row or trigger Back. */
        int distance=dy<0?-dy:dy;
        if(list && (s->moved==SELECT_SCROLL || (distance>=10 && distance>=(dx<0?-dx:dx)))) {
            s->moved=SELECT_SCROLL;
            scroll_drag(y);
            return;
        }
        if(wheel && wheel_contains(px,py) && s->allowed &&
           (s->moved==SELECT_SCROLL || (distance>=10 && distance>(dx<0?-dx:dx)))) {
            s->moved=SELECT_SCROLL;
            int pos=clamp_row((int)s->start*WHEEL_STEP-dy,(n-1)*WHEEL_STEP);
            s->preview=(pos+WHEEL_STEP/2)/WHEEL_STEP;
            s->offset=(int)s->preview*WHEEL_STEP-pos;
            live_refresh();
            return;
        }
        int slop=(list || wheel)?10:18;
        if(!s->moved && dx<slop && dx> -slop && distance<slop) return;
        if(!scale && dx>135 && dy<90 && dy> -90) { s->moved=SELECT_BACK; return; }
        s->moved=SELECT_DRAG;
        if(scale && s->allowed) {
            int pos=(int)s->start*RULE_STEP-dx;
            pos=clamp_row(pos,(n-1)*RULE_STEP);
            unsigned row=(pos+RULE_STEP/2)/RULE_STEP;
            s->preview=row;
            s->offset=(int)row*RULE_STEP-pos;
            live_refresh();
        }
        return;
    }
    if(s->moved==SELECT_SCROLL && !wheel) {
        ++s->scrolls;
        scroll_release();
        return;
    }
    if(i==CUSTOM && s->prompt) {
        if(!s->moved && px>=528 && px<860 && py>=330 && py<420)
            request_option(s,OPTIONS+2);
        else if(!s->moved || s->moved==SELECT_BACK) {
            s->prompt=0;
            live_refresh();
        }
        return;
    }
    if(s->moved==SELECT_BACK || (!s->moved && ((py<96 && px<224) ||
       (wheel && !wheel_contains(px,py))))) {
        if(live_report.shot.modal==SELECT_PAGE) {
            live_report.shot.modal=0;
            live_refresh();
        } else request_option(s,OPTIONS+1);
        return;
    }
    if(i==CUSTOM && !s->moved && s->empty==PROFILE_MANUAL && py<96 && px>=800) {
        s->prompt=PROFILE_REPLACE|(s->prior+1);
        live_refresh();
        return;
    }
    if((!s->allowed && i!=CUSTOM) || py<96) return;
    if(s->moved && !scale && !(wheel && s->moved==SELECT_SCROLL)) { ++s->scrolls; return; }
    unsigned row=n,confirm=0;
    if(wheel) {
        row=s->moved?s->preview:s->start+wheel_tap_delta(py);
        s->offset=0;
        if(!s->moved && row==s->start) confirm=OPTION_CONFIRM;
        if(row==s->prior && !confirm) { s->preview=s->prior; live_refresh(); return; }
    } else if(scale) {
        if(!s->moved && (py<382 || py>606)) return;
        row=s->moved?s->preview:s->start+((int)px-512+(px<512?-53:53))/RULE_STEP;
        s->offset=0;
    } else if(selector_list(i)) {
        if(py>=LIST_TOP && py<LIST_TOP+LIST_ROWS*LIST_STEP && px>=66 && px<958)
            row=s->first+(py-LIST_TOP)/LIST_STEP;
    } else if(i==CUSTOM) {
        if(px>=32 && px<992 && py>=112 && py<632)
            row=(py-112)/260*4+(px-32)/240;
        if(profile_blank(s,row)) {
            s->prompt=row+1;
            live_refresh();
            return;
        }
    } else if(px>=80 && px<944 && py>=205 && py<482)
        row=(px-80)*n/864;
    if(row>=n || !(s->allowed&(1u<<row))) {
        if(row<n) s->blocked|=1u<<i;
        s->preview=s->prior;
        if(scale || wheel) live_refresh();
        return;
    }
    /* Confirm the current value without writing it again. A dial preview
       may instead need a real choice and readback before returning. */
    if(confirm && row==s->prior) { request_option(s,OPTIONS+1); return; }
    s->preview=row;
    s->desired[i]=selector_code(i,row);
    s->requested|=1u<<i;
    s->verified&=~(1u<<i);
    request_option(s,(row+1)|confirm);
    live_refresh();
}

static void selector_error(struct Selector *s) {
    s->failed|=1u<<s->index;
    s->error=1;
    s->target=s->waiting=0;
    s->preview=s->prior;
    if(screen.page==SELECT_PAGE) live_refresh();
}

/* A blank camera has only the disabled Q tile. Otherwise require the
   actual photo picker and a coherent active slot, including None (7).
   Q_STATUS can also mark populated banks unavailable, so it cannot
   identify an empty bank. Read the registration flags independently. */
static int profile_context(const struct Selector *s) {
    if(screen.page!=SELECT_PAGE || s->index!=CUSTOM || live_word(0x28e4fc4)) return 0;
    unsigned source=s->prior;
    if(live_report.shot.modal==SELECT_PAGE) {
        if(!photo_root() || live_word(Q_ROWS)!=16 || source!=8) return 0;
        source=7;
    } else if(source>7 || !in_menu() || !photo_program() ||
              live_word(0x28e76e4)!=2 || live_word(0x28e76ec)!=0 ||
              live_word(0x28e76f8)!=226 || live_word(0x28e7700)!=5 ||
              live_word(Q_ROWS)!=8 || live_word(Q_RAW)!=source ||
              live_word(0x28e76fc)!=source || option_status(source)) return 0;
    return stock_profile_active(0)==source && stock_setting(226,0)==source &&
           (source==7 || stock_profile_exists(source));
}

/* 1.14 0x2e49d14 copies the active settings to the edit target and
   clears its change flags. For an update, 241 row 1 (0x18a2da0) checks
   Auto Update and unsaved changes on that target at 0x2e91858. */
static int save_profile(struct Selector *s,unsigned slot,int update) {
    if(slot>=7 || !profile_context(s) || stock_profile_exists(slot)!=(unsigned)update ||
       (update ? s->empty!=PROFILE_MANUAL || s->prior!=slot : !profile_blank(s,slot)))
        return 0;
    unsigned old=stock_profile_target();
    if(old>7 || stock_param_allowed(228,slot)) return 0;
    stock_profile_edit(slot);
    int ok=stock_profile_target()==slot && profile_context(s) &&
           (!update || !stock_param_allowed(241,1)) &&
           stock_profile_exists(slot)==(unsigned)update;
    if(ok) {
        stock_profile_save();
        ok=stock_profile_exists(slot) && !stock_param_allowed(226,slot) &&
           (!update || stock_param_allowed(241,1)==2);
    }
    stock_profile_edit(old);
    return ok && stock_profile_target()==old;
}

/* The native tap strip is centred for 1..4 visible options. Hidden (3)
   entries do not occupy a column. Grey entries do but cannot be tapped.
   Re-read the cursor after each arrow, before submitting another event. */
static void selector_poll(void) {
    struct Selector *s=&live_report.selector;
    unsigned target=__atomic_load_n(&s->target,__ATOMIC_ACQUIRE);
    /* Read back the category values after the firmware has finished a
       transaction. Never query SETP from the LCD submission callback. */
    unsigned group=screen.page==CATEGORY?nav.category:0;
    /* Keep the dimmed parent's values for the first undimmed frame.
       The subsequent Q scan still refreshes all linked settings. */
    if(!group) {
        if(screen.page==SELECT_PAGE && wheel_selector(s->index) && nav.category &&
           (s->category&~PARENT_REFRESH)==nav.category) s->category|=PARENT_REFRESH;
        else s->category=0;
    }
    else if(!s->waiting && !s->hold && !target && s->category!=group &&
            group>=3 && group<=9 && photo_root()) {
        static const unsigned char groups[]={3,3,3,COLOR_MENU,COLOR_MENU,COLOR_MENU,
                                            COLOR_MENU,COLOR_MENU,COLOR_MENU,7,8,9};
        _Static_assert(sizeof groups==SELECT_COUNT,"selector group count");
        for(unsigned k=0;k<SELECT_COUNT;++k) {
            if(groups[k]==group) s->parent[k]=stock_param_get(selectors[k].key);
        }
        s->category=group;
        live_refresh();
    }
    if(screen.page!=SELECT_PAGE) s->prompt=0;
    if(screen.page==SELECT_PAGE && s->index==CUSTOM && s->empty==PROFILE_SCAN &&
       !screen.held && !s->hold && !s->waiting && !target) {
        s->empty=0;
        if(profile_context(s)) {
            unsigned mask=0;
            for(unsigned k=0;k<7;++k) if(stock_profile_exists(k)) mask|=1u<<k;
            s->registered=mask;
            if(s->prior<8 || !mask)
                s->empty=s->prior<7 && !stock_setting(243,0)?PROFILE_MANUAL:PROFILE_READY;
        }
        live_refresh();
    }
    unsigned points[6]={1,0,s->point,0,0,0};
    if(s->hold) {
        if(--s->hold) return;
        points[0]=3;
        stock_gesture(4,points);
        ++s->gestures;
        s->age=0;
        return;
    }
    if(!target && !s->waiting) return;
    /* A hardware button can replace the submenu after the touch lift.
       Finish the release above, but never submit its row to another key. */
    if(s->origin!=s->index) {
        s->failed|=1u<<s->origin;
        s->target=s->waiting=0;
        return;
    }
    unsigned i=s->index;
    const struct SelectorMenu *m=&selectors[i];
    if(++s->age>260) { selector_error(s); return; }
    if(screen.held || s->age<6 || live_word(0x20f02e0)) return;
    if(target==OPTIONS+2) {
        unsigned slot=(s->prompt&7)-1;
        if(save_profile(s,slot,!!(s->prompt&PROFILE_REPLACE))) {
            s->registered|=1u<<slot;
            ++s->saved;
            if(s->prompt&PROFILE_REPLACE) s->empty=PROFILE_READY;
        } else { s->error=1; s->empty=PROFILE_SCAN; }
        s->target=s->prompt=0;
        live_refresh();
        return;
    }
    int open=screen.page==SELECT_PAGE && in_menu() && photo_program() &&
       live_word(0x28e76e4)==2 && live_word(0x28e76ec)==m->slot &&
       live_word(0x28e76f8)==m->key && live_word(0x28e7700)==5 &&
       live_word(Q_ROWS)==m->count;
    if(s->waiting) {
        /* A Q gesture normally leaves its list open. Some firmware
           actions pop back to Q. Verify both paths against the body. */
        if(!open && !photo_root()) return;
        if(open && live_word(0x28e76fc)!=s->desired[i]) return;
        s->actual[i]=stock_param_get(m->key);
        ++s->reads;
        if(s->actual[i]!=s->desired[i]) return;
        s->parent[i]=s->actual[i];
        s->verified|=1u<<i;
        if(open && s->waiting==VERIFY_AND_CLOSE) request_option(s,OPTIONS+1);
        s->waiting=0;
        live_refresh();
        return;
    }
    if(!open) { selector_error(s); return; }
    unsigned x=64,y=40;
    if(target==OPTIONS+1) s->target=0;
    else {
        unsigned raw=(target&~OPTION_CONFIRM)-1,visible=live_word(Q_VISIBLE),row=0;
        if(raw>=m->count || option_status(raw) || !visible || visible>m->count) {
            selector_error(s); return;
        }
        unsigned first=live_word(0x28e76f4),cursor=live_word(0x28e76f0);
        unsigned current=live_word(Q_RAW);
        if(current>=m->count || selector_code(i,current)!=live_word(0x28e76fc)) return;
        if(s->sent && (editor.code!=selector_code(i,current) ||
                       first!=editor.first || cursor!=editor.cursor)) {
            if((s->age&3)==0) live_refresh();
            return;
        }
        if(cursor>=visible || cursor-first>=5 || s->sent==cursor+1 ||
           first!=editor.first || cursor!=editor.cursor) return;
        for(unsigned j=0;j<raw;++j) row+=option_status(j)!=3;
        /* Slots 8..11 use the central strip above the third Q row.
           Touching the lower strip here dismisses the setting. */
        y=m->slot<8?205:m->slot<12?341:478;
        if(row-first<5) {
            unsigned width=visible<5?visible:5;
            x=512+166*(row-first)-83*(width-1);
            s->waiting=(target&OPTION_CONFIRM)?VERIFY_AND_CLOSE:VERIFY_OPTION;
            s->target=0;
        } else {
            s->sent=cursor+1;
            x=row<first?64:963;
        }
    }
    s->point=points[2]=x|(y<<16);
    s->hold=10;
    stock_gesture(2,points);
}
