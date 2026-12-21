/* Validate native dispatch, palette preservation and input routing.
   The direct level instrument is tested separately from menu submission. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#if !defined(GFX_LIVE_PREVIEW) || !defined(LIVE_TEST) || defined(NDEBUG)
#error "Compile with -DGFX_LIVE_PREVIEW -DLIVE_TEST and assertions enabled"
#endif
#include "../camera.c"
#include "../controls.c"
#include "icons.c"
#include "input.c"

static uint32_t menu_canvas[PANEL_W*PANEL_H];
static unsigned mode=8,key,output=1,pending=1,target=1,observed;
static unsigned wb_event,wb_point;
static struct {
    unsigned enabled,descriptor,rows,shown,raw,status[20],cursor,first;
    unsigned readback,point,down,events,registered,edit,stored;
    unsigned parent_fixture;
    unsigned race,changed,auto_save,deny_save,drop_save;
} qtest;
static unsigned mock_focus[3],focus_reads;
static unsigned focus_writes,focus_deny,focus_drop;
unsigned stock_profile_active(unsigned movie) {
    assert(!movie);
    return qtest.descriptor==226?qtest.readback:7;
}
unsigned stock_profile_target(void) { return qtest.edit; }
void stock_profile_edit(unsigned i) {
    assert(i<=7);
    qtest.edit=i;
    if(i<7 && qtest.race==i+1) qtest.registered|=1u<<i;
}
unsigned stock_profile_exists(unsigned i) { return (qtest.registered>>i)&1; }
void stock_profile_save(void) {
    assert(qtest.edit<7 && !qtest.deny_save);
    if(stock_profile_exists(qtest.edit)) {
        assert(qtest.edit==stock_profile_active(0) && !qtest.auto_save && qtest.changed);
        assert(live_report.selector.prompt==(PROFILE_REPLACE|(qtest.edit+1)));
    }
    ++qtest.stored;
    if(qtest.drop_save) return;
    qtest.registered|=1u<<qtest.edit;
    if(qtest.edit==stock_profile_active(0)) qtest.changed=0;
}
static unsigned osd=8,raw=1,depth=1,wb_edges;
static unsigned touch_movie,settings_busy,activity_suspend,activity_timers=1,activity_state=3;
static struct BodyPose sensor;
static unsigned change_roll_on_read;
static uint32_t iso_limits[8],iso_labels[32];
static struct MockExposure {
    int av,tv;
    unsigned ae,change_av_on_read,change_ae_on_read,change_tv_on_read;
    unsigned published,ae_meter,ui_meter;
} mock_exposure={.av=400,.tv=1100,.ae=(500u<<16)|1100};

static struct MockInterval {
    unsigned fields[6],count,next,status,locked,blocked;
    unsigned prepares,arms,stops,writes,deny,deny_field,drop,interrupt;
} mock_interval={.fields={0,1,0,1,0,0}};

unsigned stock_interval_locked(unsigned item) {
    assert(item==0x62);
    return mock_interval.locked;
}
unsigned stock_interval_blocked(void) {
    return mock_interval.blocked;
}
void stock_interval_prepare(void) {
    ++mock_interval.prepares;
}
void stock_interval_arm(void) {
    ++mock_interval.arms;
    mock_interval.count=0;
    mock_interval.status=1;
}
void stock_interval_refresh(unsigned reason) {
    assert(reason==9);
}
void stock_interval_stop(void) {
    ++mock_interval.stops;
    mock_interval.count=mock_interval.next=mock_interval.status=0;
}

/* At 24 h the stock menu hides smaller units. It also rejects 00:00:00
   and changes the seconds to one when clearing the last larger unit. */
static unsigned mock_interval_limit(unsigned item,unsigned value) {
    const unsigned *f=mock_interval.fields;
    if(item==mock_interval.deny) return 2;
    if(item==1689) {
        assert(value<=6);
        if(mock_interval.deny_field==value+1) return 2;
        if((value==1 || value==2) && f[0]==24) return 2;
        if(value==5 && f[4]==24) return 2;
    }
    return item==1692 && !value && !f[0] && !f[1]?2:0;
}
static void mock_interval_write(unsigned item,unsigned value) {
    static const unsigned max[]={24,59,59,999,24,59};
    unsigned *f=mock_interval.fields;
    assert(!mock_interval.status && value<=max[item-1690]);
    assert(!mock_interval_limit(1689,item-1690) && !mock_interval_limit(item,value));
    ++mock_interval.writes;
    if(item==mock_interval.drop) return;
    f[item-1690]=value;
    if(item==1690 && value==24) f[1]=f[2]=0;
    if(item==1694 && value==24) f[5]=0;
    if(item<=1691 && !f[0] && !f[1] && !f[2]) f[2]=1;
    if(mock_interval.interrupt) mock_interval.status=1;
}

/* Keep the menu, stored profile and active mode independent to catch
   false success when the firmware updates only one of the three. */
static struct MockParam {
    unsigned menu,stored,active,status,writes;
    unsigned drop_menu,drop_stored,drop_active;
} mock_meter,mock_timer={.menu=2},mock_touch;
static struct MockDrive {
    unsigned mode,bracket,speed,other,raw;
    unsigned ready,item,descriptor,child,stored,deny,writes;
    unsigned shutter,iso_step,wb_step,drop_option,drop_active,drop_stored;
    unsigned options[DRIVE_STILLS];
} mock_drive={.raw=1,.ready=1,.item=2548,.descriptor=0x18a3778,.options={0,4,14,1,2,3}};
#include "test_adjust_mock.h"
static struct MockSettings {
    unsigned index[SETTING_ITEMS],deny,drop,writes;
} mock_settings;
static unsigned *mock_setting(unsigned key) {
    if(screen.page==SETTINGS_PAGE || screen.page==CATEGORY)
        for(unsigned i=0;i<SETTING_ITEMS;i++)
            if(setting_items[i].key==key) return &mock_settings.index[i];
    return 0;
}
static void reset_settings_mock(unsigned lang) {
    mock_settings=(struct MockSettings){0};
    for(unsigned i=0;i<SETTING_ITEMS;i++) {
        const struct SettingItem *it=&setting_items[i];
        unsigned v=setting_options[it->first].index;
        if(it->key==338) v=lang==5?6:1;
        else if(it->key==360 || it->key==361 || it->key==1962 || it->key==1965) v=18;
        mock_settings.index[i]=v;
    }
}
static unsigned mock_drive_row(unsigned item) {
    for(unsigned i=0;i<DRIVE_STILLS;++i)
        if(item==drive_choices[i].key) return i;
    return DRIVE_STILLS;
}
static unsigned undo_snapshots;
void stock_menu_snapshot(unsigned action) {
    assert(!action && drive_menu_ready() && !screen.held && !live_report.back);
    ++undo_snapshots;
}
static struct MockParam *mock_param(unsigned item) {
    if(item==1732) return &mock_meter;
    if(item==2175) return &mock_timer;
    assert(item==282);
    return &mock_touch;
}
unsigned stock_param_get(unsigned item) {
    if(qtest.parent_fixture && screen.page==CATEGORY) {
        assert(photo_root() && !screen.held && !settings_busy);
        for(unsigned i=0;i<SELECT_COUNT;++i)
            if(item==selectors[i].key)
                return item==qtest.descriptor?qtest.readback:selector_code(i,0);
    }
    if(focus_count(item)) {
        assert(photo_root() && !screen.held && !settings_busy);
        ++focus_reads;
        return mock_focus[item==AF_AREA?0:item==AF_FACE?1:2];
    }
    unsigned *v=mock_setting(item);
    if(v) return *v;
    if(item==2193) return mock_adjust.selector;
    struct MockBodyParam *body=mock_body_param(item);
    if(body) return body->index;
    /* Six distinct Q values on the Color parent. The WB preset comes
       from the separate body state, just as it does in the camera. */
    if(qtest.enabled && depth==1 && screen.page==CATEGORY && nav.category==4) {
        switch(item) {
            case 1908:return 14;
            case 1982:return 5;
            case 1985:return 6;
            case 1968:return 2;
            case 1990:return 9;
            case 1993:return 4;
        }
    }
    if(qtest.enabled && item==qtest.descriptor) return qtest.readback;
    if(item>=1690 && item<=1695) return mock_interval.fields[item-1690];
    unsigned row=mock_drive_row(item);
    if(row<DRIVE_STILLS) return mock_drive.options[row];
    return mock_param(item)->menu;
}
unsigned stock_param_allowed(unsigned item,unsigned index) {
    if(focus_count(item)) {
        assert(photo_root() && !screen.held && !settings_busy && focus_row(item,index)!=~0u);
        return item==focus_deny;
    }
    if(item==2335 && (screen.page==SETTINGS_PAGE || screen.page==CATEGORY)) return item==mock_settings.deny;
    if(mock_setting(item)) return item==mock_settings.deny;
    if(mock_body_param(item) || mock_iso_param(item)) return mock_adjust_limit(item,index);
    if(item==226) return index!=7 && !stock_profile_exists(index);
    if(item==228) return qtest.deny_save;
    if(item==241) {
        assert(index==1 && qtest.edit<7);
        return qtest.auto_save || !qtest.changed || qtest.edit!=stock_profile_active(0)?2:0;
    }
    if(item>=1689 && item<=1695) return mock_interval_limit(item,index);
    if(item==DRIVE_ROOT_KEY || mock_drive_row(item)<DRIVE_STILLS)
        return mock_drive.deny==item;
    assert(index<(item==2175?3u:4u));
    return mock_param(item)->status;
}
void stock_param_set(unsigned item,unsigned index) {
    assert(item!=2417);
    if(focus_count(item)) {
        assert(photo_root() && !screen.held && !settings_busy && item!=focus_deny);
        ++focus_writes;
        if(item!=focus_drop) mock_focus[item==AF_AREA?0:item==AF_FACE?1:2]=index;
        return;
    }
    unsigned *v=mock_setting(item);
    if(v) {
        assert(item!=mock_settings.deny);
        ++mock_settings.writes;
        if(item!=mock_settings.drop) {
            *v=index;
            if(item==338) editor.language=index==6?5:index==7?6:1;
        }
        return;
    }
    if(mock_body_param(item) || mock_iso_param(item)) {
        mock_adjust_write(item,index);
        return;
    }
    if(item>=1690 && item<=1695) {
        mock_interval_write(item,index);
        return;
    }
    static const unsigned meter[]={0,3,1,2},timer[]={1,4,0};
    unsigned row=mock_drive_row(item);
    if(row<DRIVE_STILLS) {
        static const unsigned drive_modes[]={0,1,2,9,10,5},stored[]={0,3,4,5,6,7};
        static const unsigned bkt_modes[]={5,6,7,11};
        assert(drive_menu_ready());
        assert((row==0 && !index) || (row==1 && (index==4 || index==6)) ||
               (row==2 && index==14) || ((row==3 || row==4) && index<3) ||
               (row==5 && index<4));
        assert(mock_drive.deny!=item && mock_drive.deny!=DRIVE_ROOT_KEY);
        ++mock_drive.writes;
        if(!mock_drive.drop_option) mock_drive.options[row]=index;
        if(!mock_drive.drop_stored) mock_drive.stored=stored[row];
        if(!mock_drive.drop_active) {
            mock_drive.mode=row==5?bkt_modes[index]:drive_modes[row];
            mock_drive.bracket=0;
            mock_drive.speed=row==1?(index==4?4:2):0;
            if(row==3) mock_drive.iso_step=index+1;
            if(row==4) mock_drive.wb_step=index+1;
        }
        return;
    }
    struct MockParam *p=mock_param(item);
    assert(!p->status && index<(item==2175?3u:4u));
    assert(item!=282 || index!=1);
    ++p->writes;
    if(!p->drop_menu) p->menu=index;
    if(!p->drop_stored) p->stored=item==2175?2-index:index;
    if(!p->drop_active) p->active=item==1732?meter[index]:item==2175?timer[index]:index;
}

/* The active profile and the displayed values can disagree. Exercise both
   readbacks independently and count all side effects on rejected input. */
static struct MockWhite {
    unsigned mode,type,cursor,slot,k,red,blue,shown_k;
    int shown[2];
    unsigned writes,applies,drop_k,drop_blue;
} wb={.mode=35,.type=TYPE_K,.cursor=WB_MANUAL,.slot=3,
      .k=10000,.red=7,.blue=11,.shown_k=10000,.shown={2,-2}};
unsigned stock_setting(unsigned item,unsigned factory) {
    if((item==1292 || item==3074) && (screen.page==SETTINGS_PAGE || screen.page==CATEGORY))
        return item==mock_settings.deny;
    if(item==2417 && mock_setting(item)) return *mock_setting(item);
    assert(!factory);
    struct MockBodyParam *body=mock_body_param(item);
    if(body) return body->stored[body->index];
    struct MockIsoParam *iso=mock_iso_param(item);
    if(iso) {
        unsigned bank=item-(iso->key+7);
        assert(bank<3);
        return iso->bank[bank];
    }
    if(item==226) return stock_profile_active(0);
    if(item==243) return qtest.auto_save;
    if(item>=1690 && item<=1695) return mock_interval.fields[item-1690];
    if(item==1696) return mock_interval.count;
    if(item==1697) return mock_interval.next;
    if(item==1698) return mock_interval.status;
    if(item==DRIVE_ROOT_KEY) return mock_drive.stored;
    if(item==1732 || item==2175 || item==282) return mock_param(item)->stored;
    if(item==KEY_K) return wb.k;
    if(item==KEY_RED_K) return wb.red;
    assert(item==KEY_BLUE_K);
    return wb.blue;
}
unsigned stock_set_setting(unsigned item,unsigned value,unsigned bank) {
    if(item==2417 && mock_setting(item)) {
        assert(!bank && value<=3);
        ++mock_settings.writes;
        if(mock_settings.drop!=item) *mock_setting(item)=value;
        return 1;
    }
    assert(item==KEY_K && !bank && value>=2500 && value<=10000 && value%10==0);
    ++wb.writes;
    if(!wb.drop_k) wb.k=value;
    return 1;
}
void stock_wb_kelvin(unsigned k) {
    ++wb.writes;
    wb.shown_k=k;
}
void stock_wb_shift(int value,unsigned slot,unsigned axis) {
    assert((slot==0 || (slot>=10 && slot<=12)) && axis<2 && value>=-9 && value<=9);
    ++wb.writes;
    if(!slot && (!axis || !wb.drop_blue)) wb.shown[axis]=value;
}
void stock_wb_red(int value,unsigned type) {
    assert(type==TYPE_K && value>=-9 && value<=9);
    ++wb.writes;
    wb.red=9-value;
}
void stock_wb_blue(int value,unsigned type) {
    assert(type==TYPE_K && value>=-9 && value<=9);
    ++wb.writes;
    wb.blue=9-value;
}
void stock_wb_apply(unsigned action) {
    assert(!action);
    ++wb.applies;
}
static unsigned rear_raw=1,turn_key,turn_level,turn_calls;
void stock_turn(unsigned button,unsigned state) {
    turn_key=button; turn_level=state; ++turn_calls;
}
unsigned stock_switch(unsigned line) {
    if(line==13) return rear_raw;
    if(line==0xb0008) return mock_drive.raw;
    return line==Q_LINE?raw:9;
}
void stock_gesture(unsigned event,const unsigned *points) {
    if(qtest.enabled) {
        assert(event==(qtest.down?4:2) && points[0]==(qtest.down?3:1));
        if(qtest.down) assert(qtest.point==points[2]);
        qtest.point=points[2];
        qtest.down=!qtest.down;
        ++qtest.events;
        return;
    }
    if(points[2]>>16==205) {
        assert(!points[3] && event==(wb_event?4:2) && points[0]==(wb_event?3:1));
        if(wb_event) assert(points[2]==wb_point);
        wb_event=!wb_event;
        wb_point=points[2];
        return;
    }
    assert(event==(wb_edges?4:2) && points[0]==(wb_edges?3:1));
    assert(points[2]==(896u|(181u<<16)) && !points[3]);
    ++wb_edges;
}
static struct IconLayout layout;
static struct IconSource input;
static uintptr_t expected;
static int error,expect_grid;
static FILE *stock, *fixtures;
static uint32_t reference[16384];
static uint32_t golden[4608/4],length;

const uint32_t *stock_record(uint32_t address) {
    assert(!fseek(stock,address,SEEK_SET));
    assert(fread(reference,1,sizeof reference,stock)==sizeof reference);
    return reference;
}

unsigned live_word(uintptr_t address) {
    if(qtest.enabled) {
        if(address>=Q_STATUS && address<Q_STATUS+sizeof qtest.status)
            return qtest.status[(address-Q_STATUS)/4];
        switch(address) {
            case Q_RAW:return qtest.raw;
            case Q_ROWS:return qtest.rows;
            case Q_VISIBLE:return qtest.shown;
            case 0x28e76ec:return editor.focus_slot;
            case 0x28e76f0:return qtest.cursor;
            case 0x28e76f4:return qtest.first;
            case 0x28e76fc:return editor.code;
            case 0x28e76f8:return depth==2?qtest.descriptor:10;
        }
    }
    if(address>=0x1ba7b38 && address<0x1ba7b38+sizeof iso_limits)
        return iso_limits[(address-0x1ba7b38)/4];
    if(address>=0x1ba8f00 && address<0x1ba8f00+sizeof iso_labels)
        return iso_labels[(address-0x1ba8f00)/4];
    switch(address) {
        case 0x20f0e08: return output;
        case 0x20f0e04: return pending;
        case 0x21217c8: return target;
        case 0x28e50ac: return mode;
        case 0x28e97c8: return key;
        case 0x2849518:return osd;
        case 0x28e4e88:return mock_interval.status?0x3a0000:0;
        case 0x2849358:return wb.mode;
        case 0x2849368:return mock_drive.mode;
        case 0x284936c:return mock_drive.bracket;
        case 0x2849488:return mock_drive.iso_step;
        case 0x284948c:return mock_drive.wb_step;
        case 0x28494cc:return mock_drive.shutter;
        case 0x288eba8:return activity_state;
        case 0x288ebd0:return activity_suspend;
        case 0x288de6c:return activity_timers&1;
        case 0x288de78:return activity_timers&2;
        case 0x288def0:return activity_timers&4;
        case 0x2849568:return 1-stock_param_get(209);
        case 0x284997c:return ((const unsigned[]){0,1,1,2})[stock_param_get(2258)];
        case 0x2849980:return stock_param_get(2258)==2?2:1;
        case 0x2849988:return stock_param_get(2261)/2;
        case 0x2849984:return mock_adjust.peak_busy?0:1+(stock_param_get(2261)&1);
        case 0x28495a4:return mock_drive.other;
        case 0x2849900:return mock_drive.speed;
        case 0x24d3870:return mock_drive.ready;
        case 0x24d1c10:return mock_drive.descriptor;
        case 0x24d1c14:return mock_drive.child;
        case 0x2849434:return mock_meter.active;
        case 0x2849590:return mock_timer.active;
        case 0x28e4f44:return mock_touch.active;
        case 0x28e4fc4:return touch_movie;
        case 0x23320b8:return 400;
        case 0x24ec3a0:return 200000;
        case 0x26b9808:return mock_exposure.published;
        case 0x26b97f4:return mock_exposure.ae_meter;
        case 0x24ec3cc:return mock_exposure.ui_meter;
        case 0x23320bc:return mock_exposure.av+
            (mock_exposure.change_av_on_read && !--mock_exposure.change_av_on_read);
        case 0x24ec398:return mock_exposure.tv+
            (mock_exposure.change_tv_on_read && !--mock_exposure.change_tv_on_read);
        case 0x26b97e8:return mock_exposure.ae+
            (mock_exposure.change_ae_on_read && !--mock_exposure.change_ae_on_read);
        case 0x284943c:return wb.type;
        case 0x2849440:return 0x12340000u|wb.shown_k;
        case 0x2849444:return wb.shown[0];
        case 0x2849448:return wb.shown[1];
        case 0x28e76ec:return wb.slot;
        case 0x28e76f0:return wb.cursor;
        case LEVEL_TIMER:return sensor.timer;
        case LEVEL_STATUS:return (sensor.ready<<8)|1;
        case LEVEL_FAULT:return sensor.fault;
        case LEVEL_PITCH_FAULT:return sensor.pitch_fault;
        case LEVEL_ROLL:return sensor.roll+(change_roll_on_read && !--change_roll_on_read);
        case LEVEL_PITCH:return sensor.pitch;
        case 0x28e76e4:return depth;
        case 0x28e76f8:return mode==53?mock_drive.item:depth==2?WB_ITEM:10;
        case 0x28e7700:return mode==53?7:depth==2?5:16;
        case 0x20f02e0:return settings_busy;
        default: assert(0);
    }
}

int stock_create_icon(void *obj, const struct IconSource *s) {
    assert(obj==&layout && s->vector==expected);
    assert(s->kind==input.kind && s->prefix==input.prefix && s->reserved==input.reserved);
    if(expect_grid) {
        assert(s!=&input && s->vector==input.vector);
        for(unsigned i=0;i<24;++i)
            assert(s->colours[i]==((i>=4 && i<7)?0x3f800000:input.colours[i]));
        ++observed;
        return error;
    }
    assert(!memcmp(s->colours,input.colours,sizeof input.colours));
    if(expected==input.vector) assert(s==&input);
    else {
        assert(s!=&input && !(s->vector&7));
        assert(!memcmp((const void *)s->vector,golden,length));
    }
    ++observed;
    return error;
}

static void dispatch(uintptr_t vector) {
    unsigned before=observed;
    struct IconSource backup=input;
    expected=vector;
    assert(live_create(&layout,&input,&layout)==error);
    assert(observed==before+1);
    assert(!memcmp(&input,&backup,offsetof(struct IconSource,colours)+sizeof input.colours));
}

static void icons(void) {
    input.prefix=0x1234;
    input.reserved=0x9911;
    for(unsigned i=0;i<24;++i) input.colours[i]=1000+i;
    for(unsigned i=0;i<SHAPES;++i) {
        const struct Shape *s=&shapes[i];
        assert(!i || s->id>shapes[i-1].id);
        layout.id=s->id;
        layout.layer=s->layer;
        input.vector=s->original;
        input.kind=s->kind;
        assert(fread(&length,4,1,fixtures)==1 && length<=sizeof golden);
        assert(fread(golden,1,length,fixtures)==length);
        dispatch((uintptr_t)workspace);
        layout.layer=13; dispatch(input.vector); layout.layer=s->layer;
        input.kind=3-s->kind; dispatch(input.vector); input.kind=s->kind;
        ++input.vector; dispatch(input.vector); --input.vector;
        output=2; dispatch(input.vector); output=1;
        pending=2; dispatch(input.vector); pending=1;
        target=3; dispatch(input.vector); target=1;
        mode=49; dispatch(input.vector); mode=8;
        key=44; dispatch(input.vector); key=0;
        assert(live_report.hits[i]==1);
    }
    error=-1;
    dispatch((uintptr_t)workspace);
    error=0;
    layout.id=0; dispatch(input.vector);
    layout.id=0xffffffff; dispatch(input.vector);
    assert(live_report.calls==observed && live_report.failed==1 && live_report.unknown==2);
    assert(live_report.replaced==SHAPES && live_report.other_mode==2*SHAPES);
    assert(live_report.mismatch==3*SHAPES && live_report.other_screen==3*SHAPES);
}

static void focus_display_test(void) {
    /* Reuse the last verified native shape and its original fixture. */
    layout.id=shapes[SHAPES-1].id;
    assert(live_lcd() && live_display());
    mode=17;
    for(unsigned program=33;program<=36;++program) {
        wb.mode=program;
        assert(live_display() && !live_lcd());
        dispatch((uintptr_t)workspace);
        assert(!touch_target(512,15));
        assert(live_disp(2874)==2874 && live_disp(4095)==4095);
    }
    wb.mode=45;
    assert(!live_display()); dispatch(input.vector);
    wb.mode=35;
    key=44; assert(!live_display()); dispatch(input.vector); key=0;
    target=2; assert(!live_display()); dispatch(input.vector); target=1;
    pending=2; assert(!live_display()); dispatch(input.vector); pending=1;
    output=2; assert(!live_display()); dispatch(input.vector); output=1;
    mode=16; assert(!live_display()); dispatch(input.vector);
    mode=15; assert(!live_display()); dispatch(input.vector);
    mock_touch.active=3;
    assert(live_display() && !live_lcd()); dispatch((uintptr_t)workspace);
    mock_touch.active=0;
    mode=8;
    assert(live_lcd() && live_display());
}

static void grid_test(void) {
    layout.id=0xff000000;layout.layer=16;
    input.colours[4]=input.colours[5]=input.colours[6]=0;
    input.colours[7]=0x3efefeff;
    expect_grid=1;
    dispatch(input.vector);
    expect_grid=0;
    mode=49; dispatch(input.vector);mode=8;
    layout.layer=15; dispatch(input.vector);layout.layer=16;
    input.colours[6]=0x3f800000;dispatch(input.vector);
    input.colours[6]=0;input.colours[7]=0x3f800000;dispatch(input.vector);
    assert(live_report.view.grid_paints==1);
}

static void original_icon_test(void) {
    static const unsigned slots[]={0x779,0x605,0x49d,0x59f,0x98,0x4d2};
    input.kind=2;
    for(unsigned i=0;i<6;++i) {
        layout.layer=i?11:9;
        layout.id=0xff000000+slots[i];
        dispatch(input.vector);
        mode=49;dispatch(input.vector);mode=8;
        output=2;dispatch(input.vector);output=1;
        layout.layer=15;dispatch(input.vector);
    }
    assert(!live_report.spirit.drawings);
}

static uint32_t pose_word(int roll,int pitch) {
    return POSE_TAG<<24 | (unsigned)(pitch+900)<<12 | (unsigned)(roll+900);
}
static void pose_test(void) {
    struct Spirit *s=&live_report.spirit;
    int a[]={11,22};
    assert(s->marker==LEVEL_MAGIC && !spirit_pose(a,1));
    s->sample=pose_word(0,0)^0x01000000;
    assert(!spirit_pose(a,0));
    s->sample=pose_word(901,0);assert(!spirit_pose(a,0));
    s->sample=pose_word(0,901);assert(!spirit_pose(a,0));
    assert(a[0]==11 && a[1]==22);
    s->sample=pose_word(-900,900);
    assert(spirit_pose(a,1) && a[0]==-900 && a[1]==900);
    s->sample=pose_word(900,-900);
    assert(spirit_pose(a,0) && a[0]==900 && a[1]==-900);
    assert(spirit_offset(-1800)==150 && spirit_offset(1800)==-150);
    assert(spirit_offset(-100)==150 && spirit_offset(100)==-150);
    assert(spirit_offset(-4)==6 && spirit_offset(4)==-6);
    for(int i=-3;i<=3;++i) assert(!spirit_offset(i));
    s->sample=0;
}

static void body_pose_test(void) {
    struct BodyPose *p=&live_report.body;
    struct Spirit *s=&live_report.spirit;
    int a[2]={11,22};
    assert(!body_sample() && !p->source && !spirit_pose(a,0));
    assert(a[0]==11 && a[1]==22);
    s->sample=pose_word(33,-21);
    assert(body_sample()==s->sample && p->source==2 && !p->packed);
    sensor=(struct BodyPose){.timer=1,.ready=1};
    /* A genuine level reading must win over a nonzero simulator sample. */
    assert(body_sample()==pose_word(0,0) && p->source==1);
    assert(spirit_pose(a,0) && !a[0] && !a[1]);
    static const struct {unsigned roll,pitch; int x,y;} poses[]={
        {1,3599,-1,-1},{3599,1,1,1},{45,81,-45,81},{3555,3519,45,-81},
        {900,2700,-900,-900},{2700,900,900,900}
    };
    for(unsigned i=0;i<sizeof poses/sizeof *poses;++i) {
        sensor.roll=poses[i].roll;
        sensor.pitch=poses[i].pitch;
        assert(body_sample()==pose_word(poses[i].x,poses[i].y));
        assert(spirit_pose(a,0) && a[0]==poses[i].x && a[1]==poses[i].y);
    }
    /* The producer changes between the two reads. Preserve the last good
       pair without publishing a mixture of two different samples. */
    live_report.view.preset=LEVEL;
    assert(live_switch(Q_LINE) && s->observed==pose_word(900,900));
    unsigned accepted=p->accepted,unstable=p->unstable;
    sensor.roll=12; sensor.pitch=3580;
    change_roll_on_read=2;
    assert(live_switch(Q_LINE) && s->observed==pose_word(900,900));
    assert(p->unstable==unstable+1 && p->accepted==accepted && p->packed==s->observed);
    assert(live_switch(Q_LINE) && s->observed==pose_word(-12,-20));
    sensor.fault=1;
    assert(live_switch(Q_LINE) && s->observed==s->sample && p->source==2 && !p->packed);
    assert(spirit_pose(a,0) && a[0]==33 && a[1]==-21);
    live_report.view.preset=BASIC;
    s->sample=0;
    sensor.fault=0;
    sensor.pitch_fault=1; assert(!body_sample()); sensor.pitch_fault=0;
    sensor.timer=0; assert(!body_sample()); sensor.timer=1;
    sensor.ready=0; assert(!body_sample());
    sensor.ready=2; assert(!body_sample()); sensor.ready=1;
    static const unsigned invalid[]={901,1800,2699,3600,UINT32_MAX};
    unsigned unavailable=p->unavailable;
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;++i) {
        sensor.roll=invalid[i]; sensor.pitch=0;
        assert(!body_sample() && !spirit_pose(a,0));
        sensor.roll=0; sensor.pitch=invalid[i];
        assert(!body_sample() && !spirit_pose(a,0));
    }
    assert(p->unavailable==unavailable+2*(sizeof invalid/sizeof *invalid));
    assert(!p->source && !p->packed && p->reads==p->accepted+p->unavailable+p->unstable);
    sensor=(struct BodyPose){0};
    s->observed=0;
}

static void gauge_test(void) {
    /* Validate geometry and masks from the two-axis painter. No scene,
       vector slots, background image or matching against LCD colours. */
    struct Spirit *s=&live_report.spirit;
    struct Spirit saved=*s;
    static const struct {
        int roll,pitch;
        unsigned x,y,mask;
    } cases[]={
        {40,0,452,385,0x25}, {-40,0,572,385,0x25},
        {0,25,512,348,0x19}, {0,-25,512,422,0x19},
        {3,-3,512,385,0x31}, {-4,4,518,379,0x0d},
        {900,-900,362,535,0x0d}, {-900,900,662,235,0x0d}
    };
    s->sample=pose_word(0,-77);
    for(unsigned i=0;i<sizeof cases/sizeof *cases;++i) {
        live_report.body.packed=pose_word(cases[i].roll,cases[i].pitch);
        unsigned before=s->paints;
        int ready=spirit_snapshot();
        assert(ready);
        spirit_live(menu_canvas,ready);
        assert(s->paints==before+1 && s->visible==cases[i].mask);
        assert(live_report.roll_x==cases[i].x && live_report.pitch_y==cases[i].y);
        assert(s->both==(s->visible==0x31));
    }
    s->custom=s->valid=1;
    s->zero[0]=40; s->zero[1]=-15;
    live_report.body.packed=pose_word(40,-15);
    spirit_live(menu_canvas,spirit_snapshot());
    assert(s->visible==0x32 && s->both && live_report.roll_x==512 && live_report.pitch_y==385);
    live_report.body.packed=s->sample=0;
    spirit_live(menu_canvas,spirit_snapshot());
    assert(s->visible==2 && !s->both && !live_report.roll_x && !live_report.pitch_y);
    *s=saved;
}

static void exposure_value_test(void) {
    struct MockExposure saved=mock_exposure;
    struct ExposureValue e=live_exposure_value();
    assert(e.f10==40 && e.denominator==2000);
    assert(e.valid && e.ev10==150 && e.ev100_10==150 && e.iso==100 && !e.meter_valid);
    assert(!exposure_iso(399) && exposure_iso(400)==50);
    assert(exposure_iso(519)==100 && exposure_iso(520)==125);
    assert(exposure_iso(1389)==25600 && exposure_iso(1390)==51200);
    assert(exposure_iso(1400)==51200 && !exposure_iso(1401));
    mock_exposure.published=0x100;
    mock_exposure.ae_meter=(859u<<16)|317;
    mock_exposure.ui_meter=(10u<<16)|317;
    assert(!live_exposure_value().meter_valid);
    wb.mode=36;
    e=live_exposure_value();
    assert(e.meter_valid && e.meter10==32 && e.ev10==150);
    mock_exposure.published=0;
    assert(!live_exposure_value().meter_valid);
    mock_exposure.published=0x100;
    mock_exposure.ui_meter=(9u<<16)|317;
    assert(!live_exposure_value().meter_valid);
    mock_exposure.ui_meter=(10u<<16)|316;
    assert(!live_exposure_value().meter_valid);
    mock_exposure.ae_meter=(859u<<16)|(uint16_t)-137;
    mock_exposure.ui_meter=((unsigned)(uint8_t)-4<<16)|(uint16_t)-137;
    e=live_exposure_value();
    assert(e.meter_valid && e.meter10==-14);
    /* Include true zero, sign changes and readings outside the scale. */
    static const int delta[]={0,-4,5,-5,500,-501,645,-1520};
    static const int third[]={0,0,0,0,15,-15,15,-15};
    static const int shown[]={0,0,1,-1,50,-50,65,-152};
    for(unsigned i=0;i<sizeof delta/sizeof *delta;++i) {
        mock_exposure.ae_meter=(uint16_t)delta[i];
        mock_exposure.ui_meter=((unsigned)(uint8_t)third[i]<<16)|(uint16_t)delta[i];
        e=live_exposure_value();
        assert(e.meter_valid && e.meter10==shown[i] && e.ev10==150);
    }
    mock_exposure.ae=1100;
    assert(!live_exposure_value().meter_valid);
    mock_exposure=saved;
    wb.mode=35;
    mock_exposure.change_ae_on_read=2;
    assert(!live_exposure_value().valid);
    mock_exposure.change_av_on_read=2;
    assert(!live_exposure_value().valid);
    mock_exposure.change_tv_on_read=2;
    assert(!live_exposure_value().valid);
    mock_exposure.tv=1099;
    assert(!live_exposure_value().valid);
    mock_exposure.tv=-415;
    mock_exposure.ae=(600u<<16)|(uint16_t)mock_exposure.tv;
    e=live_exposure_value();
    assert(e.valid && e.ev10==-2 && e.ev100_10==-12 && e.iso==200 && !e.meter_valid);
    mock_exposure.ae=(uint16_t)mock_exposure.tv;
    e=live_exposure_value();
    assert(e.valid && e.ev10==-2 && !e.iso && !e.meter_valid);
    mock_exposure.av=399; assert(!live_exposure_value().valid);
    mock_exposure.av=901; assert(!live_exposure_value().valid);
    mock_exposure.av=900;
    mock_exposure.tv=1501;
    mock_exposure.ae=(500u<<16)|1501;
    assert(!live_exposure_value().valid);
    mock_exposure.tv=-1201;
    mock_exposure.ae=(500u<<16)|(uint16_t)mock_exposure.tv;
    assert(!live_exposure_value().valid);
    mock_exposure=saved;
}

static void interval_settings_test(void) {
    struct MockInterval saved=mock_interval;
    struct IntervalValues v;
    assert(interval_read(&v) && v.seconds==60 && v.frames==1 && !v.delay);
    assert(!interval_read(NULL) && !interval_set(NULL));
    static const struct IntervalValues invalid[]={
        {0,1,0},{86401,1,0},{10,1000,0},{10,1,1441},{UINT32_MAX,1,0}
    };
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;++i)
        assert(!interval_set(&invalid[i]));
    assert(!mock_interval.writes);
    static const unsigned corrupt[][6]={
        {0,0,0,1,0,0},{24,0,1,1,0,0},{25,0,0,1,0,0},{0,60,0,1,0,0},
        {0,0,60,1,0,0},{0,0,1,1000,0,0},{0,0,1,1,24,1},{0,0,1,1,0,60}
    };
    for(unsigned i=0;i<sizeof corrupt/sizeof *corrupt;++i) {
        memcpy(mock_interval.fields,corrupt[i],sizeof corrupt[i]);
        assert(!interval_read(&v) && v.seconds==60 && v.frames==1 && !v.delay);
    }
    mock_interval=saved;
    static const struct IntervalValues cases[]={
        {1,0,0},{3600,999,1440},{86400,100,0},{86399,1,1439},
        {86400,0,1440},{61,999,1},{60,1,60},{59,3,59},{1,1,5}
    };
    assert(interval_step(cases[0],0,1).seconds==3601);
    assert(interval_step(cases[0],1,-1).seconds==1);
    assert(interval_step(cases[1],2,-1).seconds==3599);
    assert(interval_step(cases[3],2,2).seconds==86400);
    assert(interval_step(cases[0],3,-1).frames==0);
    assert(interval_step(cases[1],3,1).frames==999);
    assert(interval_step(cases[3],4,1).delay==1440);
    assert(interval_step(cases[6],5,-1).delay==59);
    assert(interval_step(cases[0],5,-1).delay==0);
    for(unsigned i=0;i<sizeof cases/sizeof *cases;++i) {
        const struct IntervalValues *want=&cases[i];
        assert(interval_set(want) && interval_read(&v));
        assert(v.seconds==want->seconds && v.frames==want->frames && v.delay==want->delay);
        unsigned writes=mock_interval.writes;
        assert(interval_set(want) && mock_interval.writes==writes);
    }
    /* The new request changes frames first, then delay. A rejected or
       unconfirmed frame count must never cascade into another write. */
    unsigned writes=mock_interval.writes;
    for(unsigned status=1;status<=2;++status) {
        mock_interval.status=status;
        assert(interval_read(&v) && !interval_set(&cases[0]));
    }
    mock_interval.status=0;
    mock_interval.deny=1689; assert(!interval_set(&cases[0]));
    mock_interval.deny=1693; assert(!interval_set(&cases[0]));
    mock_interval.deny=0; mock_interval.deny_field=4;
    assert(!interval_set(&cases[0]) && mock_interval.writes==writes);
    mock_interval.deny_field=0; mock_interval.drop=1693;
    assert(!interval_set(&cases[0]) && mock_interval.writes==writes+1);
    mock_interval.drop=0; mock_interval.interrupt=1;
    assert(!interval_set(&cases[0]) && mock_interval.writes==writes+2);
    assert(interval_read(&v) && !v.frames && v.delay==5);
    assert(!mock_interval.prepares && !mock_interval.arms && !mock_interval.stops);
    mock_interval=saved;
}

static void metering_test(void) {
    struct MockParam saved=mock_meter;
    for(unsigned i=0;i<4;++i) {
        assert(metering_allowed(i) && metering_commit(i));
        assert(metering_read()==i && mock_meter.stored==i && mock_meter.writes==i);
        assert(metering_commit(i) && mock_meter.writes==i);
    }
    assert(!metering_commit(4) && !metering_commit(UINT32_MAX));
    for(unsigned i=1;i<=3;++i) {
        mock_meter.status=i;
        assert(!metering_allowed(0) && !metering_commit(0));
    }
    mock_meter.status=0;
    wb.mode=45;
    assert(metering_read()==METERING_UNAVAILABLE && !metering_commit(0));
    wb.mode=35;
    mock_meter.stored=0;
    assert(!metering_commit(1) && mock_meter.writes==3);
    mock_meter=(struct MockParam){.active=4};
    assert(metering_read()==METERING_UNAVAILABLE && !metering_commit(1));
    mock_meter=(struct MockParam){.menu=UINT32_MAX};
    assert(metering_read()==METERING_UNAVAILABLE && !metering_commit(1));
    mock_meter=(struct MockParam){.drop_menu=1};
    assert(!metering_commit(1) && mock_meter.writes==1);
    mock_meter=(struct MockParam){.drop_active=1};
    assert(!metering_commit(2) && mock_meter.writes==1);
    mock_meter=(struct MockParam){.drop_stored=1};
    assert(!metering_commit(3) && mock_meter.writes==1);
    mock_meter=saved;
}

static void drive_option_test(void) {
    struct MockDrive saved=mock_drive;
    assert(drive_slot(0)==~0u && !drive_option(0,0));
    assert(drive_slot(1)==~0u && !drive_option(1,1));
    assert(drive_slot(DRIVE_STILLS)==~0u && !drive_option(DRIVE_STILLS,0));
    assert(drive_commit(1) && drive_slot(1)==0 && mock_drive.speed==4);
    assert(drive_option(1,1) && drive_slot(1)==1);
    assert(mock_drive.options[1]==6 && mock_drive.speed==2);
    unsigned writes=mock_drive.writes;
    mock_drive.shutter=1;
    assert(!drive_option(1,0));
    mock_drive.shutter=0;
    mock_drive.deny=2556;
    assert(!drive_option(1,0));
    mock_drive.deny=0;
    mock_drive.ready=0;
    assert(!drive_option(1,0));
    mock_drive.ready=1;
    assert(!drive_option(1,2) && mock_drive.writes==writes);
    assert(drive_option(1,0) && drive_slot(1)==0);
    assert(mock_drive.options[1]==4 && mock_drive.speed==4);
    assert(drive_commit(2) && drive_slot(2)==~0u && !drive_option(2,0));

    /* ISO and WB bracket steps use one-based live values. The generic
       bracket selector instead switches between four active drive modes. */
    static const unsigned bkt_modes[]={5,6,7,11};
    for(unsigned row=3;row<=5;++row) {
        unsigned count=row==5?4:3;
        assert(drive_commit(row) && drive_slot(row)==mock_drive.options[row]);
        for(unsigned slot=0;slot<count;++slot) {
            assert(drive_option(row,slot) && drive_slot(row)==slot);
            assert(mock_drive.options[row]==slot);
            if(row==3) assert(mock_drive.iso_step==slot+1);
            if(row==4) assert(mock_drive.wb_step==slot+1);
            if(row==5) assert(mock_drive.mode==bkt_modes[slot]);
        }
        writes=mock_drive.writes;
        assert(!drive_option(row,count) && !drive_option(row,UINT32_MAX));
        assert(mock_drive.writes==writes);
        if(row==3 || row==4) {
            unsigned *step=row==3?&mock_drive.iso_step:&mock_drive.wb_step;
            *step=0;
            assert(drive_slot(row)==~0u && !drive_option(row,1));
            *step=4;
            assert(drive_slot(row)==~0u && !drive_option(row,1));
            *step=3;
        }
    }
    struct MockDrive before=mock_drive;
    mock_drive.drop_option=1;
    assert(!drive_option(5,0) && mock_drive.writes==before.writes+1);
    mock_drive=before;
    mock_drive.drop_active=1;
    assert(!drive_option(5,0) && mock_drive.writes==before.writes+1);
    mock_drive=before;
    mock_drive.drop_stored=1;
    assert(!drive_commit(3) && mock_drive.writes==before.writes+1);
    mock_drive=saved;
}

static void drive_test(void) {
    struct MockDrive saved=mock_drive;
    unsigned ticks=live_report.view.ticks;
    assert(!drive_commit(1) && !mock_drive.writes);
    assert(drive_open() && !drive_open());
    mode=49;
    assert(live_switch(DRIVE_GPIO) && !live_report.drive_remaining);
    mode=8;
    assert(drive_open());
    live_report.view.ticks+=Q_SAMPLES+5;
    assert(live_switch(DRIVE_GPIO) && !live_report.drive_remaining);
    live_report.view.ticks=ticks;
    assert(drive_open());
    mock_drive.raw=0;
    assert(!live_switch(DRIVE_GPIO) && !live_report.drive_remaining);
    mock_drive.raw=1;
    assert(drive_open());
    for(unsigned i=0;i<Q_SAMPLES;++i) assert(!live_switch(DRIVE_GPIO));
    assert(live_switch(DRIVE_GPIO) && !live_report.drive_remaining);

    mode=53; key=18; depth=2;
    assert(drive_menu_ready() && drive_read()==0 && !drive_open());
    drive_option_test();
    mock_drive.child=1; assert(!drive_commit(1)); mock_drive.child=0;
    mock_drive.ready=0; assert(!drive_commit(1)); mock_drive.ready=1;
    ++mock_drive.descriptor; assert(!drive_commit(1)); --mock_drive.descriptor;
    pending=2; assert(!drive_commit(1)); pending=1;
    mock_drive.options[1]=5; assert(!drive_commit(1)); mock_drive.options[1]=4;
    mock_drive.deny=DRIVE_ROOT_KEY; assert(!drive_commit(1));
    mock_drive.deny=2556; assert(!drive_commit(1)); mock_drive.deny=0;
    assert(!drive_commit(DRIVE_STILLS) && !mock_drive.writes);
    for(unsigned i=0;i<DRIVE_STILLS;++i) {
        assert(drive_commit(i) && drive_read()==i);
        assert(drive_commit(i) && mock_drive.writes==i);
    }
    assert(drive_commit(0) && mock_drive.writes==DRIVE_STILLS);
    mock_drive.bracket=1;
    assert(drive_read()==5 && drive_slot(5)==0);
    mock_drive.mode=1;
    assert(drive_read()==~0u && !drive_commit(0));
    mock_drive.bracket=0; mock_drive.speed=3;
    assert(drive_read()==~0u);
    mock_drive=saved;
    mode=8; key=0; depth=1;
}

static int contact(int pressed,unsigned x,unsigned y) {
    struct { uint8_t pad[4],flags,reserved; uint16_t xy[2]; } point={
        .flags=pressed?129:1,.xy={x,y}};
    gfx_contact(&point);
    return point.flags&128;
}
static void touch_tests(void) {
    const struct Menu shoot={8,0,0,0,0}, menu={49,44,1,10,16};
    struct LiveInput *p=&live_report.input;
    assert(contact(1,943,87));contact(0,0,0);
    p->targets=65536|889;
    osd=2;assert(contact(1,50,101));contact(0,0,0);
    osd=5;assert(contact(1,943,84));contact(0,0,0);
    osd=8;assert(contact(1,943,146));contact(0,0,0);
    assert(!contact(1,940,83));contact(1,790,88);contact(0,0,0);
    assert(!p->request && p->cancelled==1);
    assert(!contact(1,46,83));mode=49;contact(0,0,0);mode=8;
    assert(!p->request && p->cancelled==2);
    assert(!contact(1,50,90));osd=2;contact(0,0,0);osd=8;
    assert(!p->request);
    assert(!contact(1,939,88));contact(0,0,0);
    assert(p->request==GAIN && live_switch(91)==9);
    for(int i=0;i<Q_SAMPLES;++i) assert(!live_switch(Q_LINE));
    mode=49;key=44;depth=0;
    assert(live_switch(Q_LINE) && p->request==GAIN);
    depth=1;
    submit(menu_canvas,menu);
    assert(nav.covered && screen.page==PICK && editor.active==SENSITIVITY);
    assert(live_switch(Q_LINE) && !p->request);
    submit(menu_canvas,menu);
    assert(screen.page==PICK);
    mode=8;key=0;
    submit(NULL,shoot);
    assert(!p->direct && screen.page==PASS && !nav.covered);
    contact(1,47,93);contact(0,0,0);
    for(int i=0;i<Q_SAMPLES;++i) assert(!live_switch(Q_LINE));
    mode=49;key=44;
    submit(menu_canvas,menu);
    for(int i=0;i<80;++i) assert(live_switch(Q_LINE));
    assert(wb_edges==2 && !p->request && screen.page==HOME);
    contact(1,512,672);contact(1,524,273);contact(0,0,0);
    assert(p->request==EDGE_OUT);
    for(int i=0;i<Q_SAMPLES;++i) assert(!live_switch(Q_LINE));
    assert(live_switch(Q_LINE) && !p->request);
    mode=8;key=0;
    submit(NULL,shoot);
    contact(1,512,14);contact(1,520,211);contact(0,0,0);
    assert(p->request==EDGE_IN);
    raw=0;
    assert(!live_switch(Q_LINE) && !p->request);
    raw=1;
    contact(1,43,85);contact(0,0,0);
    for(int i=0;i<=WAIT_ROOT;++i) live_switch(Q_LINE);
    assert(!p->request && !p->age && wb_edges==2);
    struct Guides *v=&live_report.view;
    assert(live_disp(10)==10);
    for(unsigned next=GRAPH;next<=COMBINED;++next) {
        for(unsigned tick=0;tick<18;++tick) assert(live_disp(2874)==4095);
        assert(live_disp(4095)==4095 && v->preset==next);
    }
    assert(live_disp(2874)==2874 && live_disp(4095)==4095);
    v->shown=GRAPH_HOME;
    assert(!contact(1,70,540));contact(1,150,500);contact(0,0,0);
    assert(!v->drags && !v->hist);
    assert(!contact(1,70,540));
    for(int i=0;i<24;++i) live_switch(Q_LINE);
    pending=2; v->shown=0;
    contact(1,1012,84);contact(0,0,0);
    pending=1;
    assert(v->drags==1 && v->hist==((166u<<16)|(1016-GRAPH_W)));
    v->shown=GRAPH_HOME;
    contact(1,70,540);
    v->preset=THIRDS;
    contact(1,75,550);contact(0,0,0);
    assert(v->drags==1 && !p->action);
    v->shown=0;
    assert(contact(1,70,540));contact(0,0,0);
    assert(screen.touches==screen.releases && !screen.held);
}
static void level_tap(unsigned x,unsigned y) {
    assert(!contact(1,x,y));
    contact(0,0,0);
    assert(!screen.held);
}
static void calibration_test(void) {
    const struct Menu shoot={8,0,0,0,0}, menu={49,44,1,10,16};
    struct Spirit *s=&live_report.spirit;
    struct LiveInput *p=&live_report.input;
    struct Guides *v=&live_report.view;
    unsigned applied=screen.applied, wb=p->accepted[BALANCE-1];
    v->preset=LEVEL;
    assert(touch_target(0,48)==CALIBRATION && touch_target(109,161)==CALIBRATION);
    assert(!touch_target(110,100) && !touch_target(50,162) && !touch_target(0,47));
    osd=2;assert(!touch_target(50,100));osd=8;
    assert(!contact(1,50,100));contact(1,80,100);contact(0,0,0);
    assert(!p->request && !s->presses);
    assert(!contact(1,50,100));v->preset=THIRDS;contact(0,0,0);
    assert(!p->request && touch_target(50,100)==BALANCE);
    v->preset=LEVEL;

    level_tap(50,100);
    assert(p->request==CALIBRATION && s->presses==1 && p->accepted[BALANCE-1]==wb);
    for(int i=0;i<Q_SAMPLES;++i) assert(!live_switch(Q_LINE));
    mode=49;key=44;depth=1;
    submit(menu_canvas,menu);
    assert(s->dialog && screen.page==SPIRIT_PAGE && nav.covered && !editor.active);
    assert(live_switch(Q_LINE) && !p->request);
    assert(touch_target(173,200)==EDGE_OUT && !touch_target(174,200));
    assert(touch_target(851,200)==EDGE_OUT && !touch_target(850,200));
    level_tap(511,270);assert(!s->custom);
    level_tap(512,200);assert(s->custom);
    level_tap(512,445);assert(!s->valid && !s->calibrations);

    int a[2];
    s->sample=pose_word(25,-18);
    assert(live_switch(Q_LINE) && s->observed==s->sample);
    assert(spirit_pose(a,1) && a[0]==25 && a[1]==-18);
    level_tap(380,445);level_tap(643,445);level_tap(512,401);level_tap(512,489);
    assert(!s->valid && !s->calibrations);
    assert(!contact(1,381,402));contact(1,512,445);contact(0,0,0);
    assert(s->valid && s->calibrations==1 && s->zero[0]==25 && s->zero[1]==-18);
    assert(spirit_pose(a,1) && !a[0] && !a[1]);
    s->sample=pose_word(35,-23);
    assert(spirit_pose(a,1) && a[0]==10 && a[1]==-5);
    level_tap(280,386);
    assert(!s->custom && spirit_pose(a,1) && a[0]==35 && a[1]==-23);
    level_tap(512,445);assert(s->calibrations==1);
    level_tap(744,386);
    assert(s->custom && spirit_pose(a,1) && a[0]==10 && a[1]==-5);
    level_tap(642,488);
    assert(s->calibrations==2 && s->zero[0]==35 && s->zero[1]==-23);
    s->sample=0;level_tap(512,445);
    assert(s->calibrations==2 && s->zero[0]==35 && s->zero[1]==-23);
    s->sample=pose_word(35,-23);
    editor.language=5;
    submit(menu_canvas,menu);
    assert(s->dialog && screen.page==SPIRIT_PAGE && !editor.english);
    editor.language=1;

    level_tap(65,56);
    assert(p->request==EDGE_OUT);
    for(int i=0;i<Q_SAMPLES;++i) assert(!live_switch(Q_LINE));
    assert(live_switch(Q_LINE) && !p->request);
    mode=8;key=0;submit(NULL,shoot);
    assert(!s->dialog && !nav.covered && screen.page==PASS && s->custom);
    assert(screen.touches==screen.releases && screen.applied==applied);
    assert(spirit_pose(a,1) && !a[0] && !a[1]);
}

static void white_ticks(unsigned count) {
    while(count--) live_switch(Q_LINE);
}
static void white_reject(unsigned axis,int k,int tint) {
    struct White w={.edit=axis,.temperature=k,.tint=tint};
    unsigned writes=wb.writes,applies=wb.applies;
    white_commit(&w);
    assert(w.rejected==1 && w.result==2 && !w.attempts && !w.failed && !w.applied);
    assert(wb.writes==writes && wb.applies==applies);
}
static void white_settings_test(void) {
    struct MockWhite saved=wb;
    struct White w={0};
    white_reject(1,2490,0);
    white_reject(1,10010,0);
    white_reject(1,5501,0);
    white_reject(2,5500,-10);
    white_reject(2,5500,10);
    white_reject(0,5500,0);
    white_reject(3,5500,0);
    wb.mode=45; white_reject(1,5500,0); wb.mode=35;
    wb.type=0; white_reject(1,5500,0); wb.type=TYPE_K;
    wb.slot=2; white_reject(1,5500,0); wb.slot=3;
    wb.cursor=5; white_reject(2,5500,1); wb.cursor=WB_MANUAL;
    wb.k=2501; white_reject(1,5500,0); wb.k=10000;
    wb.red=19; white_reject(2,5500,1); wb.red=7;
    wb.blue=UINT32_MAX; white_reject(2,5500,1); wb.blue=11;

    white_load(&w);
    assert(w.active==1 && w.saved_k==10000 && w.red==2 && w.blue==-2);
    w.edit=1;
    w.temperature=2500;
    white_commit(&w);
    assert(w.result==1 && w.saved_k==2500 && w.applied==1 && wb.applies==1);
    assert(w.red==2 && w.blue==-2 && wb.red==7 && wb.blue==11);
    w.temperature=10000;
    white_commit(&w);
    assert(w.saved_k==10000 && w.applied==2);
    /* A tint edit takes its temperature from the fresh profile, even if
       the user changed that value since the wheel first appeared. */
    wb.k=wb.shown_k=5530;
    w.edit=2; w.tint=9;
    white_commit(&w);
    assert(w.saved_k==5530 && w.temperature==5530 && w.applied==3);
    assert(w.red==9 && w.blue==5 && w.tint==7);
    w.tint=-9;
    white_commit(&w);
    assert(w.red==-5 && w.blue==-9 && w.tint==-7 && w.applied==4);
    assert(w.shown_red==w.red && w.shown_blue==w.blue);
    wb.red=8; wb.blue=9;
    w.tint=-1;
    white_commit(&w);
    assert(!w.red && w.blue==-1 && w.tint==-1 && w.applied==5);

    /* A successful call alone cannot confirm the camera took the value. */
    wb.drop_k=1;
    w.edit=1; w.temperature=5600;
    white_commit(&w);
    assert(w.failed==1 && w.result==2 && w.applied==5);
    assert(wb.shown_k==5600 && w.saved_k==5530 && w.temperature==5530);
    wb.drop_k=0; wb.shown_k=wb.k;
    wb.drop_blue=1;
    w.edit=2; w.tint=1;
    white_commit(&w);
    assert(w.failed==2 && w.result==2 && w.applied==5 && w.attempts==7);
    assert(w.blue==1 && w.shown_blue==-1 && w.red==w.shown_red);
    wb=saved;
}
/* Timed contacts use the same scan counter as the body. During a drag
   and its follow-through, only the visible list window may move. */
static void drag_samples(int x,int y,int delta,unsigned count) {
    contact(1,x,y);
    for(unsigned i=0;i<count;i++) {
        ++live_report.view.ticks;
        y-=delta;
        contact(1,x,y);
    }
}
static unsigned coast_to_rest(void) {
    struct ListScroll *g=&live_report.scroll;
    int previous=2000;
    unsigned frames=0;
    while(g->frames) {
        assert(++frames<=22);
        if(frames%3!=1) ++live_report.view.ticks;
        int before=g->pos;
        assert(gfx_repeat());
        int delta=g->pos-before;
        assert(delta*(g->target-g->from)>=0);
        if(delta<0) delta=-delta;
        assert(delta<=previous+1 && g->pos>=0 && g->pos<=g->limit);
        previous=delta;
        assert(!live_report.selector.target && !live_report.white.target);
    }
    assert(g->pos==g->target && !gfx_repeat());
    return frames;
}
static void white_test(void) {
    const struct Menu list={49,44,2,WB_ITEM,5},root={49,44,1,10,16};
    struct White *w=&live_report.white;
    unsigned n=screen.applied;
    mode=49;key=44;depth=2;
    editor.first=0;editor.cursor=1;editor.focus_slot=4;
    submit(menu_canvas,list);
    assert(screen.page==PASS && !nav.covered);
    editor.focus_slot=3;
    w->kelvin=10000;
    submit(menu_canvas,list);
    assert(screen.page==WB_PAGE && nav.covered && w->first==0);
    white_ticks(1);
    assert(w->active==1 && w->temperature==10000 && w->red==2 && w->blue==-2);
    drag_samples(200,510,30,6);
    contact(0,0,0);
    assert(w->first==2 && !live_report.wb_offset);
    assert(coast_to_rest()>8 && w->first==4 && !live_report.wb_offset);
    assert(editor.cursor==1 && !wb_event && !wb.writes);
    drag_samples(200,180,-45,5);
    contact(0,0,0);
    assert(coast_to_rest()>5 && !w->first && !live_report.wb_offset);
    assert(!w->target && !live_report.wb_routes);
    /* Track partial rows on both sides of the snap threshold. The
       native cursor must not move until a separate tap is released. */
    contact(1,200,460);
    for(int d=18;d<=64;++d) {
        contact(1,200,460-d);
        submit(menu_canvas,list);
        assert((int)w->first*WB_STEP-live_report.wb_offset==d);
        assert(editor.cursor==1 && !w->target && !wb_event);
    }
    assert(w->first==1 && live_report.wb_offset==26);
    contact(0,0,0);
    assert(w->first==1 && !live_report.wb_offset && !w->target);
    contact(1,200,180);contact(1,200,245);
    assert(!w->first && live_report.wb_offset==-25);
    contact(0,0,0);
    assert(!w->first && !live_report.wb_offset && !w->target);
    contact(1,200,445);contact(1,200,425);contact(1,200,445);contact(0,0,0);
    assert(!w->first && !w->target);
    contact(1,200,445);contact(1,200,425);contact(1,400,425);contact(0,0,0);
    assert(!live_report.wb_offset && !w->target && !wb_event);
    assert(!contact(1,200,550));contact(1,200,190);contact(0,0,0);
    assert(w->first==4 && !w->target && !wb_point);
    level_tap(200,624);assert(w->first==5);
    level_tap(200,117);assert(w->first==4);
    assert(!contact(1,200,190));contact(1,200,550);contact(0,0,0);
    assert(!w->first && !w->target);
    contact(1,211,358);contact(1,216,372);contact(0,65535,65535);
    white_ticks(6);
    assert(wb_event && (wb_point&65535)==512);
    depth=1;
    submit(menu_canvas,root);
    white_ticks(8);
    assert(!wb_event && !w->target && !w->hold && live_report.wb_routes==1);
    depth=2;
    submit(menu_canvas,list);
    white_ticks(1);
    assert(!contact(1,660,260));contact(1,660,414);contact(1,875,415);contact(0,0,0);
    assert(w->temperature==10000 && !w->target && !wb.writes);
    assert(!contact(1,660,260));contact(1,660,414);contact(0,0,0);
    assert(w->temperature==9500 && w->kelvin==10000 && w->target==7);
    for(unsigned row=2;row<=6;++row) {
        white_ticks(6);
        assert(wb_event && (wb_point&65535)==963);
        ++editor.cursor;
        if(row>=5) ++editor.first;
        submit(menu_canvas,list);
        white_ticks(8);
        assert(!wb_event && w->first==4);
    }
    white_ticks(10);
    assert(w->target && !w->errors && editor.cursor==6 && !wb.writes);
    w->type=TYPE_K;
    white_ticks(10);
    assert(!w->target && !w->edit && !w->busy && w->applied==1);
    assert(w->saved_k==9500 && wb.shown_k==9500 && wb.applies==1);
    level_tap(894,306);assert(w->tint==-1 && w->target && w->edit==2);
    white_ticks(10);
    assert(!w->target && w->applied==2 && w->red==1 && w->blue==-3);
    assert(w->shown_red==1 && w->shown_blue==-3 && wb.applies==2);
    /* The cursor can reach Manual before the active WB type changes. A
       timeout must discard the preview and signal that it was not applied. */
    w->type=0;
    level_tap(660,460);
    assert(w->temperature==9600 && w->target);
    white_ticks(261);
    assert(!w->target && !w->edit && w->errors==1 && w->result==2);
    assert(w->temperature==9500 && w->tint==-1 && wb.applies==2);
    /* Reopen immediately after the last release scan, without an idle
       scan at the parent. Reload the profile and clear the old warning. */
    level_tap(200,185);
    white_ticks(6);
    assert(wb_event && w->hold);
    depth=1;submit(menu_canvas,root);white_ticks(8);
    assert(!wb_event && !w->hold && !w->active);
    wb.k=wb.shown_k=9400;
    w->type=TYPE_K;
    depth=2;submit(menu_canvas,list);white_ticks(1);
    assert(w->active==1 && !w->result && w->temperature==9400);
    level_tap(660,460);
    assert(w->temperature==9500 && w->target);
    wb.mode=45;
    white_ticks(10);
    assert(!w->target && w->rejected==1 && w->temperature==9400 && wb.applies==2);
    wb.mode=35;
    for(unsigned lang=1;lang<=6;++lang) {
        editor.language=lang;
        for(unsigned i=0;i<WB_COUNT;++i) {
            w->type=i;
            editor.cursor=i;
            editor.first=i<5?0:i-4;
            submit(menu_canvas,list);
            assert(screen.page==WB_PAGE);
            gfx_dashboard(menu_canvas,screen.values,screen.selected);
        }
    }
    level_tap(200,185);
    depth=1;submit(menu_canvas,root);white_ticks(12);
    assert(!wb_event && !w->target && w->errors==2);
    /* Queue Back during the first arrow of a pending Kelvin change.
       The previous down must be released before Back can be sent. */
    editor.first=0;editor.cursor=1;editor.focus_slot=3;
    depth=2;submit(menu_canvas,list);white_ticks(1);
    level_tap(660,460);
    white_ticks(6);
    assert(wb_event && w->hold && w->target);
    level_tap(56,46);
    white_ticks(8);
    assert(!wb_event && w->target==0x200 && !w->edit);
    white_ticks(6);
    assert(!w->target && live_report.menu.target==(64u|(40u<<16)));
    qtest.descriptor=WB_ITEM;
    qtest.enabled=1;
    white_ticks(1);
    assert(qtest.down && qtest.point==(64u|(40u<<16)));
    depth=1;submit(menu_canvas,root);white_ticks(9);
    assert(!qtest.down && !live_report.menu.target && wb.applies==2);
    memset(&qtest,0,sizeof qtest);
    assert(screen.touches==screen.releases && screen.applied==n);
}

static void shooting_tap(struct Menu menu,unsigned x,unsigned y) {
    level_tap(x,y);
    assert(live_report.shot.command);
    assert(live_switch(Q_LINE) && !live_report.shot.command);
    submit(menu_canvas,menu);
}
/* First turn reveals the cursor at the applied row without confirming it. */
static void check_dial_start(unsigned row) {
    struct MenuInput *m=&live_report.menu;
    unsigned confirms=m->confirms;
    assert(!m->focus_page);
    live_turn(130,1);
    command_poll();
    assert(m->focus_page==screen.page && m->selected==row && m->confirms==confirms);
}
static void interval_panel_test(struct Menu drive,struct Menu live) {
    struct IntervalPanel *p=&live_report.interval;
    unsigned commits=live_report.shot.commits;
    shooting_tap(drive,760,612);
    assert(screen.page==INTERVAL_PAGE && p->valid && !p->status);
    unsigned base=INTERVAL_EDIT*16;
    /* Tap anywhere in either half, including far outside the chevrons.
       The title, captions and gaps between the controls are inert. */
    struct Pager *g=&live_report.pager;
    assert(!g->target && !g->offset);
    for(unsigned i=0;i<3;++i) {
        unsigned x=212+300*i,y=318;
        assert(shot_hit(INTERVAL_PAGE,x-126,y-12)==base+i);
        assert(shot_hit(INTERVAL_PAGE,x+126,y+12)==base+i+6);
    }
    assert(!shot_hit(INTERVAL_PAGE,512,110) && !shot_hit(INTERVAL_PAGE,512,507));
    assert(!shot_hit(INTERVAL_PAGE,512,560) && !shot_hit(INTERVAL_PAGE,812,612));
    assert(shot_hit(INTERVAL_PAGE,212,566)==base+14 && shot_hit(INTERVAL_PAGE,811,669)==base+14);
    assert(p->value.seconds==60 && p->value.frames==1 && !p->value.delay);
    shooting_tap(drive,512,410);
    assert(p->value.seconds==1);
    shooting_tap(drive,812,220);
    assert(!contact(1,840,330));
    contact(1,484,330);
    submit(menu_canvas,drive);
    assert(g->offset==356 && !g->paint_x && !live_report.shot.choice);
    contact(1,150,330); contact(0,0,0);
    assert(g->target==1024 && g->remaining && !live_report.shot.command);
    /* An impatient tap on Start can only catch the sliding page. */
    level_tap(510,615);
    assert(!live_report.shot.command && !mock_interval.arms && g->target==1024);
    while(gfx_repeat()) submit(menu_canvas,drive);
    assert(g->offset==1024 && !g->paint_x && p->value.frames==1);
    for(unsigned i=0;i<3;++i) {
        unsigned x=212+300*i;
        assert(shot_hit(INTERVAL_PAGE,x-126,220)==base+i+3);
        assert(shot_hit(INTERVAL_PAGE,x+126,410)==base+i+9);
    }
    shooting_tap(drive,212,220);
    assert(p->value.seconds==2 && p->value.frames==2 && !mock_interval.arms);
    assert(!contact(1,812,318) && screen.held==6);
    contact(1,812,235);
    submit(menu_canvas,drive);
    assert(!p->value.delay && p->steps==3);
    contact(0,0,0);
    white_ticks(1);
    assert(p->value.delay==3 && live_report.shot.commits==commits+4);
    assert(!mock_interval.arms && !mock_interval.prepares);
    /* Backwards once for the first page, again to leave the editor. */
    assert(!contact(1,180,330));
    contact(1,850,330); contact(0,0,0);
    while(gfx_repeat()) submit(menu_canvas,drive);
    assert(!g->target && !g->offset && !live_report.shot.command && p->open);
    nav.no_motion=1;
    level_tap(534,507);
    assert(g->target==1024 && g->offset==1024 && !g->remaining);
    level_tap(490,507);
    assert(!g->target && !g->offset && !g->remaining && !live_report.shot.command);
    nav.no_motion=0;
    assert(!contact(1,212,240));
    contact(1,472,250); contact(0,0,0);
    white_ticks(1);
    submit(menu_canvas,drive);
    assert(live_report.shot.commits==commits+4 && p->value.seconds==2);
    assert(!p->open && screen.page==DRIVE_PAGE && !live_report.back);
    shooting_tap(drive,760,612);
    assert(p->value.seconds==2 && p->value.frames==2 && p->value.delay==3);
    assert(!contact(1,510,615));
    contact(1,510,461); contact(0,0,0);
    white_ticks(1);
    assert(!live_report.shot.command && !mock_interval.arms);
    mock_interval.locked=1;
    shooting_tap(drive,510,615);
    assert(p->fault==2 && !mock_interval.prepares);
    mock_interval.locked=0; mock_interval.blocked=1;
    shooting_tap(drive,510,615);
    assert(p->fault==3 && !mock_interval.prepares);
    mock_interval.blocked=0; mock_interval.status=1;
    white_ticks(8);
    assert(shot_hit(INTERVAL_PAGE,760,615)==base+15 && !shot_hit(INTERVAL_PAGE,812,220));
    mock_interval.status=2;
    white_ticks(8);
    assert(!shot_hit(INTERVAL_PAGE,510,615) && !shot_hit(INTERVAL_PAGE,700,270));
    mock_interval.status=0;
    white_ticks(8);
    mock_interval.fields[3]=4;
    shooting_tap(drive,510,615);
    assert(p->value.frames==4 && !mock_interval.arms && live_report.shot.error);
    shooting_tap(drive,510,615);
    assert(p->status==1 && p->starts==1 && !live_report.shot.error);
    assert(mock_interval.prepares==1 && mock_interval.arms==1 && live_report.back);
    assert(live_disp(4095)==2874);
    mode=8; key=0; depth=0;
    submit(NULL,live);
    assert(live_disp(4095)==4095);
    mock_interval.next=1234;
    white_ticks(8);
    assert(!p->open && p->next==1234 && interval_countdown());
    assert(!contact(1,374,531)); contact(0,0,0);
    mock_interval.status=2;
    white_ticks(8);
    assert(!mock_interval.stops && !shot_hit(PASS,374,531));
    mock_interval.status=1;
    white_ticks(8);
    shooting_tap(live,374,531);
    assert(!p->status && p->stops==1 && mock_interval.stops==1);
    assert(!shot_hit(PASS,374,531));
    mode=53; key=18; depth=2;
    submit(menu_canvas,drive);
}

/* Exercise both directions, including a fast Back before DRIVE is ready,
   and a noisy idle ADC. A direct DRIVE entry must not inherit the route. */
static void drive_return_test(void) {
    const struct Menu root={49,44,1,10,16},live={8,0,0,0,0},drive={53,18,2,2548,7};
    for(unsigned scenario=0;scenario<3;++scenario) {
        unsigned category=scenario==1;
        mode=49; key=44; depth=1;
        nav.category=category;
        submit(menu_canvas,root);
        int pos=category?category_y(1,10)-604:0;
        live_report.category_y=pos;
        unsigned writes=mock_drive.writes;
        shooting_tap(root,category?430:360,category?category_y(1,10)-pos:600);
        assert(screen.page==DRIVE_PAGE && nav.covered);
        if(!scenario) level_tap(70,50);
        white_ticks(Q_SAMPLES+1);
        mode=8; key=depth=0;
        submit(menu_canvas,live);
        assert(screen.page==DRIVE_PAGE && nav.covered);
        white_ticks(Q_SAMPLES);
        for(unsigned i=0;i<Q_SAMPLES;++i) assert(!live_switch(DRIVE_GPIO));
        mode=53; key=18; depth=2;
        submit(menu_canvas,drive);
        if(category) {
            contact(1,165,228); contact(1,460,238); contact(0,460,238);
        }
        white_ticks(1);
        if(scenario==2) {
            /* The actual DISP contact reaches the body unchanged. */
            assert(!live_report.back && live_disp(2874)==2874);
        } else {
            assert(live_report.back && live_disp(4094)==2874 && live_disp(4090)==2874);
        }
        assert(live_report.drive_pending==DRIVE_CLOSING);
        mode=8; key=depth=0;
        assert(live_disp(4094)==4094 && !live_report.back);
        submit(menu_canvas,live);
        assert(screen.page==DRIVE_PAGE && nav.covered);
        white_ticks(Q_SAMPLES+1);
        assert(live_report.input.request==EDGE_IN);
        for(unsigned i=0;i<Q_SAMPLES;++i) assert(!live_switch(Q_LINE));
        assert(live_switch(Q_LINE) && !live_report.input.request);
        mode=49; key=44;
        submit(menu_canvas,(struct Menu){49,44,0,0,0});
        assert(screen.page==DRIVE_PAGE && nav.covered);
        depth=1;
        submit(menu_canvas,root);
        assert(screen.page==(category?CATEGORY:HOME) && nav.covered);
        assert(nav.category==category && live_report.category_y==pos);
        assert(!live_report.drive_pending && mock_drive.writes==writes);
    }
    mode=8; key=depth=0;
    submit(NULL,live);
    drive_route(DRIVE_OPENING);
    live_report.shot.enter=1;
    mode=17;
    submit(NULL,(struct Menu){17,0,0,0,0});
    white_ticks(Q_SAMPLES+2);
    assert(!nav.covered && !live_report.drive_remaining && !live_report.drive_pending);
    mode=8;
    submit(NULL,live);
}

static void shooting_test(void) {
    const struct Menu root={49,44,1,10,16},live={8,0,0,0,0},drive={53,18,2,2548,7};
    struct Shooting *s=&live_report.shot;
    mode=49; key=44; depth=1;
    nav.category=0;
    submit(menu_canvas,root);
    white_ticks(8);
    assert(screen.page==HOME && s->valid && s->ev10==150 && s->timer==2);
    /* A CH speed selected in DRIVE must still be available to Q. */
    mock_drive.mode=1;
    mock_drive.speed=2;
    white_ticks(8);
    assert(s->drive==1 && s->drive_slot==1);
    mock_drive.mode=mock_drive.speed=0;
    assert(touch_row(1)==~0u && touch_row(4)>=3);
    mock_timer.active=3;
    white_ticks(8);
    assert(s->timer==~0u);
    mock_timer.active=0;
    wb.mode=36;
    mock_exposure.tv=600; mock_exposure.ae=(500u<<16)|600;
    white_ticks(8);
    assert(s->valid && s->ev10==100);
    wb.mode=35;
    mock_exposure.tv=1100; mock_exposure.ae=(500u<<16)|1100;
    white_ticks(8);
    assert(s->ev10==150);
    assert(!shot_hit(HOME,147,600) && !shot_hit(HOME,444,600));
    assert(!contact(1,200,600) && screen.held==6);
    contact(1,350,600);contact(0,0,0);
    assert(!s->command && !s->enter);
    shooting_tap(root,200,600);
    assert(screen.page==METER_PAGE && nav.covered);
    assert(!contact(1,620,300) && screen.held==6);
    white_ticks(8);
    assert(!mock_meter.writes && !s->command);
    contact(0,0,0);
    assert(s->command && !mock_meter.writes);
    /* The underlying menu disappeared between release and processing. */
    depth=2; white_ticks(1); depth=1;
    assert(!s->command && !mock_meter.writes);
    mock_meter.status=2;
    shooting_tap(root,620,300);
    assert(screen.page==METER_PAGE && s->error && s->failures==1 && !mock_meter.writes);
    mock_meter.status=0;
    level_tap(620,300);
    output=0; white_ticks(5);
    assert(s->command && !mock_meter.writes);
    output=1; white_ticks(1);
    submit(menu_canvas,root);
    assert(!s->command && !live_report.shot_wait);
    assert(screen.page==HOME && s->meter==2 && s->commits==1 && !s->error);
    assert(mock_meter.writes==1 && mock_meter.active==1);
    shooting_tap(root,200,600);
    check_dial_start(2);
    shooting_tap(root,75,45);
    assert(screen.page==HOME && mock_meter.writes==1);

    nav.category=2;
    submit(menu_canvas,root);
    assert(screen.page==CATEGORY);
    static const unsigned touch_mode[]={2,3,0};
    for(unsigned i=0;i<3;++i) {
        live_report.category_y=category_y(2,8)-566;
        shooting_tap(root,700,category_y(2,8)-live_report.category_y);
        assert(screen.page==TOUCH_PAGE);
        check_dial_start(i);
        shooting_tap(root,200+300*((i+1)%3),340);
        assert(screen.page==CATEGORY && s->touch==touch_mode[i]);
        assert(touch_row(s->touch)==(i+1)%3);
        assert(mock_touch.active==touch_mode[i] && mock_touch.writes==i+1);
    }
    assert(!shoot_set(TOUCH_KEY,1) && !shoot_set(TOUCH_KEY,4));
    touch_movie=1;
    assert(!shoot_set(TOUCH_KEY,2) && mock_touch.writes==3);
    touch_movie=0;
    assert(!shoot_set(TIMER_KEY,3) && !mock_timer.writes);
    nav.category=11;
    submit(menu_canvas,root);
    live_report.category_y=0;
    shooting_tap(root,600,category_y(11,1));
    assert(screen.page==VIEWS_PAGE);
    shooting_tap(root,850,240);
    assert(s->skip==(1u<<GRAPH));
    shooting_tap(root,500,595);
    assert(screen.page==MIX_PAGE && live_layers(COMBINED)==7);
    shooting_tap(root,600,512);
    assert(live_layers(COMBINED)==23);
    shooting_tap(root,75,45);
    assert(screen.page==VIEWS_PAGE);
    shooting_tap(root,75,45);
    assert(screen.page==CATEGORY);

    mode=8; key=0; depth=0;
    submit(NULL,live);
    live_report.view.preset=BASIC;
    assert(live_disp(2874)==4095 && live_report.view.preset==THIRDS);
    assert(live_disp(4095)==4095);
    mode=49; key=44; depth=1;
    submit(menu_canvas,root);
    shooting_tap(root,360,600);
    assert(live_report.input.request==EDGE_OUT && s->enter && !live_report.drive_remaining);
    assert(screen.page==DRIVE_PAGE && nav.covered && live_report.drive_pending==DRIVE_OPENING);
    for(unsigned i=0;i<Q_SAMPLES;++i) assert(!live_switch(Q_LINE));
    assert(live_switch(Q_LINE) && !live_report.input.request);
    mode=8; key=0; depth=0;
    submit(menu_canvas,live);
    assert(screen.page==DRIVE_PAGE && nav.covered);
    assert(!(gfx_layers(REAR_LAYERS,OSD_PRIMARY|PICTURES)&PICTURES));
    white_ticks(12);
    assert(!s->enter && live_report.drive_remaining==Q_SAMPLES);
    for(unsigned i=0;i<Q_SAMPLES;++i) assert(!live_switch(DRIVE_GPIO));
    assert(live_switch(DRIVE_GPIO));
    mode=53; key=18; depth=2;
    submit(menu_canvas,drive);
    assert(screen.page==DRIVE_PAGE && live_report.drive_pending==DRIVE_OWNED);
    shooting_tap(drive,240,236);
    assert(s->drive==1 && mock_drive.writes==1 && !s->error);
    check_dial_start(1);
    mock_timer.drop_active=1;
    shooting_tap(drive,750,315);
    assert(s->failures==2 && s->error && undo_snapshots==1);
    assert(mock_timer.menu==1 && !mock_timer.active && s->timer==2);
    /* Re-selecting the active drive must not snapshot the failed timer. */
    shooting_tap(drive,240,236);
    assert(undo_snapshots==1 && s->timer==2);
    mock_timer.drop_active=0;
    shooting_tap(drive,900,315);
    assert(!s->error && s->timer==0 && mock_timer.active==1);
    shooting_tap(drive,750,315);
    assert(s->timer==1 && mock_timer.active==4);
    shooting_tap(drive,600,315);
    assert(s->timer==2 && !mock_timer.active);
    assert(undo_snapshots==4);
    assert(!live_report.electronic && s->drive_slot==0);
    assert(!shot_hit(DRIVE_PAGE,554,510) && !shot_hit(DRIVE_PAGE,975,510));
    shooting_tap(drive,865,510);
    assert(s->drive_slot==1 && mock_drive.options[1]==6 && mock_drive.speed==2);
    unsigned writes=mock_drive.writes;
    mock_drive.shutter=1;
    shooting_tap(drive,650,510);
    assert(live_report.electronic && s->error && mock_drive.writes==writes);
    mock_drive.shutter=0;
    shooting_tap(drive,650,510);
    assert(!s->error && !s->drive_slot && mock_drive.options[1]==4);
    shooting_tap(drive,240,333);
    assert(s->drive==2 && s->drive_slot==~0u && !shot_hit(DRIVE_PAGE,800,510));
    shooting_tap(drive,240,423);
    shooting_tap(drive,920,510);
    assert(s->drive==3 && s->drive_slot==2 && mock_drive.iso_step==3);
    shooting_tap(drive,240,513);
    shooting_tap(drive,765,510);
    assert(s->drive==4 && s->drive_slot==1 && mock_drive.wb_step==2);
    shooting_tap(drive,240,603);
    shooting_tap(drive,610,510);
    assert(s->drive==5 && !s->drive_slot && mock_drive.mode==5);
    shooting_tap(drive,240,153);
    interval_panel_test(drive,live);
    shooting_tap(drive,75,45);
    assert(live_report.back && live_disp(4095)==2874);
    mode=8; key=0; depth=0;
    assert(live_disp(4095)==4095 && !live_report.back);
    submit(NULL,live);
    assert(screen.page==PASS && !nav.covered);
    assert(screen.touches==screen.releases && !screen.held && !s->command);
    drive_return_test();
}
#include "test_selectors.h"
#include "test_navigation.h"
#include "test_activity.h"
#include "test_adjust_flow.h"
int main(void) {
    reset_adjust_mock();
    stock=fopen("sd/stock-114/ffboot.bin","rb");
    fixtures=fopen("native/.build/live_expected.bin","rb");
    assert(stock && fixtures);
    memcpy(iso_limits,stock_record(0x1ba7b38),sizeof iso_limits);
    memcpy(iso_labels,stock_record(0x1ba8f00),sizeof iso_labels);
    icons();
    focus_display_test();
    grid_test();
    original_icon_test();
    pose_test();
    body_pose_test();
    gauge_test();
    exposure_value_test();
    interval_settings_test();
    metering_test();
    assert(fgetc(fixtures)==EOF && !live_report.busy);
    fclose(stock);
    fclose(fixtures);
    const unsigned layers=0x1100010u;
    const struct Menu boot={PHOTO_LIVE,0,0,0,0};
    const struct Menu root={PHOTO_Q,KEY_Q,1,MENU_ITEM,16};
    const struct Menu after={PHOTO_LIVE,0,1,MENU_ITEM,16};
    const struct Menu auto_exit={PHOTO_LIVE,0,2,IMAGE_SIZE,5};
    _Static_assert(offsetof(struct LiveReport,hits)==44,"Unexpected report layout");
    dials=(struct Dials){.raw={4095,4095,4095,4095}};
    submit(NULL,boot);
    assert(!nav.covered && screen.page==PASS && screen.live==1);
    drive_test();
    assert(gfx_layers(REAR_LAYERS,layers)==layers);
    submit(menu_canvas,root);
    assert(nav.covered && screen.page==HOME);
    set_option(IRIS,7);
    submit(NULL,after);
    assert(screen.page==PASS && screen.selected[0]==7);
    set_option(SPEED,7);
    submit(NULL,auto_exit);
    assert(screen.live==3 && screen.values[FIELD_MODE]=='M' && !nav.covered);
    assert(gfx_layers(REAR_LAYERS,layers)==layers && !live_report.opaque);
    struct Contact { uint8_t pad[4], flags, reserved; uint16_t xy[2]; };
    struct Contact point={.flags=129,.xy={537,641}};
    gfx_contact(&point);
    assert(point.flags==129 && point.xy[0]==537 && point.xy[1]==641 && !screen.remapped);
    point.flags=1;
    gfx_contact(&point);
    assert(!screen.held && !screen.remapped);
    touch_tests();
    calibration_test();
    white_settings_test();
    white_test();
    shooting_test();
    selector_tests();
    live_navigation();
    test_adjust_flow();
    unavailable_test();
    command_test();
    command_dial_tests();
    exposure_return_test();
    activity_test();
    printf("OK: %zu native icon variants, palette, Q return, ISO, WB, edge swipes, DISP, histogram capture, level, EV, M deviation, metering, DRIVE, timer, interval, touch, views, 12 selectors, list inertia, 9 categories, 7 Color rows, 16 routes, unavailable states, MENU/OK and physical dials\n",SHAPES);
    return 0;
}
