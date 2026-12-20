#ifndef GFX_LIVE_LIMITS_VALUES_H
#define GFX_LIVE_LIMITS_VALUES_H

/* GFX100RF 1.14 menu order. The maximum uses every third ISO from the
   default-sensitivity table. For minimum speed, rows 0..17 are reciprocals,
   18..23 whole seconds, and 24 is AUTO. */
static const unsigned short limits_iso[]={
    12800,10000,8000,6400,5000,4000,3200,2500,2000,1600,1250,1000,
    800,640,500,400,320,250,200,160,125,100,80
};
static const unsigned short limits_speed[]={
    2000,1000,500,400,320,250,200,160,125,100,80,60,40,30,15,8,4,2,
    1,2,4,8,15,30,0
};

static inline unsigned limits_count(unsigned field) {
    return field==0?7:field==1?23:field==2?25:0;
}

static inline unsigned limits_value(unsigned field,unsigned row) {
    if(row>=limits_count(field)) return 0;
    return field==2?limits_speed[row]:limits_iso[field?row:3*row];
}

#endif
