/* Dial navigation uses the same targets as touch, including visibility,
   menu provenance, and the original stock commit handshake on selection. */
static unsigned menu_count(unsigned page) {
    if(page==HOME) return 12;
    if(page==MAIN) return MAIN_COUNT;
    if(page==SETTINGS_PAGE) return live_report.settings.count;
    if(page==ADJUST_PAGE) return live_report.adjust.count;
    if(page==CATEGORY) return editor.hub?0:category_rows(nav.category);
    if(page==PICK) return screen.field==IRIS?17:screen.field==SPEED?14:
                          screen.field==SENSITIVITY?22:19;
    if(page==WB_PAGE) return WB_COUNT;
    if(page==SELECT_PAGE) return live_report.selector.index<SELECT_COUNT?
                                   selectors[live_report.selector.index].count:0;
    if(page==FOCUS) return focus_visible(focus_key(live_report.af.group));
    if(page==METER_PAGE) return 4;
    if(page==TOUCH_PAGE) return 3;
    if(page==VIEWS_PAGE) return 6;
    if(page==MIX_PAGE) return 5;
    if(page==DRIVE_PAGE) return 7;
    return 0;
}
/* Return the on-screen location used for both the cursor and activation. */
unsigned menu_point(unsigned page,unsigned row) {
    int x=512,y=490;
    if(page==HOME) {
        static const uint16_t points[][2]={{84,108},{221,108},{379,108},{854,108},
            {201,288},{790,288},{244,490},{909,451},{900,515},{224,614},{376,614},{865,615}};
        x=points[row][0];y=points[row][1];
    } else if(page==MAIN) {
        x=151+241*(row%4);y=136+196*(row/4);
    } else if(page==SETTINGS_PAGE) {
        struct SettingsPanel *c=&live_report.settings;
        y=SETTINGS_TOP+SETTINGS_STEP/2+row*SETTINGS_STEP-c->pos[c->depth];
    } else if(page==CATEGORY) y=category_y(nav.category,row)-live_report.category_y;
    else if(page==FOCUS) {
        x=STRIP_LEFT+(2*row+1)*STRIP_W/(2*menu_count(FOCUS));y=350;
    } else if(page==WB_PAGE) {
        x=230;y=WB_TOP+WB_STEP/2+((int)row-(int)live_report.white.first)*WB_STEP;
    } else if(page==SELECT_PAGE) {
        struct Selector *s=&live_report.selector;
        if(wheel_selector(s->index)) { x=650;y=WHEEL_MID; }
        else if(s->index==CUSTOM) { x=152+240*(row%4); y=218+260*(row/4); }
        else if(!numeric_selector(s->index))
            y=LIST_TOP+LIST_STEP/2+((int)row-(int)s->first)*LIST_STEP;
    } else if(page==VIEWS_PAGE || page==MIX_PAGE) {
        x=row==5?410:920;y=153+90*(row+(page==VIEWS_PAGE && row<5));
    } else if(page==METER_PAGE) { x=164+232*row;y=332; }
    else if(page==TOUCH_PAGE) { x=212+300*row;y=332; }
    else if(page==DRIVE_PAGE) { x=row==6?730:260;y=row==6?612:153+90*row; }
    return (unsigned)x|((unsigned)y<<16);
}

static void menu_activate(unsigned point) {
    struct { uint8_t pad[4],flags,reserved; uint16_t xy[2]; } p={
        .flags=129,.xy={point&65535,point>>16}};
    gfx_contact(&p);
    int native=screen.held==1;
    p.flags=1;
    gfx_contact(&p);
    if(native) menu_defer(screen.to_x,screen.to_y);
}

int menu_command(int turn,int press) {
    struct MenuInput *m=&live_report.menu;
    struct Selector *s=&live_report.selector;
    struct White *w=&live_report.white;
    unsigned page=screen.page,count=menu_count(page);
    struct SettingsPanel *panel=&live_report.settings;
    if((page==SETTINGS_PAGE || page==CATEGORY) && panel->request) return 0;
    if(!count || live_report.adjust.request || screen.held || !nav.covered || m->target || m->hold ||
       s->target || s->waiting || s->hold || s->prompt || w->target || w->busy ||
       live_report.pager.remaining || live_report.shot.command) return 0;
    int fresh=m->focus_page!=page || m->focus_group!=nav.category;
    int exact=page==ADJUST_PAGE || page==PICK || page==WB_PAGE || page==SELECT_PAGE ||
              (page==SETTINGS_PAGE && panel->depth==2);
    if(fresh) {
        m->focus_page=page;
        m->focus_group=nav.category;
        unsigned at=page==ADJUST_PAGE?live_report.adjust.preview:page==PICK?editor.preview:
                    page==SELECT_PAGE?s->prior:page==WB_PAGE?editor.cursor:
                    page==METER_PAGE?live_report.shot.meter:
                    page==DRIVE_PAGE?live_report.shot.drive:0;
        if(page==TOUCH_PAGE) at=touch_row(live_report.shot.touch);
        if(page==FOCUS) at=focus_choice(live_report.af.group)-live_report.af.first;
        if(page==SETTINGS_PAGE) at=panel->depth==2?live_report.fields.preview:
            (unsigned)(panel->pos[panel->depth]+SETTINGS_STEP-1)/SETTINGS_STEP;
        /* Re-enter the visible part of a scrolled list. Prefer the field
           that just changed if its centre is still on screen. */
        if(page==CATEGORY && live_report.category_y) {
            int top=live_report.category_y+CATEGORY_TOP+category_radius(nav.category);
            while(at+1<count && category_y(nav.category,at)<top) ++at;
            unsigned last=live_report.fields.row;
            int y=category_y(nav.category,last)-live_report.category_y;
            if(preference(nav.category,last)==PREF_FIELD+panel->item &&
               y>=CATEGORY_TOP+category_radius(nav.category) && y<=610) at=last;
        }
        if(page==SETTINGS_PAGE && panel->depth==1) {
            unsigned last=live_report.fields.row;
            int y=(int)last*SETTINGS_STEP-panel->pos[1];
            if(last<count && setting_groups[panel->group].first+last==panel->item &&
               y>=0 && y+SETTINGS_TOP+SETTINGS_STEP<=682) at=last;
        }
        m->selected=at<count?at:0;
    }
    if(scroll_active()) scroll_cancel();
    int direction=turn<0?-1:1;
    if(turn && (!fresh || exact)) {
        int at=m->selected;
        do {
            at+=direction;
            if(at<0 || (unsigned)at>=count) break;
            if(page==ADJUST_PAGE && !(live_report.adjust.allowed&(1u<<at))) continue;
            if(page==SETTINGS_PAGE && panel->depth==2 && (unsigned)at!=panel->current &&
               !panel->enabled[at]) continue;
            if(page==SELECT_PAGE && !(s->allowed&(1u<<at)) && !profile_blank(s,at)) continue;
            m->selected=at;
            break;
        } while(1);
    }
    unsigned row=m->selected;
    if(row>=count) { m->focus_page=0; return 0; }
    if(turn) ++m->rotations;
    if(page==SETTINGS_PAGE) {
        struct SettingRows *f=&live_report.fields;
        if(panel->depth==2) { f->preview=row; f->offset=0; }
        if(panel->depth!=2 || !f->wheel) {
            int *pos=&panel->pos[panel->depth],top=row*SETTINGS_STEP;
            *pos=input_clip(*pos,top+SETTINGS_STEP+SETTINGS_TOP-682,top);
            *pos=input_clip(*pos,0,settings_limit(count));
        }
    } else if(page==CATEGORY) {
        int y=category_y(nav.category,row),pos=live_report.category_y;
        if(y-pos>610) pos=y-610;
        if(y-pos<182) pos=y-182;
        live_report.category_y=input_clip(pos,0,category_limit(nav.category));
    } else if(page==ADJUST_PAGE) {
        live_report.adjust.preview=row;
    } else if(page==WB_PAGE) {
        w->first=input_clip((int)row-2,0,WB_COUNT-WB_ROWS);
    } else if(page==SELECT_PAGE) {
        if(selector_list(s->index)) s->first=input_clip((int)row-2,0,count-LIST_ROWS);
        if(wheel_selector(s->index) || numeric_selector(s->index)) s->preview=row;
    } else if(page==PICK) {
        editor.preview=row;
        editor.offset=0;
    }
    if(press && (!fresh || exact)) {
        m->focus_page=0;
        ++m->confirms;
        if(page==SETTINGS_PAGE) settings_request(row+1);
        else if(page==ADJUST_PAGE) adjust_select(row);
        else if(page==SELECT_PAGE && (wheel_selector(s->index) || numeric_selector(s->index))) {
            if(row!=s->prior && (s->allowed&(1u<<row))) {
                s->origin=s->index;
                s->desired[s->index]=selector_code(s->index,row);
                s->requested|=1u<<s->index;
                s->verified&=~(1u<<s->index);
                request_option(s,row+1);
            }
        } else menu_activate(menu_point(page,row));
    }
    live_refresh();
    return 1;
}

/* Use the already decoded direction. Physical keys 129/130 (rear) and
   132/133 (front) have passed the stock direction preference at this point.
   The front encoder can be a GPIO state machine or a timer, depending on
   the board. Neither counter nor GPIO phases are read by the new menu. */
extern void stock_turn(unsigned key,unsigned state);

static int command_context(void) {
    unsigned page=screen.page;
    if(!nav.covered || !menu_count(page)) return 0;
    if(page==DRIVE_PAGE) return drive_menu_ready();
    if(photo_root())
        return page==HOME || page==MAIN || page==CATEGORY || page==ADJUST_PAGE || page==SETTINGS_PAGE ||
               (page==FOCUS && live_report.shot.modal==FOCUS) ||
               page==METER_PAGE || page==TOUCH_PAGE || page==VIEWS_PAGE ||
               page==MIX_PAGE || (page==PICK && (live_report.pager.dial || live_report.input.direct));
    return (page==SELECT_PAGE || page==WB_PAGE || page==PICK) &&
        in_menu() && photo_program() && live_word(0x20f0e08)==1 &&
        live_word(0x20f0e04)==1 && live_word(0x21217c8)==1 &&
        live_word(0x28e76e4)==2 && live_word(0x28e7700)==5 &&
        live_word(0x28e76f8)==screen.item && live_word(0x28e76ec)==editor.focus_slot;
}
static int command_busy(void) {
    return screen.held || live_report.input.request || live_report.menu.target ||
           live_report.pager.remaining || live_report.shot.command;
}
static unsigned command_token(void) {
    if(screen.page==SETTINGS_PAGE) {
        const struct SettingsPanel *c=&live_report.settings;
        return (SETTINGS_PAGE<<1)|(c->depth<<8)|(c->group<<10)|(c->item<<18);
    }
    return (screen.page<<1)|(nav.category<<8)|(screen.item<<16);
}

/* Only the dial reader produces turns. Drain them on the Q scan together
   with keyboard events. No rendering or stock gesture in the dial reader. */
void live_turn(unsigned key,unsigned state) {
    struct MenuInput *m=&live_report.menu;
    if(state!=1 || (key!=129 && key!=130 && key!=132 && key!=133) || !command_context()) {
        ++m->passthrough;
        stock_turn(key,state);
        return;
    }
    menu_activity();
    if(key<132) ++m->rear_turns;
    else ++m->front_turns;
    m->last_key=key;
    unsigned head=m->head;
    if(command_busy() || head-__atomic_load_n(&m->tail,__ATOMIC_ACQUIRE)>=16) {
        ++m->drops;
        return;
    }
    m->events[head&15]=command_token()|(key==130 || key==133);
    __atomic_store_n(&m->head,head+1,__ATOMIC_RELEASE);
}

/* Only consume a full press whose down edge belonged to this menu.
   A held button from live view must not become a confirmation on entry. */
static int command_button(unsigned *held,int down) {
    if(!down) { *held=0; return 0; }
    if(*held) return *held==1;
    if(!command_context()) { *held=2; return 0; }
    *held=1;
    menu_activity();
    if(!command_busy())
        __atomic_store_n(&live_report.menu.key_page,screen.page,__ATOMIC_RELEASE);
    return 1;
}

unsigned live_menu_ok(unsigned sample) {
    return command_button(&live_report.menu.key_down,sample>=3400 && sample<=3520)?4095:sample;
}
unsigned live_rear_press(unsigned line) {
    struct MenuInput *m=&live_report.menu;
    unsigned raw=stock_switch(line);
    if(line!=13) return raw;
    int first=!m->rear_down;
    if(!command_button(&m->rear_down,!raw)) return raw;
    if(first) ++m->rear_press;
    return 1;
}

static void command_poll(void) {
    struct MenuInput *m=&live_report.menu;
    unsigned ok=__atomic_exchange_n(&m->key_page,0,__ATOMIC_ACQ_REL);
    unsigned head=__atomic_load_n(&m->head,__ATOMIC_ACQUIRE),tail=m->tail;
    if(!command_context() || command_busy()) {
        m->cursor_page=0;
        __atomic_store_n(&m->tail,head,__ATOMIC_RELEASE);
        return;
    }
    unsigned id=live_word(0x28e76ec);
    int moved=tail!=head;
    while(tail!=head) {
        unsigned event=m->events[tail++&15];
        if((event&~1u)==command_token()) menu_command(event&1?1:-1,0);
        else ++m->drops;
    }
    __atomic_store_n(&m->tail,tail,__ATOMIC_RELEASE);
    if(ok && ok==screen.page) menu_command(0,1);
    else if(!moved && photo_root() && id<16 && m->cursor_page==screen.page &&
            m->cursor_id<16 && id!=m->cursor_id) {
        /* The focus stick can still move the stock Q cursor. */
        int delta=(int)id-(int)m->cursor_id;
        if(delta>8) delta-=16;
        if(delta< -8) delta+=16;
        menu_command(delta>0?1:-1,0);
    }
    m->cursor_id=id;
    m->cursor_page=screen.page;
}
