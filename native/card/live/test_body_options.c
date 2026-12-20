/* Host-only SETP contract checks. Expected rows come from the 1.14
   camera menu descriptors, independently of the production mapper. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "adjustments.h"

static const struct Example {
    unsigned key,count,index[13],saved[13];
} cases[BODY_COUNT]={
    [BODY_SHUTTER]={2418,3,{0,1,3},{0,1,2}},
    [BODY_AF_LIGHT]={209,2,{1,0},{1,0}},
    [BODY_AF_SOUND]={293,4,{0,1,2,3},{1,0,3,2}},
    [BODY_MF_ASSIST]={2258,4,{0,1,2,3},{0,1,2,3}},
    /* Colour rows below preserve High. Strength rows preserve Yellow. */
    [BODY_PEAK_COLOR]={2261,4,{1,3,5,7},{0,3,5,7}},
    [BODY_PEAK_STRENGTH]={2261,2,{6,7},{6,7}},
    [BODY_LCD]={313,11,{2,3,4,5,6,7,8,9,10,11,12},{0,1,2,3,4,5,6,7,8,9,10}},
    [BODY_EVF]={314,13,{0,1,2,3,4,5,6,7,8,9,10,11,12},{13,12,0,1,2,3,4,5,6,7,8,9,10}},
    [BODY_POWER]={340,6,{0,1,2,3,4,5},{1,0,2,3,4,5}},
    [BODY_EVF_AUTO]={323,2,{1,0},{1,0}},
};

static unsigned menu[2419],saved[2419],light,mode,prism,colour,strength,shutter;
static unsigned root=1,writes,deny,interrupt,drop,child,deny_child;
static unsigned expected_key,expected_index,expected_saved;
static int photo_root(void) {return root;}
static unsigned live_word(uintptr_t addr) {
    switch(addr) {
    case 0x28494cc: return shutter;
    case 0x288eba8: return 3;
    case 0x2849568: return light;
    case 0x284997c: return mode;
    case 0x2849980: return prism;
    case 0x2849984: return strength;
    case 0x2849988: return colour;
    default: assert(0);
    }
}
static unsigned stock_param_get(unsigned key) {
    assert(key<=2418);
    return menu[key];
}
static unsigned stock_setting(unsigned key,unsigned factory) {
    assert(key<=2418 && !factory);
    return saved[key];
}
static unsigned stock_param_allowed(unsigned key,unsigned index) {
    if(key==child) {
        assert(root && expected_key==2258 && index==menu[key]);
        return deny_child;
    }
    assert(key==expected_key && index==expected_index && root);
    if(interrupt==1) root=0;
    if(interrupt==2) {menu[2261]=0; saved[2261]=1;}
    return deny;
}
static void set_state(unsigned key,unsigned i,unsigned value) {
    if(drop!=1) menu[key]=i;
    if(drop!=2) saved[key]=value;
    if(drop==3) return;
    if(key==2418) shutter=value;
    if(key==209) light=!value;
    if(key==2258) {
        static const unsigned modes[]={0,1,1,2};
        mode=modes[i];
        if(i==2) prism=2;
        if(i==1 && !child) prism=1;
    }
    if(key==2261) {colour=i/2; strength=1+i%2;}
    if(key==2268) prism=i;
}
static void stock_param_set(unsigned key,unsigned index) {
    if(key==child) {
        assert(root && !deny_child && expected_key==2258 && index==menu[key]);
        ++writes;
        set_state(key,index,saved[key]);
        return;
    }
    assert(root && !deny && key==expected_key && index==expected_index);
    ++writes;
    set_state(key,index,expected_saved);
}
#include "body_options.h"

int main(void) {
    unsigned total=0;
    for(unsigned k=0;k<BODY_COUNT;++k) {
        const struct Example *e=&cases[k];
        assert(e->count && body_count(k)==e->count);
        assert(!body_allowed(k,e->count) && !body_commit(k,e->count));
        expected_key=e->key;
        set_state(323,1,1);
        set_state(2258,3,3);
        set_state(2261,1,0);
        for(unsigned r=0;r<e->count;++r) {
            ++total;
            unsigned from=(r+1)%e->count;
            set_state(e->key,e->index[from],e->saved[from]);
            expected_index=e->index[r];
            expected_saved=e->saved[r];
            writes=0;
            assert(body_read(k)==from && body_allowed(k,r));
            deny=1;
            assert(!body_allowed(k,r) && !body_commit(k,r));
            deny=0;
            interrupt=1;
            assert(!body_commit(k,r) && !writes);
            interrupt=0;
            root=1;
            assert(body_commit(k,r) && writes==1 && body_read(k)==r);
            assert(body_commit(k,r) && writes==1);
            saved[e->key]=~0u;
            assert(body_read(k)==~0u && !body_commit(k,r) && writes==1);
        }
    }
    writes=0;
    assert(!body_count(BODY_COUNT) && body_read(~0u)==~0u);
    assert(!body_commit(BODY_COUNT,0) && !body_allowed(~0u,0));
    set_state(323,0,0);
    assert(body_read(BODY_EVF)==~0u && !body_commit(BODY_EVF,0));
    set_state(2258,0,0);
    assert(body_read(BODY_PEAK_COLOR)==~0u && !body_commit(BODY_PEAK_STRENGTH,0));
    set_state(2418,2,3);
    assert(body_read(BODY_SHUTTER)==~0u && !body_commit(BODY_SHUTTER,0));
    /* A fresh 1.14 profile can report mechanical with saved byte 3.
       This byte is not the M+E menu index. */
    expected_key=2418;
    expected_index=expected_saved=0;
    set_state(2418,0,0);
    saved[2418]=3;
    assert(body_read(BODY_SHUTTER)==0 && body_allowed(BODY_SHUTTER,0));
    assert(body_commit(BODY_SHUTTER,0) && !writes);
    shutter=2;
    assert(body_read(BODY_SHUTTER)==~0u);
    shutter=0;
    expected_index=3;
    expected_saved=2;
    assert(body_commit(BODY_SHUTTER,2) && writes==1 && shutter==2);
    assert(body_read(BODY_SHUTTER)==2 && saved[2418]==2);
    saved[2418]=3;
    assert(body_read(BODY_SHUTTER)==~0u);
    set_state(2418,1,1);
    saved[2418]=3;
    assert(body_read(BODY_SHUTTER)==~0u);
    set_state(2418,1,1);
    expected_index=0;
    expected_saved=3; /* simulate a failed write leaving the factory byte */
    assert(!body_commit(BODY_SHUTTER,0) && writes==2);
    writes=0;
    set_state(2258,3,3);
    set_state(2261,1,0);
    expected_key=2261;
    expected_index=expected_saved=5;
    interrupt=2;
    assert(!body_commit(BODY_PEAK_COLOR,2) && !writes);
    interrupt=0;
    for(unsigned fail=1;fail<=3;++fail) {
        set_state(2261,1,0);
        drop=fail;
        assert(!body_commit(BODY_PEAK_COLOR,2));
        drop=0;
    }
    /* Both white levels use reversed stored indices. */
    set_state(2261,1,0);
    expected_index=0;
    expected_saved=1;
    assert(body_commit(BODY_PEAK_STRENGTH,0) && !colour && strength==1);
    expected_key=2258;
    expected_index=expected_saved=1;
    set_state(2258,2,2);
    set_state(2268,0,0);
    prism=2;
    writes=0;
    child=2268;
    assert(body_commit(BODY_MF_ASSIST,1) && writes==2 && prism==0);
    expected_index=expected_saved=3;
    child=2261;
    set_state(2261,5,5);
    strength=0;
    deny_child=1;
    assert(!body_commit(BODY_MF_ASSIST,3) && writes==3 && !strength);
    deny_child=0;
    assert(body_commit(BODY_MF_ASSIST,3) && writes==4 && colour==2 && strength==2);
    assert(body_commit(BODY_MF_ASSIST,3) && writes==4);
    printf("%u body settings, %u choices, stale, denied and incomplete changes OK\n",
           (unsigned)BODY_COUNT,total);
    return 0;
}
