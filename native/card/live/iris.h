/* A virtual aperture ring crossing A can make 1.14 close Q to switch
   exposure programs. Keep the existing picker until the new stills
   program settles, then request one short Q press on the rear LCD. */
enum { IRIS_WINDOW=24, IRIS_SETTLE=8, IRIS_TIMEOUT=100 };

void iris_cancel(void) {
    __atomic_store_n(&live_report.iris.program,0,__ATOMIC_RELEASE);
}

void iris_change(unsigned option) {
    struct IrisReturn *r=&live_report.iris;
    unsigned prior=screen.selected[0];
    iris_cancel();
    if(prior>16 || (!option)==(!prior) || screen.page!=PICK || screen.field!=IRIS ||
       editor.active!=IRIS || !nav.covered || !in_menu()) return;
    unsigned program=live_word(0x2849358);
    /* PSAM are 33..36. Only A <-> P and M <-> S change the iris alone. */
    if(program-33u>=4 || (program<35)!=(!prior)) return;
    r->started=live_report.view.ticks;
    r->seen=r->samples=r->back=0;
    __atomic_store_n(&r->program,option?program+2:program-2,__ATOMIC_RELEASE);
}

int iris_cover(int q,int root,int size_menu,int live) {
    struct IrisReturn *r=&live_report.iris;
    if(!__atomic_load_n(&r->program,__ATOMIC_ACQUIRE)) return 0;
    if(screen.page==PICK && screen.field==IRIS && photo_program()) {
        if(live) {
            r->seen=1;
            return 1;
        }
        if(q && root) {
            /* Exposure can start on Q's second level. Restore that picker
               directly on the root, retaining its original Back destination. */
            live_report.pager.dial=r->back?0:IRIS;
            if(r->seen) iris_cancel();
            return 0;
        }
        if(q && size_menu && !r->seen) return 0;
        if(q && !screen.depth) return 1;
    }
    iris_cancel();
    return 0;
}

static unsigned iris_switch(unsigned raw) {
    struct IrisReturn *r=&live_report.iris;
    unsigned program=__atomic_load_n(&r->program,__ATOMIC_ACQUIRE);
    if(!program) return raw;
    unsigned age=live_report.view.ticks-r->started;
    if(!raw || live_report.input.request || !photo_program() ||
       screen.page!=PICK || screen.field!=IRIS ||
       age>(r->seen?IRIS_TIMEOUT:IRIS_WINDOW)) goto cancel;
    if(in_menu()) return raw;
    /* Half-press, playback, alerts and other native screens own their
       own controls. Never start or continue a pulse on those screens. */
    if(live_word(0x28e50ac)!=8 || live_word(0x28e97c8)) goto cancel;
    r->seen=1;
    if(!live_lcd() || live_word(0x2849358)!=program ||
       live_word(0x20f02e0)) {
        if(r->samples>IRIS_SETTLE) goto cancel;
        r->samples=0;
        return raw;
    }
    if(++r->samples>IRIS_SETTLE && r->samples<=IRIS_SETTLE+Q_SAMPLES) return 0;
    return raw;
cancel:
    iris_cancel();
    if(r->seen) live_refresh();
    return raw;
}
