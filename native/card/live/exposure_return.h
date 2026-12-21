/* Crossing AUTO on the iris or shutter can make 1.14 close Q to switch
   exposure programs. Keep the existing picker until the new stills
   program settles, then request one short Q press on the rear LCD. */
enum { RETURN_WINDOW=24, RETURN_SETTLE=8, RETURN_TIMEOUT=100 };

void exposure_cancel(void) {
    __atomic_store_n(&live_report.exposure_return.program,0,__ATOMIC_RELEASE);
}

void exposure_change(unsigned field,unsigned option) {
    struct ExposureReturn *r=&live_report.exposure_return;
    exposure_cancel();
    if((field!=IRIS && field!=SPEED) || screen.page!=PICK || screen.field!=field ||
       editor.active!=field || !nav.covered || !in_menu()) return;
    unsigned prior=screen.selected[field-1];
    if(prior>=steps(field) || option>=steps(field) || (!option)==(!prior)) return;
    /* In P/S/A/M (33..36), bit 0 of the zero-based index is fixed
       shutter speed, bit 1 is fixed aperture. Change just the edited bit. */
    unsigned program=live_word(0x2849358)-33u;
    unsigned mask=field==IRIS?2u:1u;
    if(program>=4 || !!(program&mask)!=!!prior) return;
    r->field=field;
    r->started=live_report.view.ticks;
    r->seen=r->samples=r->back=0;
    __atomic_store_n(&r->program,33u+(program^mask),__ATOMIC_RELEASE);
}

int exposure_cover(int q,int root,int size_menu,int live) {
    struct ExposureReturn *r=&live_report.exposure_return;
    if(!__atomic_load_n(&r->program,__ATOMIC_ACQUIRE)) return 0;
    if(screen.page==PICK && screen.field==r->field && photo_program()) {
        if(live) {
            r->seen=1;
            return 1;
        }
        if(q && root) {
            /* Exposure can start on Q's second level. Restore that picker
               directly on the root, retaining its original Back destination. */
            live_report.pager.dial=r->back?0:r->field;
            if(r->seen) exposure_cancel();
            return 0;
        }
        if(q && size_menu && !r->seen) return 0;
        if(q && !screen.depth) return 1;
    }
    exposure_cancel();
    return 0;
}

static unsigned exposure_switch(unsigned raw) {
    struct ExposureReturn *r=&live_report.exposure_return;
    unsigned program=__atomic_load_n(&r->program,__ATOMIC_ACQUIRE);
    if(!program) return raw;
    unsigned age=live_report.view.ticks-r->started;
    if(!raw || live_report.input.request || !photo_program() ||
       screen.page!=PICK || screen.field!=r->field ||
       age>(r->seen?RETURN_TIMEOUT:RETURN_WINDOW)) goto cancel;
    if(in_menu()) return raw;
    /* Half-press, playback, alerts and other native screens own their
       own controls. Never start or continue a pulse on those screens. */
    if(live_word(0x28e50ac)!=8 || live_word(0x28e97c8)) goto cancel;
    r->seen=1;
    if(!live_lcd() || live_word(0x2849358)!=program ||
       live_word(0x20f02e0)) {
        if(r->samples>RETURN_SETTLE) goto cancel;
        r->samples=0;
        return raw;
    }
    if(++r->samples>RETURN_SETTLE && r->samples<=RETURN_SETTLE+Q_SAMPLES) return 0;
    return raw;
cancel:
    exposure_cancel();
    if(r->seen) live_refresh();
    return raw;
}
