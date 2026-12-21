/* All body access is deferred to the Q scan. Display and touch never call SET. */
#define GFX_CATALOG_DATA
#include "catalog.h"
#undef GFX_CATALOG_DATA
extern unsigned stock_set_setting(unsigned key,unsigned value,unsigned mode);

static int settings_parent(unsigned key) {
    if(key==2115 || key==2124 || key==2133) return stock_param_get(2107)==5;
    if(key==2268) return stock_param_get(2258)==1;
    if(key>=2167 && key<=2170) return stock_param_get(2163)==0;
    if(key>=2336 && key<=2383) return !stock_param_allowed(2335,key-2336);
    if(key>=1294 && key<=1396) return !stock_setting(1292,0) && !stock_setting(3074,0);
    return 1;
}

static int settings_allowed(unsigned key,unsigned index) {
    if(stock_param_allowed(key,index)) return 0;
    /* AF ALL cycles a nonempty set. Never remove the final remaining
       zone, even when the other AF bank still has selections. */
    if(index==1 && key>=2477 && key<=2502) {
        unsigned first=key<2490?2477:2490;
        for(unsigned i=first;i<first+13;i++)
            if(i!=key && stock_param_get(i)==0) return 1;
        return 0;
    }
    return 1;
}

static unsigned settings_read(const struct SettingItem *it) {
    if(!settings_parent(it->key)) return 255;
    unsigned v=it->key==2417?stock_setting(2417,0):stock_param_get(it->key);
    for(unsigned r=0;r<it->count;++r)
        if(setting_options[it->first+r].index==v) return r;
    return 255;
}

_Static_assert(SETTING_ITEMS<=sizeof live_report.fields.values,"Setting cache too small");
enum { SETTINGS_GROUP=257, SETTINGS_FIELD=258 };

/* All menu rows cache *positions*, never SETP codes. In particular the
   active position is zero even when a switch maps to stock index 1 or 3. */
static unsigned settings_cache(unsigned id) {
    const struct SettingItem *it=&setting_items[id];
    struct SettingRows *f=&live_report.fields;
    unsigned v=settings_read(it);
    int valid=v<it->count;
    if(valid && (it->style==SETTING_SWITCH || it->style==SETTING_CHECK))
        valid=settings_allowed(it->key,setting_options[it->first+1-v].index);
    f->locked[id]=!valid;
    f->values[id]=v;
    return v;
}

static void settings_load(struct SettingsPanel *p) {
    const struct SettingGroup *g=&setting_groups[p->group];
    for(unsigned i=0;i<g->count;i++) p->values[i]=settings_cache(g->first+i);
    p->count=g->count;
    p->depth=1;
    ++p->reads;
}

static void settings_category(unsigned c) {
    struct SettingRows *f=&live_report.fields;
    for(unsigned i=0;i<category_rows(c);i++) {
        unsigned id=preference(c,i)-PREF_FIELD;
        if(id<SETTING_ITEMS) settings_cache(id);
    }
    __atomic_store_n(&f->category,c,__ATOMIC_RELEASE);
}

static void settings_request(unsigned req) {
    struct SettingsPanel *p=&live_report.settings;
    if(!p->request || req==SETTINGS_BACK) {
        p->wait_scans=0;
        __atomic_store_n(&p->request,req,__ATOMIC_RELEASE);
    }
}

void settings_open_group(unsigned group) {
    struct SettingsPanel *p=&live_report.settings;
    if(group>=SETTING_GROUPS || p->request) return;
    p->group=group;
    live_report.fields.direct=0;
    settings_request(SETTINGS_GROUP);
}

void settings_open_item(unsigned id,unsigned row) {
    struct SettingsPanel *p=&live_report.settings;
    struct SettingRows *f=&live_report.fields;
    if(id>=SETTING_ITEMS || p->request || f->category!=nav.category || f->locked[id]) return;
    p->item=id;
    f->direct=1;
    f->row=row;
    settings_request(SETTINGS_FIELD);
}

static void settings_close(struct SettingsPanel *p) {
    struct SettingRows *f=&live_report.fields;
    f->offset=f->wheel=0;
    if(p->depth==2 && !f->direct) settings_load(p);
    else {
        p->depth=0;
        f->direct=0;
        live_report.shot.modal=0;
        settings_category(nav.category);
    }
}

/* A setter can return before its getter catches up. On the same parent
   page recheck at most four times, sixteen idle Q scans apart. Never SET. */
enum { READBACK_SCANS=64 };
static int readback_due(uint8_t *scans) {
    return *scans && !(--*scans&15);
}

static void settings_poll(void) {
    struct SettingsPanel *p=&live_report.settings;
    struct SettingRows *f=&live_report.fields;
    unsigned req=__atomic_load_n(&p->request,__ATOMIC_ACQUIRE);
    int parent=screen.page==CATEGORY;
    unsigned modal=live_report.shot.modal;
    /* A transient LCD handoff is not a menu change. Retain a single
       request only while the original still-photo Q root owns it. */
    if((!parent && screen.page!=SETTINGS_PAGE) || (modal && modal!=SETTINGS_PAGE) ||
       !nav.covered || editor.hub || !in_menu() || !photo_program() ||
       live_word(0x28e4fc4) || live_word(0x28e76e4)!=1 ||
       live_word(0x28e76f8)!=10 || live_word(0x28e7700)!=16 ||
       (req && f->category && f->category!=nav.category)) {
        live_report.settings_retry=0;
        f->category=0;
        p->request=0;
        return;
    }
    if(parent==(modal==SETTINGS_PAGE)) return; /* Waiting for the next LCD frame. */
    if(req) live_report.settings_retry=0;
    if(!photo_root() || (req!=SETTINGS_BACK && (screen.held || live_word(0x20f02e0)))) {
        if(!req || ++p->wait_scans<32) return;
        ++p->blocked;
        p->error=1;
        /* Leave the rejected picker on its cached parent. Do not query
           or write the body while its display or settings are busy. */
        if(!parent && p->depth==2) {
            f->wheel=f->offset=0;
            if(f->direct) f->direct=p->depth=live_report.shot.modal=0;
            else { p->depth=1; p->count=setting_groups[p->group].count; }
        }
        goto done;
    }
    if(f->category!=nav.category) {
        p->error=0;
        settings_category(nav.category);
        if(!parent && p->depth==1) settings_load(p);
        live_refresh();
    }
    if(!req) {
        if(p->error && !live_report.menu.target && readback_due(&live_report.settings_retry)) {
            const struct SettingItem *it=&setting_items[p->item];
            unsigned v=settings_read(it);
            if(v<it->count && setting_options[it->first+v].index==p->last_index)
                live_report.settings_retry=p->error=0;
            if(!p->error || v!=f->values[p->item]) {
                if(parent) settings_category(nav.category);
                else if(p->depth==2) settings_close(p);
                else settings_load(p);
                live_refresh();
            }
        }
        return;
    }
    if(parent!=(req==SETTINGS_GROUP || req==SETTINGS_FIELD)) { p->request=0; return; }
    scroll_cancel();
    live_report.menu.focus_page=0;
    p->error=0;
    unsigned row=req-1;
    if(req==SETTINGS_BACK) {
        p->gesture=MENU_CANCEL;
        settings_close(p);
    } else if(req==SETTINGS_GROUP) {
        p->pos[1]=0;
        p->item=setting_groups[p->group].first;
        settings_load(p);
        live_report.shot.modal=SETTINGS_PAGE;
    } else {
        int opening=req==SETTINGS_FIELD || p->depth==1;
        if(req!=SETTINGS_FIELD && row>=p->count) goto done;
        if(req==SETTINGS_FIELD && preference(nav.category,f->row)!=PREF_FIELD+p->item)
            goto done;
        if(opening && !f->direct) {
            f->row=row;
            p->item=setting_groups[p->group].first+row;
        }
        const struct SettingItem *it=&setting_items[p->item];
        if(opening) {
            unsigned prior=settings_read(it);
            if(prior>=it->count || prior!=f->values[p->item] || f->locked[p->item]) {
                ++p->blocked;
                if(f->direct) settings_category(nav.category);
                else settings_load(p);
                goto done;
            }
            p->current=prior;
            if(it->style==SETTING_CHECK || it->style==SETTING_SWITCH) {
                row=1-prior;
            } else {
                unsigned any=0;
                for(unsigned i=0;i<it->count;++i) {
                    p->enabled[i]=settings_allowed(it->key,setting_options[it->first+i].index);
                    any|=p->enabled[i];
                }
                if(!any) { f->locked[p->item]=1; ++p->blocked; goto done; }
                p->pos[2]=input_clip(((int)prior-2)*SETTINGS_STEP,0,settings_limit(it->count));
                f->preview=prior;
                f->offset=0;
                f->wheel=it->style==SETTING_WHEEL;
                p->count=it->count;
                p->depth=2;
                live_report.shot.modal=SETTINGS_PAGE;
                goto done;
            }
        }
        unsigned target=setting_options[it->first+row].index;
        if(row!=p->current) {
            if((!opening && !p->enabled[row]) || !settings_parent(it->key) ||
               !settings_allowed(it->key,target) || settings_read(it)!=p->current ||
               !photo_root() || live_word(0x28e4fc4) || live_word(0x20f02e0) ||
               f->category!=nav.category || __atomic_load_n(&p->request,__ATOMIC_ACQUIRE)!=req) {
                p->error=1;
                ++p->blocked;
            } else {
                p->last_key=it->key;
                p->last_index=target;
                /* Key 2417's normal action enters multi-exposure capture.
                   Only the blending preference belongs to this menu. */
                if(it->key==2417) stock_set_setting(2417,target,0);
                else stock_param_set(it->key,target);
                if(photo_root() && settings_read(it)==row) ++p->writes;
                else { ++p->failures; p->error=1; live_report.settings_retry=READBACK_SCANS; }
            }
        }
        if(photo_root()) {
            if(opening && !f->direct) settings_load(p);
            else settings_close(p);
        }
    }
done:
    __atomic_compare_exchange_n(&p->request,&req,0,0,__ATOMIC_RELEASE,__ATOMIC_RELAXED);
    live_refresh();
}

void settings_down(unsigned y) {
    struct SettingsPanel *p=&live_report.settings;
    struct SettingRows *f=&live_report.fields;
    screen.held=SETTINGS_CONTACT;
    p->gesture=p->request && (y>=SETTINGS_TOP || screen.last_x>=160)?MENU_CANCEL:MENU_TAP;
    if(p->depth==2 && f->wheel) {
        f->start=f->preview;
        f->offset=0;
        scroll_cancel();
    } else if(y>=SETTINGS_TOP && !p->request) {
        if(scroll_begin(SETTINGS_PAGE,y)) p->gesture=MENU_SCROLL;
    } else scroll_cancel();
}

void settings_move(unsigned x,unsigned y,int down) {
    struct SettingsPanel *p=&live_report.settings;
    struct SettingRows *f=&live_report.fields;
    if(screen.page!=SETTINGS_PAGE || editor.origin!=SETTINGS_PAGE ||
       p->gesture==MENU_CANCEL) return;
    int wheel=p->depth==2 && f->wheel;
    int inside=wheel_contains(screen.last_x,screen.last_y);
    if(down) {
        if(x>=1024 || y>=682) return;
        int dx=(int)x-(int)screen.last_x,dy=(int)y-(int)screen.last_y;
        int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
        if(p->gesture==MENU_TAP && (ax>=18 || ay>=18))
            p->gesture=ax>ay?MENU_SWIPE:MENU_SCROLL;
        if(p->gesture==MENU_SCROLL && wheel && inside) {
            int pos=input_clip((int)f->start*WHEEL_STEP-dy,0,(p->count-1)*WHEEL_STEP);
            f->preview=(pos+WHEEL_STEP/2)/WHEEL_STEP;
            f->offset=(int)f->preview*WHEEL_STEP-pos;
            live_refresh();
        } else if(p->gesture==MENU_SCROLL && !wheel) scroll_drag(y);
        else if(p->gesture==MENU_SWIPE || p->gesture==MENU_BACK)
            p->gesture=dx>132 && ay<100?MENU_BACK:MENU_SWIPE;
        return;
    }
    if(p->gesture==MENU_BACK || (p->gesture==MENU_TAP && ((wheel && !inside) ||
       (screen.last_y<SETTINGS_TOP && screen.last_x<160)))) {
        settings_request(SETTINGS_BACK);
    } else if(wheel) {
        unsigned row=p->gesture==MENU_TAP?f->start+wheel_tap_delta(screen.last_y):f->preview;
        f->offset=0;
        if(inside && (p->gesture==MENU_TAP || p->gesture==MENU_SCROLL) &&
           row<p->count && (row==p->current || p->enabled[row])) settings_request(row+1);
        else { f->preview=p->current; live_refresh(); }
    } else if(p->gesture==MENU_SCROLL) scroll_release();
    else if(p->gesture==MENU_TAP && screen.last_y>=SETTINGS_TOP) {
        unsigned row=(screen.last_y-SETTINGS_TOP+p->pos[p->depth])/SETTINGS_STEP;
        if(row<p->count) settings_request(row+1);
    }
}
