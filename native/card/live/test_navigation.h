/* Feed actual touch targets and a simulated 1.14 menu stack to the same
   dispatcher that paints the rear LCD. No image comparisons. */
static void tap_route(unsigned x,unsigned y,unsigned tx,unsigned ty) {
    if(screen.page==CATEGORY || screen.page==FOCUS) {
        assert(!contact(1,x,y) && screen.held==9 && !live_report.menu.target);
        contact(0,x,y);
        assert(live_report.menu.target==(tx|(ty<<16)));
        menu_poll();
        assert(qtest.down && qtest.point==live_report.menu.target);
        for(int n=0;n<10;n++) menu_poll();
        assert(!qtest.down && !live_report.menu.target);
    } else {
        assert(contact(1,x,y) && screen.held==1);
        contact(0,x,y);
    }
    assert(screen.to_x==tx && screen.to_y==ty);
    assert(!screen.held);
}

static void nav_root(unsigned page) {
    mode=49; key=44; depth=1;
    qtest.rows=qtest.shown=16;
    submit(menu_canvas,(struct Menu){49,44,1,10,16});
    assert(screen.page==page && nav.covered);
}

static void nav_grid(void) {
    level_tap(864,621);
    nav_root(MAIN);
    while(gfx_repeat()) nav_root(MAIN);
    assert(nav.grid && screen.depth==1);
}

/* Open a picker one stop from AUTO. The other ring sets the program pair.
   A non-default ISO catches an incorrect shift of the paired SS/ISO ring. */
static void exposure_picker(unsigned field,unsigned manual,unsigned category) {
    live_report.menu=(struct MenuInput){0};
    live_report.pager=(struct Pager){0};
    nav=(struct Navigation){.category=category};
    dials=(struct Dials){.raw={center(table_F[field==IRIS || manual?0:17]),
                              center(table_SS[field==SPEED || manual?2:15]),
                              center(table_ISO[7]),4095}};
    wb.mode=manual?36:field==IRIS?35:34;
    nav_root(category?CATEGORY:HOME);
    if(category) {
        screen.field=field;
        editor.focus_slot=selectors[SIZE].slot;
        depth=2;
        submit(menu_canvas,(struct Menu){49,44,2,IMAGE_SIZE,5});
    } else {
        level_tap(field==IRIS?180:790,260);
        nav_root(PICK);
    }
    assert(screen.page==PICK && screen.selected[field-1]==1 && editor.active==field);
    assert(screen.selected[2]>0 && screen.selected[2]<22);
    dial_poll();dial_poll();
}

/* 1.14 can dismiss Q when either exposure ring crosses the AUTO detent.
   Drive the LCD and switch tasks independently, including stale mode reads. */
static void exposure_return_test(void) {
    const struct Menu live={8,0,0,0,0};
    struct ExposureReturn *r=&live_report.exposure_return;
    qtest.enabled=1;
    output=pending=target=raw=1;
    /* Aperture A/P and M/S, shutter S/P and M/A. Check each direction
       both from the Q dashboard and from the Exposure category. */
    for(unsigned field=IRIS;field<=SPEED;field++)
    for(unsigned manual=0;manual<2;manual++)
    for(unsigned category=0;category<2;category++) {
        exposure_picker(field,manual,category);
        unsigned fixed=wb.mode,automatic=manual?(field==IRIS?34:35):33;
        unsigned iso=screen.selected[2],other=screen.selected[2-field];
        int scroll=live_report.category_y=category?320:0;
        for(unsigned option=0;option<2;option++) {
            unsigned edits=screen.applied;
            level_tap(option?TICK_CENTER+STEP_PX:TICK_CENTER-STEP_PX,460);
            unsigned expected=option?fixed:automatic;
            assert(r->program==expected && screen.applied==edits+1);
            mode=8; key=depth=0;
            submit(menu_canvas,live);
            assert(screen.page==PICK && nav.covered && screen.selected[field-1]==option);
            assert(screen.selected[2-field]==other && screen.selected[2]==iso);
            /* Keep only the picker OSD during the short picture-only
               interval. A genuine blank, EVF and half-press still win. */
            const unsigned lcd=0x1000010,osd=0x1100000;
            assert(gfx_layers(REAR_LAYERS,lcd|OSD_PRIMARY)==osd);
            assert(gfx_layers(REAR_LAYERS,lcd)==osd);
            assert(gfx_layers(0xff990008u,lcd)==lcd);
            assert(!gfx_layers(REAR_LAYERS,0));
            assert(gfx_layers(REAR_LAYERS,lcd)==lcd);
            assert(gfx_layers(REAR_LAYERS,lcd|OSD_PRIMARY)==osd);
            mode=17;
            assert(gfx_layers(REAR_LAYERS,lcd)==lcd);
            mode=8;
            assert(live_switch(Q_LINE) && !r->samples);
            wb.mode=expected;
            for(int n=0;n<RETURN_SETTLE;n++) assert(live_switch(Q_LINE));
            for(int n=0;n<Q_SAMPLES;n++) assert(!live_switch(Q_LINE));
            for(int n=0;n<8;n++) assert(live_switch(Q_LINE));
            if(category && option) level_tap(64,40); /* Back during the handoff */
            mode=49; key=44;
            submit(menu_canvas,(struct Menu){49,44,0,0,0});
            assert(screen.page==PICK && nav.covered);
            nav_root(category && option?CATEGORY:PICK);
            assert(!r->program && screen.applied==edits+1 && nav.category==category);
            assert(live_report.category_y==scroll);
            assert(screen.selected[2]==iso && screen.selected[2-field]==other);
            if(screen.page==PICK) assert(editor.preview==option && live_report.pager.dial==field);
        }
        if(!category) {
            level_tap(TICK_CENTER+STEP_PX,460);
            nav_root(PICK);
            assert(!r->program && screen.selected[field-1]==2 && screen.selected[2]==iso);
            level_tap(64,40);
            nav_root(HOME);
        }
    }
    for(unsigned field=IRIS;field<=SPEED;field++)
    for(unsigned scenario=0;scenario<8;scenario++) {
        exposure_picker(field,0,0);
        unsigned iso=screen.selected[2];
        /* Unknown ring positions, inconsistent PSAM snapshots and an ISO
           edit must not arm a future Q press. */
        screen.selected[field-1]=255;
        exposure_change(field,0);
        assert(!r->program);
        screen.selected[field-1]=1;
        unsigned fixed=wb.mode;
        wb.mode=33;
        exposure_change(field,0);
        assert(!r->program);
        wb.mode=fixed;
        exposure_change(SENSITIVITY,0);
        assert(!r->program);
        level_tap(TICK_CENTER-STEP_PX,460);
        assert(r->program==33 && r->field==field);
        if(scenario==3) assert(live_disp(2874)==2874 && live_disp(4095)==4095);
        if(scenario==5) {
            /* If Q stayed open, a later unrelated exit must stay closed. */
            live_report.view.ticks+=RETURN_WINDOW+1;
            assert(live_switch(Q_LINE) && !r->program);
        }
        mode=8; key=depth=0;
        if(scenario==0) mode=17;
        if(scenario==1) mode=22;
        if(scenario==2) { raw=0; assert(!live_switch(Q_LINE)); raw=1; }
        if(scenario==4) {
            submit(menu_canvas,live);
            live_report.view.ticks+=RETURN_TIMEOUT+1;
            assert(live_switch(Q_LINE));
        }
        if(scenario==6) {
            /* A real dial movement wins over the pending virtual change.
               One sample is insufficient; SS moves ISO in reverse. */
            submit(menu_canvas,live);
            if(field==IRIS) dials.raw[0]=center(table_F[1]);
            else {
                dials.raw[1]=center(table_SS[3]);
                dials.raw[2]=center(table_ISO[6]);
            }
            assert(live_switch(Q_LINE) && r->program);
            assert(live_switch(Q_LINE) && !r->program);
            unsigned values[4];
            read_choices(values);
            assert(values[field-1]==2 && values[2]==iso);
        }
        if(scenario==7) {
            /* A new picker owns the screen before the first live scan. */
            screen.field=field==IRIS?SPEED:IRIS;
            assert(live_switch(Q_LINE) && !r->program);
        }
        submit(NULL,(struct Menu){mode,0,0,0,0});
        assert(!r->program && screen.page==PASS && !nav.covered && live_switch(Q_LINE));
    }
    qtest.enabled=0;
    puts("OK: aperture and shutter AUTO in both directions, Q and Exposure return, ISO, cancellation");
}

static void page_tests(void) {
    /* Every new field has one route from a visible category, either
       directly or via a link to its group. Include the power fields
       whose encoded actions exceed the old 8-bit row IDs. */
    unsigned char reached[SETTING_ITEMS]={0};
    for(unsigned c=1;c<=11;c++) for(unsigned row=0;row<category_rows(c);++row) {
        int y=category_y(c,row);
        assert(category_hit(c,y-category_radius(c))==row);
        assert(category_hit(c,y+category_bottom(c,row)-1)==row);
        assert(category_hit(c,y+category_bottom(c,row))!=row);
        if(category_layout[c][row].note)
            assert(category_hit(c,y+CATEGORY_NOTE_Y)==row);
        if(category_layout[c][row].group)
            assert(category_hit(c,y-92)==~0u);
        unsigned action=preference(c,row);
        if(action<PREF_GROUP) continue;
        unsigned cell=0;
        while(cell<MAIN_COUNT && main_categories[cell]!=c) ++cell;
        assert(cell<MAIN_COUNT);
        if(action>=PREF_FIELD) {
            unsigned i=action-PREF_FIELD;
            assert(i<SETTING_ITEMS && !reached[i]);
            reached[i]=c;
        } else {
            unsigned id=action-PREF_GROUP;
            assert(id<SETTING_GROUPS);
            const struct SettingGroup *group=&setting_groups[id];
            for(unsigned i=group->first;i<group->first+group->count;i++) {
                assert(i<SETTING_ITEMS && !reached[i]);
                reached[i]=c;
            }
        }
    }
    static const unsigned char owners[]={3,4,1,1,8,2,2,2,2,2,10,10,10,10,10,11,5,11,11,2,11,11,11,11,11};
    assert(sizeof owners==SETTING_GROUPS);
    for(unsigned g=0;g<SETTING_GROUPS;g++)
        for(unsigned r=0;r<setting_groups[g].count;r++) {
            unsigned c=g==2 && r>=4 && r<=7?7:owners[g];
            assert(reached[setting_groups[g].first+r]==c);
        }
    struct Pager *g=&live_report.pager;
    unsigned before=screen.remapped,applied=screen.applied;
    assert(!contact(1,820,240));
    contact(1,720,240);
    assert(g->offset==100 && g->moving==DRAGGING);
    nav_root(HOME);
    contact(1,400,262);
    nav_root(HOME);
    assert(g->offset==420 && !g->paint_x && !g->drawing);
    contact(1,791,259);
    contact(0,0,0);
    nav_root(HOME);
    while(gfx_repeat()) nav_root(HOME);
    assert(!g->offset && g->returns && !g->dial && !nav.grid);
    /* Quick flick, lift with invalid coordinates, then a short slow drag. */
    contact(1,823,300);
    live_report.view.ticks+=8;
    contact(1,675,309);
    contact(0,65535,65535);
    nav_root(MAIN);
    int prev=g->offset;
    while(gfx_repeat()) {
        assert(g->offset>prev && g->offset<=1024);
        prev=g->offset;
        nav_root(MAIN);
    }
    assert(g->offset==1024 && g->commits && nav.grid);
    contact(1,119,250);
    live_report.view.ticks+=54;
    contact(1,279,260);
    nav_root(MAIN);
    contact(0,0,0);
    nav_root(MAIN);
    while(gfx_repeat()) nav_root(MAIN);
    assert(g->offset==1024 && nav.grid && !nav.category);
    /* The 650 ms / 192 px slow drag ends in a burst of short samples. */
    contact(1,127,360);
    for(int n=1;n<=32;n++) {
        live_report.view.ticks+=(n%5)!=0;
        contact(1,127+n*6,360);
    }
    contact(0,0,0);
    nav_root(MAIN);
    assert(g->remaining);
    level_tap(151,528);
    nav_root(MAIN);
    while(gfx_repeat()) nav_root(MAIN);
    assert(g->offset==1024 && nav.grid && !nav.category);
    /* Vertical cancellation and a return with transitions disabled. */
    contact(1,160,222); contact(1,160,295); contact(0,0,0);
    nav_root(MAIN);
    nav.no_motion=1;
    contact(1,171,224); contact(1,920,235); contact(0,0,0);
    nav_root(HOME);
    assert(!g->offset && !gfx_repeat() && !nav.grid);
    nav.no_motion=0;
    for(unsigned i=0;i<3;i++) {
        level_tap(i==0?260:820,i==2?95:240);
        nav_root(PICK);
        assert(screen.field==i+1);
        if(i==0) {
            contact(1,321,65); contact(1,360,67); contact(0,0,0);
            assert(screen.field==IRIS && !editor.tracking);
            contact(1,321,65); contact(1,502,68); contact(0,0,0);
        } else level_tap(48,48);
        nav_root(HOME);
    }
    assert(!g->dial && !screen.field && screen.remapped==before && screen.applied==applied);
}

static void settings_step(unsigned req) {
    settings_request(req);
    settings_poll();
    assert(!live_report.settings.request);
}

extern unsigned settings_test_width(unsigned label,unsigned zh);

static void test_settings_pages(void) {
    struct SettingsPanel *p=&live_report.settings;
    reset_settings_mock(1);
    level_tap(634,136);
    nav_root(CATEGORY);
    settings_busy=1;
    settings_poll();
    assert(live_report.fields.category!=3);
    settings_busy=0;
    settings_poll();
    assert(live_report.fields.category==3);
    unsigned total=0,options=0;
    for(unsigned g=0;g<SETTING_GROUPS;g++) {
        settings_open_group(g);
        settings_poll();
        settings_poll(); /* Another Q scan before the first LCD frame. */
        assert(live_report.fields.category==3);
        nav_root(SETTINGS_PAGE);
        assert(p->depth==1 && p->group==g);
        for(unsigned j=0;j<p->count;++j) {
            const struct SettingItem *entry=&setting_items[setting_groups[g].first+j];
            if(entry->key>=1294 && entry->key<=1396) {
                mock_settings.deny=1292;
                assert(settings_read(entry)==255);
                mock_settings.deny=3074;
                assert(settings_read(entry)==255);
                mock_settings.deny=0;
            }
            if(entry->key>=2336 && entry->key<=2383) {
                mock_settings.deny=2335;
                assert(settings_read(entry)==255);
                mock_settings.deny=0;
            }
            if(entry->key>=2477 && entry->key<=2502) {
                unsigned first=entry->key<2490?2477:2490;
                for(unsigned n=first;n<first+13;n++) *mock_setting(n)=1;
                *mock_setting(entry->key)=0;
                assert(!settings_allowed(entry->key,1));
                *mock_setting(first+(entry->key-first+1)%13)=0;
                assert(settings_allowed(entry->key,1));
            }
            if(entry->key==2115 || entry->key==2124 || entry->key==2133) *mock_setting(2107)=5;
            if(entry->key==2268) mock_body_param(2258)->index=1;
            if(entry->key>=2167 && entry->key<=2170) {
                *mock_setting(2163)=1;
                assert(settings_read(entry)==255);
                *mock_setting(2163)=0;
            }
            settings_load(p);
            ++total;
            if(entry->style==SETTING_CHECK || entry->style==SETTING_SWITCH) {
                for(int step=0;step<2;step++) {
                    unsigned old=p->values[j],writes=p->writes;
                    settings_step(j+1);
                    assert(p->depth==1 && p->writes==writes+1 && p->values[j]==1-old);
                    assert(*mock_setting(entry->key)==setting_options[entry->first+1-old].index);
                    ++options;
                }
                continue;
            }
            settings_step(j+1);
            assert(p->depth==2 && p->count==entry->count && p->current!=255);
            assert(live_report.fields.wheel==(entry->style==SETTING_WHEEL));
            for(unsigned r=0;r<entry->count;++r) {
                /* Measure baked labels in both locales, including choices
                   unavailable on the default camera, without matching pixels. */
                for(unsigned zh=0;zh<2;zh++) {
                    unsigned lhs=settings_test_width(entry->label,zh);
                    unsigned rhs=settings_test_width(setting_options[entry->first+r].label,zh);
                    unsigned end=entry->style==SETTING_LIST?917:972;
                    assert(lhs && rhs && 51+lhs+20+rhs<=end);
                }
                unsigned writes=p->writes,old=p->current;
                settings_step(r+1);
                assert(p->depth==1 && p->values[j]==r);
                assert(p->writes==writes+(old!=r) && !p->error && !p->failures && !p->blocked);
                assert(*mock_setting(entry->key)==setting_options[entry->first+r].index);
                ++options;
                if(r+1<entry->count) settings_step(j+1);
            }
        }
        settings_step(SETTINGS_BACK);
        nav_root(CATEGORY);
        assert(!p->depth && nav.category==3);
    }
    assert(total==SETTING_ITEMS && mock_settings.writes==p->writes);
    printf("OK: %u settings, %u stock indices on mock body\n",total,options);
    reset_settings_mock(1);
    reset_adjust_mock();
    editor.language=1;
    settings_open_group(0);
    settings_poll();
    nav_root(SETTINGS_PAGE);
    pending=2;
    settings_poll();
    assert(live_report.fields.category==3);
    /* Small horizontal panel jitter must not turn a row tap into a swipe. */
    int row4=SETTINGS_TOP+3*SETTINGS_STEP+SETTINGS_STEP/2;
    contact(1,510,row4);
    contact(1,524,row4);
    contact(0,0,0);
    assert(p->request==4);
    for(unsigned t=0;t<10;++t) settings_poll();
    assert(p->request==4 && p->depth==1 && live_report.fields.category==3);
    pending=1;
    settings_poll();
    assert(!p->request && p->depth==2 && !p->current);
    /* The neighbouring wheel value remains the tap target after a
       14-unit nudge. A drag here would snap back to the previous row. */
    assert(live_report.fields.wheel);
    contact(1,650,WHEEL_MID+WHEEL_STEP);
    contact(1,650,WHEEL_MID+WHEEL_STEP+14);
    contact(0,0,0);
    assert(p->request==2);
    settings_busy=1;
    for(unsigned t=0;t<10;++t) settings_poll();
    assert(p->request==2 && !mock_settings.writes);
    settings_busy=0;
    settings_poll();
    assert(!p->request && p->depth==1 && p->values[3]==1 && mock_settings.writes==1);
    *mock_setting(268)=0;
    mock_settings.writes=0;
    settings_load(p);
    settings_step(4);
    assert(p->depth==2 && p->current==0);
    mock_settings.deny=268;
    settings_step(2);
    assert(p->blocked==1 && !mock_settings.writes && p->depth==1);
    mock_settings.deny=0;
    settings_step(4);
    *mock_setting(268)=1;
    settings_step(2);
    assert(p->blocked==2 && !mock_settings.writes && p->values[3]==1);
    settings_step(4);
    mock_settings.drop=268;
    settings_step(1);
    assert(p->failures==1 && mock_settings.writes==1 && p->values[3]==1);
    mock_settings.drop=0;
    /* A late readback refreshes the nested list and its shared cache. */
    *mock_setting(268)=0;
    for(unsigned t=0;t<16;t++) settings_poll();
    assert(!p->error && !p->values[3] && !live_report.fields.values[3]);
    assert(mock_settings.writes==1 && !live_report.settings_retry);
    *mock_setting(268)=1;
    settings_load(p);
    settings_step(4);
    mode=8;
    settings_step(1);
    mode=49;
    settings_poll();
    assert(live_report.fields.category==3);
    assert(mock_settings.writes==1 && p->depth==2);
    settings_busy=1;
    settings_request(1);
    for(int i=0;i<32;i++) settings_poll();
    assert(!p->request && p->blocked==3 && p->error && mock_settings.writes==1);
    assert(p->depth==1 && live_report.fields.category==3);
    settings_busy=0;
    settings_step(4);
    settings_busy=1;
    settings_request(1);
    settings_poll();
    assert(p->request);
    level_tap(42,55);
    settings_poll();
    settings_busy=0;
    settings_poll();
    assert(mock_settings.writes==1 && !p->request && p->depth==1);
    settings_step(SETTINGS_BACK);
    assert(!p->depth);
    nav_root(CATEGORY);
    live_report.category_y=category_limit(3);
    int previous=live_report.category_y;
    /* A missing output must not write or retain the proposed value.
       Return to the same cached row and keep the scroll position. */
    level_tap(460,1196-previous);
    settings_poll();
    nav_root(SETTINGS_PAGE);
    assert(p->depth==2 && live_report.fields.direct && p->item==3);
    level_tap(650,WHEEL_MID-WHEEL_STEP);
    target=2;
    for(unsigned t=0;t<32;t++) settings_poll();
    assert(!p->request && !p->depth && p->error && mock_settings.writes==1);
    assert(live_report.fields.category==3 && !live_report.shot.modal);
    target=1;
    nav_root(CATEGORY);
    assert(live_report.category_y==previous && *mock_setting(268)==1);
    level_tap(460,1196-previous);
    settings_poll();
    nav_root(SETTINGS_PAGE);
    assert(p->depth==2 && live_report.fields.direct && p->item==3);
    assert(menu_command(-1,0) && live_report.fields.preview==0);
    level_tap(650,WHEEL_MID);
    settings_poll();
    nav_root(CATEGORY);
    assert(live_report.category_y==previous && *mock_setting(268)==0);
    unsigned old=*mock_setting(225);
    unsigned before=mock_settings.writes;
    /* A real owner change during a pending LCD swap cancels the request. */
    level_tap(330,1400-previous);
    pending=2;
    settings_poll();
    assert(p->request==SETTINGS_FIELD);
    depth=2;
    settings_poll();
    depth=1;
    pending=1;
    settings_poll();
    assert(!p->request && live_report.fields.category==3 && mock_settings.writes==before);
    assert(*mock_setting(225)==old);
    mock_settings.drop=225;
    level_tap(330,1400-previous);
    settings_poll();
    assert(p->error && mock_settings.writes==before+1);
    unsigned cached=live_report.fields.values[5];
    mock_settings.drop=0;
    *mock_setting(225)=1-old;
    settings_busy=1;
    for(unsigned t=0;t<64;t++) settings_poll();
    assert(live_report.fields.values[5]==cached);
    settings_busy=0;
    for(unsigned t=0;t<16;t++) settings_poll();
    assert(!p->error && live_report.fields.values[5]!=cached && mock_settings.writes==before+1);
    old=*mock_setting(225);
    level_tap(330,1400-previous);
    settings_poll();
    nav_root(CATEGORY);
    assert(*mock_setting(225)!=old && live_report.category_y==previous);
    assert(menu_command(1,0) && live_report.menu.selected==8);
    assert(live_report.category_y==previous);
    level_tap(52,52);
    settings_poll();
    nav_root(MAIN);
}

static void grid_edges(void) {
    unsigned before=screen.remapped;
    for(unsigned x=392;x<=874;x+=241) {
        level_tap(x,528);
        nav_root(MAIN);
        assert(nav.grid && !nav.category && !live_report.menu.target);
    }
    /* The three empty cells after General are not focusable. */
    for(unsigned i=0;i<12;i++) assert(menu_command(1,0));
    assert(live_report.menu.selected==8 && menu_point(MAIN,8)==(151u|(528u<<16)));
    assert(menu_command(-1,0));
    assert(live_report.menu.selected==7 && menu_command(1,0));
    assert(menu_command(0,1));
    nav_root(CATEGORY);
    assert(nav.category==11 && screen.remapped==before);
    /* General now owns Custom Profiles. A busy scan must not cache a
       provisional value. Follow subsequent changes while still open. */
    struct Selector *s=&live_report.selector;
    qtest.descriptor=226;
    qtest.readback=6;
    settings_busy=1;
    selector_poll();
    assert(s->category!=11);
    settings_busy=0;
    selector_poll();
    assert(s->category==11 && s->parent[CUSTOM]==6);
    qtest.readback=7;
    selector_ticks(32);
    assert(s->parent[CUSTOM]==7);
    level_tap(56,46);
    nav_root(MAIN);
}

static void color_readback(void) {
    struct Selector *s=&live_report.selector;
    memset(s->parent,0xff,sizeof s->parent);
    selector_poll();
    assert(s->category==4 && s->parent[FILM]==14 && s->parent[COLOR]==5);
    assert(s->parent[SHARPNESS]==6 && s->parent[RANGE_DR]==2);
    assert(s->parent[HIGHLIGHT]==9 && s->parent[SHADOW]==4);
}

/* The camera stays on the photo Q root while the focus picker is open.
   A tap must only queue a request. Only the switch scan can change it. */
static void focus_open_test(unsigned x,unsigned y,unsigned group) {
    unsigned writes=focus_writes;
    level_tap(x,y);
    nav_root(FOCUS);
    selector_ticks(16);
    assert(screen.depth==1 && screen.item==10 && live_report.af.group==group);
    assert(!live_report.af.pending && focus_writes==writes && !live_report.menu.target);
}

static void focus_apply_test(unsigned page,unsigned x,unsigned y,unsigned group,
                             unsigned row,unsigned code) {
    unsigned writes=focus_writes,old=focus_choice(group);
    level_tap(x,y);
    assert(live_report.af.pending && focus_writes==writes && focus_choice(group)==old);
    selector_ticks(32);
    assert(!live_report.af.pending && !live_report.af.error && focus_writes==writes+1);
    assert(mock_focus[group]==code && focus_choice(group)==row);
    nav_root(page);
    assert(!live_report.menu.target && !qtest.down);
}

static void focus_home_test(void) {
    unsigned writes=focus_writes;
    focus_open_test(229,110,0);
    check_dial_start(3);
    /* A small movement within Zone and a bad lift coordinate are a tap.
       A busy camera postpones the write, and a delayed readback must
       change the highlight without a second tap or a second write. */
    focus_drop=AF_AREA;
    settings_busy=1;
    contact(1,408,315); contact(1,428,315); contact(0,65535,65535);
    selector_ticks(3);
    assert(live_report.af.pending && focus_writes==writes && focus_choice(0)==3);
    settings_busy=0;
    selector_ticks(8);
    assert(live_report.af.pending && focus_writes==writes+1 && focus_choice(0)==3);
    level_tap(408,315);
    selector_ticks(8);
    assert(live_report.af.pending && focus_writes==writes+1);
    mock_focus[0]=3;
    selector_ticks(32);
    assert(!live_report.af.pending && !live_report.af.error);
    assert(focus_writes==writes+1 && focus_choice(0)==1);
    nav_root(FOCUS);
    /* A dropped write eventually unlocks the picker. Denial must not
       call the setter, even if the user taps the same position again. */
    level_tap(201,315);
    selector_ticks(512);
    assert(!live_report.af.pending && live_report.af.error && focus_choice(0)==1);
    assert(focus_writes==writes+2);
    mock_focus[0]=2;
    selector_ticks(16);
    assert(!live_report.af.error && focus_choice(0)==0 && focus_writes==writes+2);
    mock_focus[0]=3;
    selector_ticks(16);
    focus_drop=0;
    focus_deny=AF_AREA;
    level_tap(201,315);
    selector_ticks(32);
    assert(!live_report.af.pending && live_report.af.error && focus_choice(0)==1);
    assert(focus_writes==writes+2);
    focus_deny=0;
    level_tap(201,315);
    depth=2;
    selector_ticks(1);
    depth=1;
    selector_ticks(16);
    assert(!live_report.af.pending && live_report.af.error && focus_writes==writes+2);
    /* Replace a pending tap before the next scan, and never write the
       same option twice just because the user tapped it again. */
    level_tap(201,315);
    focus_apply_test(FOCUS,616,411,0,2,0);
    level_tap(616,315);
    selector_ticks(32);
    assert(!live_report.af.pending && !live_report.af.error && focus_writes==writes+3);
    /* Back before the switch scan must not apply the outstanding tap. */
    level_tap(201,315);
    assert(live_report.af.pending);
    level_tap(56,46);
    nav_root(HOME);
    selector_ticks(32);
    assert(!live_report.af.pending && focus_writes==writes+3 && focus_choice(0)==2);
}

static void focus_readback(void) {
    unsigned events=qtest.events,remaps=screen.remapped;
    mock_focus[0]=7; mock_focus[1]=4; mock_focus[2]=7;
    live_report.focus_delay=0;
    selector_poll();
    assert(focus_choice(0)==3 && focus_choice(1)==4 && focus_choice(2)==6);
    focus_home_test();
    unsigned reads=focus_reads;
    mock_focus[0]=7;
    settings_busy=1;
    selector_poll();
    assert(focus_reads==reads);
    settings_busy=0;
    selector_poll();
    assert(focus_choice(0)==3);
    mock_focus[0]=3;
    selector_ticks(16);
    assert(focus_choice(0)==1);
    /* Q must also notice a delayed film/size update with no new touch. */
    live_report.selector.parent[FILM]=selector_code(FILM,5);
    live_report.selector.parent[SIZE]=selector_code(SIZE,1);
    selector_ticks(16);
    assert(live_report.picture_status==((5u<<8)|1));
    level_tap(377,110);
    nav_root(CATEGORY);
    assert(editor.hub && nav.category==2);
    static const unsigned area[]={2,3,0,7};
    for(unsigned i=0;i<4;i++)
        focus_apply_test(CATEGORY,224+192*i,(i&1)?309:232,0,i,area[i]);
    assert(editor.hub);
    focus_open_test(915,232,0);
    check_dial_start(3);
    assert(menu_command(-1,0) && live_report.menu.selected==2);
    assert(menu_command(0,1));
    selector_ticks(32);
    assert(focus_choice(0)==2 && mock_focus[0]==0 && !live_report.af.error);
    level_tap(56,46);
    nav_root(CATEGORY);
    focus_open_test(512,130,0);
    check_dial_start(2);
    level_tap(56,46);
    nav_root(CATEGORY);
    focus_open_test(247,483,1);
    for(unsigned i=0;i<5;i++) focus_apply_test(FOCUS,180+166*i,315,1,i,i);
    level_tap(56,46);
    nav_root(CATEGORY);
    focus_open_test(699,483,2);
    assert(live_report.af.first==2);
    check_dial_start(4);
    unsigned writes=focus_writes;
    for(unsigned i=0;i<2;i++) {
        level_tap(74,316);
        nav_root(FOCUS);
        assert(live_report.af.first==1-i && focus_choice(2)==6 && focus_writes==writes);
    }
    for(unsigned i=0;i<5;i++) focus_apply_test(FOCUS,180+166*i,315,2,i,i);
    for(unsigned i=5;i<7;i++) {
        level_tap(950,316);
        nav_root(FOCUS);
        assert(live_report.af.first==i-4);
        focus_apply_test(FOCUS,844,411,2,i,i==6?7:i);
    }
    level_tap(56,46);
    nav_root(CATEGORY);
    assert(editor.hub);
    for(unsigned i=0;i<7;i++) {
        mock_focus[0]=area[i%4]; mock_focus[1]=i%5; mock_focus[2]=i==6?7:i;
        selector_ticks(16);
        assert(focus_choice(0)==i%4 && focus_choice(1)==i%5 && focus_choice(2)==i);
        nav_root(CATEGORY);
    }
    level_tap(56,46);
    nav_root(HOME);
    /* A partially visible subject row still owns a tap at y=664.
       A short drag cancels, while a full edge swipe keeps its Q action. */
    nav.category=2;
    live_report.category_y=0;
    nav_root(CATEGORY);
    contact(1,480,664); contact(1,480,610); contact(0,0,0);
    nav_root(CATEGORY);
    assert(!live_report.menu.target && !live_report.input.request);
    focus_open_test(480,664,2);
    level_tap(56,46);
    nav_root(CATEGORY);
    contact(1,480,664); contact(1,480,440); contact(0,0,0);
    assert(!live_report.menu.target && live_report.input.request==EDGE_OUT);
    live_report.input.request=0;
    nav.category=0;
    nav_root(HOME);
    mock_focus[0]=1; mock_focus[1]=5; mock_focus[2]=6;
    selector_ticks(16);
    for(unsigned j=0;j<3;j++) assert(focus_choice(j)==~0u);
    assert(qtest.events==events && screen.remapped==remaps && !live_report.menu.target);
    mock_focus[0]=7; mock_focus[1]=4; mock_focus[2]=7;
    selector_ticks(16);
    puts("OK: 16 direct focus choices, hub, dial, busy, delayed, denied, timeout and cancellation");
}

static void live_navigation(void) {
    /* Physical photo Q slots in the expected on-screen order. */
    static const struct { unsigned category,rows,slots[7]; } cells[]={
        {1,0,{0}},{2,3,{1,13,14}},{3,3,{6,5,4}},{4,7,{3,7,10,11,2,8,9}},
        {8,1,{15}},{10,0,{0}},{5,0,{0}},{7,1,{12}},{11,0,{0}}
    };
    static const unsigned ypos[]={181,305,428,551};
    static const int color_y[]={256,358,460,562,804,906,1008};
    static const unsigned color_item[]={WB_ITEM,1908,1982,1985,1968,1990,1993};
    qtest.enabled=1;
    nav=(struct Navigation){0};
    dials=(struct Dials){.raw={4095,4095,4095,4095}};
    screen.field=0;
    nav_root(HOME);
    focus_readback();
    page_tests();
    nav_grid();
    grid_edges();
    test_settings_pages();
    unsigned expected_categories=0;
    for(unsigned cell=0;cell<sizeof cells/sizeof cells[0];++cell) {
        unsigned category=cells[cell].category;
        expected_categories|=1u<<(category-1);
        level_tap(151+241*(cell%4),136+196*(cell/4));
        nav_root(CATEGORY);
        assert(nav.category==category && !live_report.category_y);
        if(category==1) {
            for(unsigned row=0;row<4;++row) {
                unsigned visible=row==3?0:row+6;
                live_report.category_y=row==3?0:1040;
                tap_route(430,category_y(1,visible)-live_report.category_y,384,305);
                editor.focus_slot=5; depth=2;
                submit(menu_canvas,(struct Menu){49,44,2,IMAGE_SIZE,5});
                assert(screen.page==PICK && nav.covered && screen.field==row+1);
                tap_route(56,46,64,40);
                nav_root(CATEGORY);
            }
        } else if(cells[cell].rows) {
            if(category==4) color_readback();
            for(unsigned row=0;row<cells[cell].rows;++row) {
                unsigned slot=cells[cell].slots[row];
                unsigned x=category==2 && row==2?704:380;
                int y=category_y(category,category==2 && row?row+2:row);
                if(category==2 && row) {
                    live_report.category_y=210;
                    y-=live_report.category_y;
                }
                if(category==2) {
                    focus_open_test(x,y,row);
                    if(row==2) check_dial_start(4);
                    level_tap(56,46);
                    nav_root(CATEGORY);
                    assert(nav.category==2 && !editor.hub && (nav.routed&(1u<<slot)));
                    continue;
                }
                if(category==4) {
                    assert(y==color_y[row]);
                    if(row==4) {
                        drag_samples(430,610,101,4);
                        live_report.view.ticks+=5; /* Stop at Tone Curve. */
                        contact(0,0,0);
                        if(live_report.scroll.frames) coast_to_rest();
                        assert(!live_report.menu.target && !qtest.down);
                    }
                    /* Back from DR and Highlights keeps the scroll position. */
                    assert(live_report.category_y==(row<4?0:404));
                    y-=live_report.category_y;
                }
                tap_route(x,y,128+256*(slot%4),ypos[slot/4]);
                depth=2;
                editor.cursor=editor.first=0;
                editor.focus_slot=slot;
                if(slot==3) {
                    qtest.descriptor=WB_ITEM;
                    submit(menu_canvas,(struct Menu){49,44,2,WB_ITEM,5});
                    assert(screen.page==WB_PAGE && nav.covered);
                    tap_route(56,46,64,40);
                } else {
                    unsigned i=0;
                    while(i<SELECT_COUNT && selectors[i].slot!=slot) ++i;
                    assert(i<SELECT_COUNT);
                    show_option(i,0,0);
                    level_tap(56,46);
                    selector_ticks(6);
                    assert(qtest.down && qtest.point==(64u|(40u<<16)));
                }
                if(category==4) assert(screen.item==color_item[row]);
                nav_root(CATEGORY);
                if(qtest.down) selector_ticks(10);
                assert(!qtest.down && nav.category==category);
            }
        } else if(category==11) {
            tap_route(435,category_y(11,2),128,181);
            drag_samples(430,570,40,4);
            contact(0,0,0);
            assert(live_report.scroll.frames && !live_report.menu.target);
            coast_to_rest();
            assert(live_report.category_y==160+(40-9)*7);
            level_tap(435,category_y(11,5)-live_report.category_y);
            assert(screen.page==CATEGORY && !live_report.shot.command);
            level_tap(435,category_y(11,4)-live_report.category_y);
            assert(nav.no_motion);
        } else if(category==10) {
            live_report.category_y=category_y(10,4)-335;
            level_tap(435,category_y(10,4)-live_report.category_y);
            assert(live_switch(Q_LINE));
            nav_root(SPIRIT_PAGE);
            level_tap(47,45);
            nav_root(CATEGORY);
            assert(!live_report.input.request);
        }
        level_tap(56,46);
        nav_root(MAIN);
    }
    contact(1,171,224); contact(1,920,235); contact(0,0,0);
    nav_root(HOME);
    assert(nav.categories==expected_categories && nav.routed==65535 && !nav.native_opens);
    assert(!live_report.unavailable && !live_report.opening);
    tap_route(84,108,896,181);
    tap_route(915,454,896,305);
    tap_route(851,514,384,305);
    tap_route(980,514,384,305);
    for(unsigned k=0;k<2;++k) {
        unsigned i=k?SIZE:FILM,slot=selectors[i].slot;
        qtest.status[slot]=1;
        level_tap(k?900:945,k?514:456);
        nav_root(SELECT_PAGE);
        assert(live_report.selector.index==i && !live_report.selector.allowed);
        level_tap(56,46);
        qtest.status[slot]=0;
        nav_root(HOME);
    }
    qtest.enabled=0;
}

static void unavailable_test(void) {
    const struct Menu live={8,0,1,10,16},list={49,44,2,WB_ITEM,5};
    unsigned before=screen.remapped;
    mode=49;key=44;depth=0;
    submit(menu_canvas,(struct Menu){49,44,0,0,0});
    assert(live_report.opening && screen.page==UNAVAILABLE_PAGE && nav.covered);
    level_tap(55,46); level_tap(945,456);
    assert(!live_report.shot.command && screen.remapped==before);
    nav_root(HOME);
    /* Reassigned WB and size tiles, an unknown item, then a list whose
       cursor is still being populated. No contact belongs to the body. */
    depth=2;
    editor.focus_slot=4;
    submit(menu_canvas,list);
    assert(screen.page==UNAVAILABLE_PAGE && nav.covered);
    level_tap(560,444);
    assert(!live_report.shot.command && screen.remapped==before);
    level_tap(52,45);
    assert(live_switch(Q_LINE) && live_report.guard_back);
    assert(live_disp(4095)==2874);
    depth=1;
    assert(live_disp(4095)==4095 && !live_report.guard_back);
    nav_root(HOME);
    qtest.enabled=1;
    tap_route(900,514,384,305);
    qtest.enabled=0;
    depth=2;
    submit(menu_canvas,(struct Menu){49,44,2,IMAGE_SIZE,5});
    assert(screen.page==UNAVAILABLE_PAGE && nav.covered);
    nav_root(HOME);
    assert(!nav.grid && !nav.next);
    depth=2;
    submit(menu_canvas,(struct Menu){49,44,2,9999,5});
    assert(screen.page==UNAVAILABLE_PAGE && nav.covered);
    qtest.enabled=1;
    show_option(FILM,1,0);
    editor.code=999;
    submit(menu_canvas,(struct Menu){49,44,2,1908,5});
    assert(screen.page==UNAVAILABLE_PAGE && nav.covered);
    assert(!contact(1,433,252));
    show_option(FILM,1,0);
    contact(0,433,252);
    assert(!live_report.selector.target && !live_report.shot.command);
    qtest.enabled=0;
    mode=8;key=0;
    submit(NULL,live);
    assert(screen.page==PASS && !nav.covered);
    /* DRIVE reached from the new UI is protected. Do not claim an
       unrelated native menu or the long-Q layout editor. */
    drive_route(DRIVE_OPENING);
    mode=53;key=18;
    mock_drive.ready=0;
    submit(menu_canvas,(struct Menu){53,18,2,2548,7});
    assert(screen.page==DRIVE_PAGE && nav.covered && live_report.drive_pending==DRIVE_OPENING);
    white_ticks(DRIVE_TIMEOUT+1);
    submit(menu_canvas,(struct Menu){53,18,2,2548,7});
    assert(screen.page==UNAVAILABLE_PAGE && nav.covered && !live_report.drive_pending);
    mock_drive.ready=1;
    submit(menu_canvas,(struct Menu){53,18,2,2548,7});
    assert(screen.page==DRIVE_PAGE && nav.covered);
    mode=key=0;
    submit(NULL,(struct Menu){0,0,1,1448,16});
    assert(screen.page==PASS && !nav.covered && !nav.native_opens);
    assert(screen.touches==screen.releases && !screen.held);
}

/* Native Q cursor, edge-triggered MENU/OK, and independent physical rings. */
static void command_test(void) {
    struct MenuInput *m=&live_report.menu;
    *m=(struct MenuInput){0};
    qtest.enabled=1;wb.mode=35;
    output=pending=target=1;
    nav=(struct Navigation){.category=11};
    screen.field=editor.hub=editor.focus_slot=0;
    nav_root(CATEGORY);
    command_poll();
    assert(!m->rotations && !m->key_page);
    editor.focus_slot=1;
    command_poll();
    assert(m->focus_page==CATEGORY && m->selected==0 && m->rotations==1);
    for(int i=2;i<=5;i++) {
        editor.focus_slot=i;
        command_poll();
    }
    assert(m->selected==4 && live_report.category_y>0);
    assert(live_disp(3461)==3461 && !m->key_page);
    assert(live_menu_ok(2874)==2874 && !m->key_page);
    assert(live_menu_ok(3461)==4095 && m->key_page==CATEGORY);
    command_poll();
    assert(!m->key_page && m->confirms==1 && nav.no_motion);
    for(int i=0;i<15;i++) {
        assert(live_menu_ok(3461)==4095);
        command_poll();
    }
    assert(m->confirms==1 && live_menu_ok(4095)==4095 && !m->key_down);
    wb.mode=45;
    assert(live_menu_ok(3461)==3461 && !m->key_page);
    wb.mode=35;
    qtest.enabled=0;
    nav=(struct Navigation){0};
    dials=(struct Dials){.raw={center(table_F[4]),center(table_SS[5]),
                                center(table_ISO[6]),center(table_EV[4])}};
    dial_poll();dial_poll();
    assert(!m->physical && m->stable[0]==5 && m->stable[2]==12);
    set_option(IRIS,7);set_option(COMP,3);
    set_option(SPEED,1);set_option(SENSITIVITY,9);
    unsigned selection[4];
    read_choices(selection);
    assert(selection[0]==7 && selection[1]==1 && selection[2]==9 && selection[3]==3);
    dials.raw[0]=center(table_F[6]);dial_poll();
    dials.raw[0]=center(table_F[4]);dial_poll();
    assert(!m->physical && dials.iris);
    screen.held=2;
    dials.raw[0]=center(table_F[7]);
    dial_poll();dial_poll();
    assert(!m->physical && dials.iris);
    screen.held=0;
    dial_poll();dial_poll();
    assert(m->physical==1 && !dials.iris && dials.ev);
    /* Turning SS alone shifts the raw ISO ring by one in reverse. */
    dials.raw[1]=center(table_SS[6]);
    dials.raw[2]=center(table_ISO[5]);
    dial_poll();dial_poll();
    read_choices(selection);
    assert(m->physical==2 && selection[1]==5 && selection[2]==9);
    dials.raw[2]=center(table_ISO[4]);dial_poll();dial_poll();
    assert(m->physical==3 && !dials.pair && dials.ev);
    dials.raw[3]=center(table_EV[5]);dial_poll();dial_poll();
    assert(m->physical==4 && !dials.ev && !screen.held);
}

static void command_dial_tests(void) {
    struct MenuInput *m=&live_report.menu;
    *m=(struct MenuInput){0};
    struct Selector *s=&live_report.selector;
    *s=(struct Selector){0};
    qtest.enabled=1;
    memset(qtest.status,0,sizeof qtest.status);
    wb.mode=35;
    output=pending=target=1;
    nav=(struct Navigation){0};
    screen.field=editor.hub=editor.focus_slot=0;
    turn_calls=0;
    live_turn(133,1);
    assert(turn_key==133 && turn_level==1 && turn_calls==1);
    rear_raw=0;
    assert(!live_rear_press(13));
    nav_root(HOME);
    /* A press already held outside Q must not transfer into Q. */
    assert(!live_rear_press(13) && !m->key_page);
    rear_raw=1;
    assert(live_rear_press(13));
    live_turn(135,1);
    live_turn(130,0);
    assert(turn_calls==3 && !m->rear_turns && !m->front_turns);
    show_option(SIZE,0,0);
    assert(command_context() && s->allowed==7);
    live_turn(130,1);live_turn(133,1);
    command_poll();
    assert(s->preview==2 && s->prior==0 && m->rotations==2);
    live_turn(129,1);live_turn(132,1);
    command_poll();
    assert(!s->preview && !s->requested && m->rear_turns==2 && m->front_turns==2);
    live_turn(133,1);
    rear_raw=0;
    assert(live_rear_press(13) && m->rear_press==1);
    command_poll();
    assert(m->confirms==1 && s->target && s->desired[SIZE]==33);
    for(unsigned n=0;n<12;n++) {
        assert(live_rear_press(13));
        command_poll();
    }
    assert(m->confirms==1 && m->rear_press==1 && !m->key_page);
    rear_raw=1;
    assert(live_rear_press(13));
    selector_ticks(6);
    assert(qtest.down);
    qtest.readback=33;
    show_option(SIZE,1,0);
    selector_ticks(18);
    assert(!qtest.down && s->actual[SIZE]==33 && s->verified==(1u<<SIZE));
    /* A turn queued on one page must not operate the next one. */
    live_turn(133,1);
    nav_root(HOME);
    command_poll();
    assert(m->drops==1 && m->head==m->tail && !m->focus_page);
    screen.held=2;
    live_turn(130,1);
    screen.held=0;
    assert(m->drops==2 && m->head==m->tail && turn_calls==3);
    for(unsigned n=0;n<20;n++) live_turn(130,1);
    command_poll();
    assert(m->drops==6 && m->head==m->tail && m->selected==11);
    wb.mode=45;
    live_turn(129,1);
    assert(turn_calls==4 && turn_key==129 && turn_level==1);
    wb.mode=35;
    qtest.enabled=0;
}
