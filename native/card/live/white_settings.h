/* GFX100RF 1.14 still-photo WB menu operations. Use the active profile
   selected by the camera. No settings block or imaging register writes. */
extern unsigned stock_setting(unsigned key,unsigned factory);
extern unsigned stock_set_setting(unsigned key,unsigned value,unsigned mode);
extern void stock_wb_kelvin(unsigned k);
extern void stock_wb_shift(int value,unsigned slot,unsigned axis);
extern void stock_wb_red(int value,unsigned type);
extern void stock_wb_blue(int value,unsigned type);
extern void stock_wb_apply(unsigned mode);
enum { KEY_K=1662, KEY_RED_K=2005, KEY_BLUE_K=2050, TYPE_K=13 };

static void white_restore(struct White *w) {
    w->temperature=(int)w->saved_k;
    w->tint=(w->red+w->blue+18)/2-9;
}
static void white_load(struct White *w) {
    unsigned k=stock_setting(KEY_K,0);
    unsigned r=stock_setting(KEY_RED_K,0),b=stock_setting(KEY_BLUE_K,0);
    w->active=2;
    if(k>=2500 && k<=10000 && k%10==0 && r<=18 && b<=18) {
        w->saved_k=k;
        w->red=9-(int)r;
        w->blue=9-(int)b;
        w->active=1;
        w->result=0;
    } else w->result=2;
    white_restore(w);
}
static void white_commit(struct White *w) {
    unsigned axis=w->edit,k=w->temperature;
    int tint=w->tint;
    white_load(w);
    if(w->active!=1 || (axis!=1 && axis!=2) ||
       !photo_program() || live_word(0x284943c)!=TYPE_K ||
       (live_word(0x28e76f0)!=WB_MANUAL) || live_word(0x28e76ec)!=3 ||
       k<2500 || k>10000 || k%10 || tint< -9 || tint>9) {
        ++w->rejected;
        w->result=2;
        return;
    }
    /* Tint is a green/magenta shift. Preserve a preexisting R-B difference
       by moving the two axes equally within their common headroom. */
    int r=w->red,b=w->blue;
    if(axis==2) {
        k=w->saved_k;
        int delta=input_clip(tint-w->tint,-9-(r<b?r:b),9-(r>b?r:b));
        r+=delta;
        b+=delta;
    }
    ++w->attempts;
    if(k!=w->saved_k) {
        stock_wb_kelvin(k);
        stock_set_setting(KEY_K,k,0);
    }
    if(r!=w->red || b!=w->blue) {
        stock_wb_shift(r,0,0);
        stock_wb_shift(b,0,1);
        stock_wb_red(r,TYPE_K);
        stock_wb_blue(b,TYPE_K);
    }
    stock_wb_apply(0);
    white_load(w);
    w->shown_red=(int)live_word(0x2849444);
    w->shown_blue=(int)live_word(0x2849448);
    if(w->active==1 && w->saved_k==k && w->red==r && w->blue==b &&
       (live_word(0x2849440)&65535)==k && w->shown_red==r && w->shown_blue==b) {
        w->result=1;
        ++w->applied;
    } else {
        w->result=2;
        ++w->failed;
    }
}
