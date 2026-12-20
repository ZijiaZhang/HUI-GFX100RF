#ifndef GFX_LIVE_INTERVAL_SETTINGS_H
#define GFX_LIVE_INTERVAL_SETTINGS_H

/* 1.14 menu 0x1926378. The six fields use their literal numeric values.
   The delay is in minutes and zero frames means unlimited. */
struct IntervalValues { unsigned seconds,frames,delay; };
extern unsigned stock_param_allowed(unsigned key,unsigned index);
extern unsigned stock_param_get(unsigned key);
extern void stock_param_set(unsigned key,unsigned index);
extern unsigned stock_setting(unsigned key,unsigned factory);

static inline int interval_read(struct IntervalValues *out) {
    if(!out) return 0;
    unsigned v[6];
    for(unsigned i=0;i<6;++i) v[i]=stock_param_get(1690+i);
    if(v[0]>24 || v[1]>59 || v[2]>59 || v[3]>999 || v[4]>24 || v[5]>59) return 0;
    unsigned seconds=v[0]*3600+v[1]*60+v[2],delay=v[4]*60+v[5];
    if(!seconds || seconds>86400 || delay>1440) return 0;
    out->seconds=seconds;
    out->frames=v[3];
    out->delay=delay;
    return 1;
}

/* Caller owns the still-photo menu context. Only edit an idle timer.
   SETPARAM at 0x2e776a4 clears smaller units at 24 h and forces a 1 s
   minimum. Re-read each child after its parent before checking permission. */
static inline int interval_set(const struct IntervalValues *v) {
    if(!v || !v->seconds || v->seconds>86400 || v->frames>999 || v->delay>1440 ||
       stock_setting(1698,0) || stock_param_allowed(1689,6)) return 0;
    unsigned fields[]={v->seconds/3600,v->seconds/60%60,v->seconds%60,
                       v->frames,v->delay/60,v->delay%60};
    for(unsigned i=0;i<6;++i) {
        unsigned key=1690+i;
        if(stock_param_get(key)==fields[i]) continue;
        if(stock_param_allowed(1689,i) || stock_param_allowed(key,fields[i]) ||
           stock_setting(1698,0)) return 0;
        stock_param_set(key,fields[i]);
        if(stock_param_get(key)!=fields[i]) return 0;
    }
    struct IntervalValues actual;
    return interval_read(&actual) && actual.seconds==v->seconds &&
           actual.frames==v->frames && actual.delay==v->delay && !stock_setting(1698,0);
}

/* Move in whole units with carry between adjacent time fields. */
static inline struct IntervalValues interval_step(struct IntervalValues v,unsigned field,int n) {
    static const unsigned short units[]={3600,60,1,1,60,1};
    if(field>=6) return v;
    unsigned *part=field<3?&v.seconds:field==3?&v.frames:&v.delay;
    int min=field<3, max=field<3?86400:field==3?999:1440;
    int value=(int)*part+n*units[field];
    *part=value<min?min:value>max?max:value;
    return v;
}

#endif
