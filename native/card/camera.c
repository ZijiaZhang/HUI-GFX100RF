/* GFX100RF 1.14 photo Q. Read the application menu stack at LCD submit.
 * The canvas is exclusively a render target, including for the boot badge. */
#include "panel.h"
#include "canvas.h"
#include "controls.h"
#ifdef GFX_LIVE_PREVIEW
#include "live/preview.h"
#endif

struct Canvas {
    uint64_t pixels, converted, lines;
    uint32_t width, height;
};
struct DisplayState screen __attribute__((section(".stats"))) = {0};
_Static_assert(FIELD_AF+1==11, "Unexpected field count");

/* The last menu record remains populated on exit, so check the active
   mode too. The native Q dispatcher owns key remapping and long presses. */
enum { PHOTO_LIVE=8, PHOTO_Q=49, KEY_Q=44, MENU_ITEM=10, IMAGE_SIZE=1870 };
struct Menu {
    unsigned mode, key, depth, item, count;
};

static unsigned state_word(uintptr_t addr) {
    return *(const volatile uint32_t *)addr;
}
static struct Menu current_menu(void) {
    /* UI_SETP_LANGUAGE, bank 0 at 0x27dfbd0 + 0x52d (1.14 GET 0x1393758).
       SET 0x12dda2c copies the previous locale to 0x20b1215. */
    editor.language=*(const volatile uint8_t *)0x27e00fd;
#ifdef GFX_LIVE_PREVIEW
    live_report.white.type=state_word(0x284943c);
    live_report.white.kelvin=state_word(0x2849440)&65535;
#endif
    editor.cursor=state_word(0x28e76f0);
    editor.first=state_word(0x28e76f4);
    editor.code=state_word(0x28e76fc);
    editor.focus_slot=state_word(0x28e76ec);
    return (struct Menu){
        .mode=state_word(0x28e50ac), .key=state_word(0x28e97c8),
        .depth=state_word(0x28e76e4), .item=state_word(0x28e76f8),
        .count=state_word(0x28e7700)
    };
}

/* XP5 rear LCD layer selection at the regular firmware commit.
   Only suppress the four picture groups while the menu is the front OSD.
   Preserve the output control bits. Never replay a previous mask, since
   the camera may have changed modes on exit. */
enum { REAR_LAYERS=0xff9a0008u, OSD_PRIMARY=0x100000u, PICTURES=0x1111u };
unsigned gfx_layers(uintptr_t address, unsigned enabled) {
    if(address!=REAR_LAYERS) return enabled;
    ++nav.commits;
    nav.last_input=enabled;
    unsigned result=enabled;
    int covered=__atomic_load_n(&nav.covered,__ATOMIC_ACQUIRE);
#ifdef GFX_LIVE_PREVIEW
    /* The PSAM handoff briefly requests the picture without its OSD.
       Keep the current exposure picker on that same powered LCD only.
       Never turn on an inactive output or conceal a shutter/alert page. */
    if(covered && (enabled&PICTURES) && !(enabled&OSD_PRIMARY) &&
       (nav.last_output&OSD_PRIMARY) &&
       !((enabled^nav.last_output)&~(PICTURES|OSD_PRIMARY)) &&
       screen.page==PICK &&
       __atomic_load_n(&live_report.exposure_return.program,__ATOMIC_ACQUIRE) &&
       screen.field==live_report.exposure_return.field &&
       photo_program() && live_lcd())
        result|=OSD_PRIMARY;
#endif
    if(covered && (result&OSD_PRIMARY)) {
        result&=~PICTURES;
        ++nav.opaque_commits;
        if(result!=enabled) ++nav.hidden;
        nav.last_mask=enabled;
        nav.last_opaque=result;
    } else if(nav.opaque_commits && (enabled&PICTURES)) ++nav.restored;
#ifdef GFX_LIVE_PREVIEW
    if(screen.mode==PHOTO_LIVE && !screen.key && enabled!=result) ++live_report.opaque;
#endif
    nav.last_output=result;
    return result;
}

int gfx_shift_x(void) {return nav.shift;}

/* Advance a single four-frame ease-out only after a successful refresh.
   No background thread. New inputs can cancel the remaining phases. */
unsigned gfx_repeat(void) {
#ifdef GFX_LIVE_PREVIEW
    struct Pager *g=&live_report.pager;
    if(scroll_repeat()) return 1;
    if(g->remaining && nav.covered && (screen.page==MAIN || screen.page==HOME ||
                                     screen.page==INTERVAL_PAGE)) {
        int n=(int)--g->remaining;
        g->offset=g->target+(g->start-g->target)*n*n/16;
        ++nav.extra_frames;
        return 1;
    }
#endif
    if(!nav.remaining) return 0;
    if(!nav.covered || nav.no_motion || (screen.page!=MAIN && screen.page!=CATEGORY)) {
        nav.remaining=0;
        nav.shift=0;
        return 0;
    }
    static const int distance[]={0,3,10};
    int step=distance[--nav.remaining];
    nav.shift=nav.shift<0?-step:step;
    ++nav.extra_frames;
    return 1;
}

static void menu_draw(uint32_t *dst, unsigned page, unsigned category) {
    if(screen.page!=page
#ifdef GFX_LIVE_PREVIEW
       && page!=MAIN
       /* Closing a wheel reveals the same stationary parent underneath. */
       && screen.page!=ADJUST_PAGE &&
       !(screen.page==SELECT_PAGE && wheel_selector(live_report.selector.index))
#endif
    ) {
        if(nav.no_motion) nav.shift=0;
        else {
            nav.shift=(screen.page==CATEGORY || screen.page==PICK)?-24:24;
            nav.remaining=3;
            ++nav.animations;
        }
    }
    unsigned values[6];
    for(unsigned i=0;i<4;++i) values[i]=screen.selected[i];
    values[4]=!nav.hide_badge;
    values[5]=!nav.no_motion;
    if(category==2
#ifdef GFX_LIVE_PREVIEW
       && editor.hub
#endif
    ) gfx_focus_hub(dst);
    else gfx_menu(dst,category,values);
    if(page==MAIN) ++nav.main_draws;
    else {++nav.category_draws;nav.categories|=1u<<(category-1);}
}

static void submit(uint32_t *dst, struct Menu m) {
    ++screen.submitted;
    editor.english=gfx_english();
    if (m.mode!=screen.mode || m.key!=screen.key || m.depth!=screen.depth ||
        m.item!=screen.item || m.count!=screen.count) {
#ifdef GFX_LIVE_PREVIEW
        live_report.guard_back=0;
#endif
        unsigned i=screen.transitions++ % 12;
        screen.trace[2*i]=(m.mode&255) | (m.key&255)<<8 | (m.depth&255)<<16 | (m.count&255)<<24;
        screen.trace[2*i+1]=m.item;
        screen.mode=m.mode; screen.key=m.key; screen.depth=m.depth;
        screen.item=m.item; screen.count=m.count;
    }
    read_choices(screen.selected);
    read_values(screen.values,screen.selected);
    unsigned field=screen.field;
    int active=m.mode==PHOTO_Q && m.key==KEY_Q;
    unsigned page=PASS;
    int root=active && m.depth==1 && m.item==MENU_ITEM;
    int size_menu=active && m.depth==2 && m.item==IMAGE_SIZE;
#ifdef GFX_LIVE_PREVIEW
    int q_session=active && (screen.page!=PASS || !m.depth || root);
    root=root && m.count==16;
    size_menu=size_menu && m.count==5 && editor.focus_slot==selectors[SIZE].slot;
    int modal=live_picker(root);
    int drive=m.mode==53 && m.key==18;
    int ready=drive && m.depth==2 && m.count==7 && drive_menu_ready();
    int bridge=drive_cover(active,root,drive,m.mode==PHOTO_LIVE && !m.key,ready);
    if(exposure_cover(active,root,size_menu,m.mode==PHOTO_LIVE && !m.key)) page=PICK;
    else if(bridge) page=DRIVE_PAGE;
    else if(ready)
        page=live_report.interval.open?INTERVAL_PAGE:DRIVE_PAGE;
    else if(modal==FOCUS) page=FOCUS;
    else if(modal>=METER_PAGE) page=(unsigned)modal;
    else if(active && m.depth==2 && m.item==WB_ITEM && m.count==WB_ROWS &&
       editor.focus_slot==3 && editor.first<=WB_COUNT-WB_ROWS &&
       editor.cursor-editor.first<WB_ROWS) {
        struct White *w=&live_report.white;
        if(screen.page!=WB_PAGE) w->first=editor.first;
        else if(w->previous!=editor.cursor && !w->target) {
            scroll_cancel();
            if(screen.held==5 && !w->axis) w->axis=3;
            w->first=editor.first;
        }
        w->previous=editor.cursor;
        page=WB_PAGE;
    } else if(modal==SPIRIT_PAGE) {
        screen.field=0;
        page=SPIRIT_PAGE;
    } else if(modal==PICK) {
        screen.field=field=SENSITIVITY;
        page=PICK;
    } else
#endif
    if(root) {
#ifdef GFX_LIVE_PREVIEW
        if(live_report.pager.dial) {
            field=screen.field=live_report.pager.dial;
            page=PICK;
        } else {
            if(screen.page!=CATEGORY) screen.field=0;
            page=nav.grid?MAIN:nav.category?CATEGORY:HOME;
        }
#else
        if(screen.page==MAIN) {
            nav.category=nav.next;
            nav.grid=nav.next=0;
        }
        if(screen.page!=HOME && screen.page!=CATEGORY) screen.field=0;
        page=nav.category?CATEGORY:HOME;
#endif
#ifndef GFX_LIVE_PREVIEW
    } else if(active && m.depth==2 && m.count==5 && editor.cursor<focus_count(m.item) &&
              editor.first<=(m.item==AF_SUBJECT?2u:0u) &&
              editor.focus_slot==(m.item==AF_AREA?1u:m.item==AF_FACE?13u:14u)) {
        page=FOCUS;
#endif
    } else if(size_menu) {
#ifndef GFX_LIVE_PREVIEW
        if(nav.grid) page=MAIN;
        else
#endif
        if(field>=IRIS && field<=COMP) page=PICK;
    }
#ifdef GFX_LIVE_PREVIEW
    if(page==PASS && active && m.depth==2 && m.count==5 &&
       selector_open(m.item,editor.focus_slot)) page=SELECT_PAGE;
    /* Keep the Live session opaque while the Q list is being populated
       or a reassigned slot returns a different menu. Unrelated modes,
       including long-Q layout editing and camera alerts, stay native. */
    int drive_session=drive && (live_report.drive_pending || screen.page==DRIVE_PAGE ||
                                screen.page==INTERVAL_PAGE || screen.page==UNAVAILABLE_PAGE);
    if(page==PASS && (q_session || drive_session)) {
        page=UNAVAILABLE_PAGE;
        if(!m.depth) ++live_report.opening;
        else ++live_report.unavailable;
    }
    if(screen.page!=page) {
        if(live_report.scroll.page) scroll_cancel();
        live_report.menu.focus_page=0;
        if(page==MAIN || page==HOME || page==PASS) live_report.category_y=0;
    }
    if(page!=UNAVAILABLE_PAGE) live_report.guard_back=0;
    struct Pager *g=&live_report.pager;
    if(!root) g->dial=nav.grid=0;
    if(page!=MAIN && page!=HOME && page!=INTERVAL_PAGE) {
        g->moving=g->remaining=0;
        g->offset=0;
    }
    if(root && screen.page==UNAVAILABLE_PAGE) nav.grid=nav.next=0;
#endif
    if(page!=PICK) editor.active=editor.tracking=0;
    __atomic_store_n(&editor.queued,0,__ATOMIC_RELEASE);
    if(page!=MAIN && page!=CATEGORY) {
        nav.shift=0;
        nav.remaining=0;
    }
    if(page!=PASS) {
        /* Descriptor height includes overscan below the 682-row panel. */
#ifdef GFX_LIVE_PREVIEW
        if((page==HOME || page==MAIN) && (g->moving==1 || g->remaining)) {
            nav.shift=nav.remaining=0;
            gfx_pages(dst,g->offset);
        } else if(page==UNAVAILABLE_PAGE) {
            if(!m.depth) gfx_dashboard(dst,screen.values,screen.selected);
            else unavailable_dialog(dst);
        } else if(page==SELECT_PAGE) selector_dialog(dst);
        else if(page==ADJUST_PAGE) adjust_dialog(dst);
        else if(page==SETTINGS_PAGE) settings_dialog(dst);
        else if(page>=METER_PAGE) shooting_dialog(dst,page);
        else if(page==WB_PAGE) {
            ++live_report.wb_frames;
            white_dialog(dst);
        } else if(page==SPIRIT_PAGE) spirit_dialog(dst);
        else
#endif
        if(page==HOME) {
            gfx_dashboard(dst,screen.values,screen.selected);
#ifndef GFX_LIVE_PREVIEW
            if(!nav.hide_badge) gfx_boot_badge(dst);
#endif
            ++screen.menus;
        } else if(page==PICK) {
            if(screen.page!=PICK || editor.active!=field) slider_begin(field);
            unsigned preview=editor.preview;
            gfx_picker(dst,field,screen.selected[field-1],preview,editor.offset);
            editor.drawn=preview;
            ++editor.previews;
            ++screen.opens;
        } else if(page==FOCUS) {
#ifdef GFX_LIVE_PREVIEW
            unsigned group=live_report.af.group;
            gfx_focus(dst,focus_key(group),focus_choice(group));
            editor.focus_mask|=1u<<group;
            ++editor.focus_draws;
#else
            if(screen.page!=FOCUS && editor.valid) {
                if(editor.last_item==m.item) {
                    ++editor.checked;
                    if(editor.cursor!=editor.requested) ++editor.mismatched;
                }
                editor.valid=0;
            }
            editor.last_code=editor.code;
            gfx_focus(dst,m.item,editor.cursor);
            ++editor.focus_draws;
            editor.focus_mask|=m.item==AF_AREA?1:m.item==AF_FACE?2:4;
#endif
        } else menu_draw(dst,page,page==MAIN?0:nav.category);
    } else {
        screen.field=0;
        nav.grid=nav.next=0;
        if(!active) nav.category=editor.hub=0;
        else if(screen.page!=PASS) ++nav.native_opens;
        if(m.mode==PHOTO_LIVE && !m.key) {
#ifndef GFX_LIVE_PREVIEW
            if(!nav.hide_badge) gfx_boot_badge(dst);
#endif
            ++screen.live;
        }
    }
#ifdef GFX_LIVE_PREVIEW
    if(page!=PASS && live_report.menu.focus_page==page) menu_cursor(dst,page);
#endif
    screen.page=page;
    __atomic_store_n(&nav.covered,page!=PASS,__ATOMIC_RELEASE);
}

void gfx_paint(const struct Canvas *p) {
    if (!p || p->pixels!=0xc0f6000u || p->width!=PANEL_W || p->height!=705) return;
    if (!p->converted || !p->lines) return;
    uint32_t *dst=(uint32_t *)(uintptr_t)p->pixels;
    submit(dst,current_menu());
#ifdef GFX_LIVE_PREVIEW
    /* Paint only the instrument on the existing live OSD. Leave the image
       planes and non-shooting screens entirely under camera control. */
    if(!nav.covered && screen.page==PASS && live_display() &&
       live_word(0x2849518)==8 && (live_layers(live_report.view.preset)&(1u<<LEVEL)))
        spirit_live(dst,live_report.level_ready);
#endif
    if(nav.covered) {
        for(unsigned i=PANEL_W*PANEL_H;i<PANEL_W*705u;++i) dst[i]=gfx_canvas_word(0xff000000u);
    }
}
