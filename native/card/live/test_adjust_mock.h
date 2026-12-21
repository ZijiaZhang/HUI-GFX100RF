#ifndef GFX_TEST_ADJUST_MOCK_H
#define GFX_TEST_ADJUST_MOCK_H

/* These are camera option indices and their stored values. Keep the tables
   independent of the row mappings used by the menu under test. */
struct MockBodyParam {
    unsigned key,index,count;
    int stored[13];
};
struct MockIsoParam {
    unsigned key,min,max,bank[3];
};
static struct MockAdjust {
    struct MockBodyParam body[9];
    struct MockIsoParam iso[3];
    unsigned selector,deny,drop,writes,last,peak_busy;
} mock_adjust;

static void reset_adjust_mock(void) {
    mock_adjust=(struct MockAdjust){
        .body={
            {2418,0,4,{0,1,-1,2}}, /* mechanical, electronic, M+E */
            {209,0,2,{0,1}},
            {293,1,4,{1,0,3,2}},
            {2258,3,4,{0,1,2,3}},
            {2261,1,8,{1,0,2,3,4,5,6,7}},
            {313,7,13,{-1,-1,0,1,2,3,4,5,6,7,8,9,10}},
            {314,7,13,{13,12,0,1,2,3,4,5,6,7,8,9,10}},
            {323,1,2,{0,1}}, /* manual EVF brightness */
            {340,1,6,{1,0,2,3,4,5}}
        },
        .iso={
            {2217,0,6,{4,3,2}},
            {2204,0,22,{22,22,22}},
            {2230,2,26,{26,26,26}}
        },
        .selector=39
    };
    mock_drive.shutter=0;
}

static struct MockBodyParam *mock_body_param(unsigned key) {
    for(unsigned i=0;i<sizeof mock_adjust.body/sizeof mock_adjust.body[0];++i)
        if(mock_adjust.body[i].key==key) return &mock_adjust.body[i];
    return NULL;
}
static struct MockIsoParam *mock_iso_param(unsigned key) {
    for(unsigned i=0;i<3;++i) {
        struct MockIsoParam *p=&mock_adjust.iso[i];
        if(key==p->key || key-(p->key+7)<3) return p;
    }
    return NULL;
}

/* Reject forbidden choices before SET, or let SET return without changing
   the readback. Tests can distinguish a denied write from a lost one. */
static unsigned mock_adjust_limit(unsigned key,unsigned index) {
    struct MockBodyParam *b=mock_body_param(key);
    if(b) assert(index<b->count && b->stored[index]>=0);
    else {
        struct MockIsoParam *p=mock_iso_param(key);
        assert(p && key==p->key && index>=p->min && index<=p->max);
    }
    return mock_adjust.deny==key;
}
static void mock_adjust_write(unsigned key,unsigned index) {
    struct MockIsoParam *p=mock_iso_param(key);
    assert(!mock_adjust_limit(p?p->key:key,index));
    ++mock_adjust.writes;
    mock_adjust.last=key;
    if(p) {
        /* Only the active bank uses the menu SET path, which also updates
           metering. Edits to other presets use their indexed PSAM keys. */
        unsigned active=mock_adjust.selector-37;
        if(active>=3) active=0;
        unsigned bank=key==p->key?active:key-(p->key+7);
        assert(bank<3 && (bank==active)==(key==p->key));
        if(mock_adjust.drop!=key && mock_adjust.drop!=p->key) p->bank[bank]=index;
    } else if(mock_adjust.drop!=key) {
        struct MockBodyParam *b=mock_body_param(key);
        b->index=index;
        if(key==2418) mock_drive.shutter=b->stored[index];
    }
}
#endif
