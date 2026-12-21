/* The photo Q root supplies the opaque modal surface and close action.
   The live gauge writes only its own strokes on the existing rear OSD. */
static void modal_heading(uint32_t *p,unsigned title) {
    clear_screen(p);
    mark(p,IMG_D_BACK,44,50,CENTER);
    mark(p,title,512,50,CENTER);
}
static unsigned sp_label(unsigned index) {
    return (gfx_english()?IMG_D_SP_0_0:IMG_D_SP_1_0)+index;
}
static void sp_border(uint32_t *p,int x,int y,int w,int h,int n,uint32_t colour) {
    rect(p,x,y,w,n,colour);rect(p,x,y+h-n,w,n,colour);
    rect(p,x,y,n,h,colour);rect(p,x+w-n,y,n,h,colour);
}
static void sp_disc(uint32_t *p,int cx,int cy,int radius,int inner,uint32_t colour) {
    for(int y=-radius;y<=radius;++y) {
        int x=radius;
        while(x*x+y*y>radius*radius) --x;
        int i=0;
        while(i*i+y*y<inner*inner) ++i;
        if(!i) rect(p,cx-x,cy+y,2*x+1,1,colour);
        else if(x>=i) {
            rect(p,cx-x,cy+y,x-i+1,1,colour);
            rect(p,cx+i,cy+y,x-i+1,1,colour);
        }
    }
}
static void sp_symbol(uint32_t *p,int x,int y,int custom) {
    if(custom) {
        sp_disc(p,x,y-16,14,12,INK);
        for(int j=0;j<20;++j) {
            int k=0;
            while(k*k+2*(20-j)*(20-j)<860) ++k;
            rect(p,x-k,y+5+j,3,1,INK);
            rect(p,x+k-2,y+5+j,3,1,INK);
            if(!j) rect(p,x-k,y+5,2*k+1,2,INK);
        }
        rect(p,x-28,y+25,57,2,INK);
    } else {
        sp_border(p,x-28,y-22,57,45,2,INK);
        rect(p,x-35,y-22,71,2,INK);rect(p,x-35,y+21,71,2,INK);
        sp_border(p,x-19,y-7,39,15,2,INK);
        rect(p,x-6,y-6,2,12,INK);rect(p,x+5,y-6,2,12,INK);
    }
}
/* Use the same dead band, indicator offset and colours in both views.
   The thin outside edge keeps the moving disc visible on bright scenes. */
static unsigned sp_axis(uint32_t *p,int x,int y,int vertical,int delta,int valid,int live) {
    int radius=live?28:33, edge=live?(vertical?175:196):215;
    int width=live?2:5, gap=radius-1;
    for(int side=-1;side<=1;side+=2) {
        int q=side<0?-edge:gap;
        if(vertical) rect(p,x-width/2,y+q,width,edge-gap,INK);
        else rect(p,x+q,y-width/2,edge-gap,width,INK);
    }
    sp_disc(p,x,y,radius,radius-(live?2:3),INK);
    if(!valid) return 0;
    int t=spirit_offset(delta);
    if(vertical) y+=t;
    else x+=t;
    if(live) sp_disc(p,x,y,22,21,0xff202020u);
    sp_disc(p,x,y,live?21:25,0,t?INK:0xff39b54au);
    return vertical?y:x;
}

void spirit_live(uint32_t *p,int ready) {
    struct Spirit *s=&live_report.spirit;
    sp_symbol(p,51,101,s->custom);
    live_report.roll_x=sp_axis(p,512,565,0,s->delta[0],ready,1);
    live_report.pitch_y=sp_axis(p,935,385,1,s->delta[1],ready,1);
    s->visible=s->custom?2:1;
    if(live_report.roll_x) s->visible|=live_report.roll_x==512?16:4;
    if(live_report.pitch_y) s->visible|=live_report.pitch_y==385?32:8;
    ++s->paints;
}
void spirit_dialog(uint32_t *p) {
    struct Spirit *s=&live_report.spirit;
    int valid=spirit_snapshot();
    modal_heading(p,sp_label(0));
    for(int i=0;i<2;++i) {
        int x=i?644:380;
        if((int)s->custom==i) rect(p,x-66,218,132,102,SELECTION_BG);
        sp_symbol(p,x,270,i);
        mark(p,sp_label(1+i),x,350,CENTER);
    }
    if(s->custom || !valid) {
        if(valid) rect(p,381,402,262,87,SELECTION_BG);
        ink(p,sp_label(valid?3:4),512,445,CENTER,valid?ON_ACCENT:DIM_TEXT);
    }
    sp_axis(p,512,570,0,s->delta[0],valid,0);
    sp_axis(p,908,365,1,s->delta[1],valid,0);
}

/* The WB list follows the camera's order, including all custom memories.
   Keep the WB badge in sync even if the user changes WB with a dial. */
static void white_sign(uint32_t *p,unsigned row,int x,int y,int tone) {
    if(row<3) {
        ink(p,IMG_D_WBC_0+row,x,y-9,CENTER,tone);
        ink(p,IMG_D_WBC_TAG,x,y+16,CENTER,tone);
    } else if(row==7) {
        sp_disc(p,x,y,13,11,INK);
        for(int i=-1;i<=1;i+=2) {
            rect(p,x-1,y+18*i-3,3,7,INK);
            rect(p,x+18*i-3,y-1,7,3,INK);
            for(int j=-1;j<=1;j+=2)
                for(int k=12;k<=15;++k) rect(p,x+i*k-1,y+j*k-1,3,3,INK);
        }
    } else if(row==8) {
        for(int pass=0;pass<2;++pass) {
            int inset=pass*3;
            unsigned c=pass?(tone==ON_ACCENT?SELECTION_BG:BLACK):INK;
            sp_disc(p,x-13,y+3,11-inset,0,c);
            sp_disc(p,x+1,y-3,17-inset,0,c);
            sp_disc(p,x+15,y+3,11-inset,0,c);
            rect(p,x-13,y+3,28,12-inset,c);
        }
    } else ink(p,IMG_D_WBC_0+row,x,y,CENTER,tone);
}
static unsigned white_row(unsigned type) {
    static const unsigned char row[]={1,0,2,7,8,9,10,11,12,13,3,4,5,6};
    return type<WB_COUNT?row[type]:WB_COUNT;
}
static void white_badge(uint32_t *p) {
    unsigned type=live_report.white.type;
    if(type>=WB_COUNT) mark(p,IMG_D_WHITE_BALANCE,84,110,CENTER);
    else if(type==13 && live_report.white.kelvin>=2500 && live_report.white.kelvin<=10000) {
        mark(p,IMG_D_WBC_6,84,91,CENTER);
        digits(p,84,127,SENSITIVITY,live_report.white.kelvin,IMG_D_SCALE_0,CENTER,0);
    } else white_sign(p,white_row(type),84,110,0);
}
static void white_arrow(uint32_t *p,int y,int sign,unsigned col) {
    for(int i=-13;i<=13;++i) rect(p,266+i,y+sign*(6-(i<0?-i:i))-1,2,3,col);
}
static void white_wheel(uint32_t *p,int x,int n,int kelvin) {
    for(int i=-2;i<=2;++i) {
        int v=n+i*(kelvin?100:1);
        if(kelvin?(v<2500 || v>10000):(v< -9 || v>9)) continue;
        int y=383+75*i;
        int tone=i==0?ON_ACCENT:GRAY_0+(i==1 || i==-1?10:5);
        int base=i?IMG_D_SCALE_0:IMG_D_CELL_0;
        int start=digits(p,x,y,SENSITIVITY,v,base,CENTER,tone);
        if(!kelvin && v) ink(p,base+(v<0?11:12),start-2,y,RIGHT,tone);
    }
}
void white_dialog(uint32_t *p) {
    struct White *w=&live_report.white;
    modal_heading(p,sp_label(5));
    rect(p,WB_SPLIT,121,1,510,RULE);
    int first=w->first,offset=live_report.wb_offset;
    int pos=first*WB_STEP-offset;
    white_arrow(p,122,-1,pos>0?INK:RULE);
    white_arrow(p,627,1,pos<(WB_COUNT-WB_ROWS)*WB_STEP?INK:RULE);
    clip_rows(WB_TOP,WB_TOP+WB_STEP*WB_ROWS);
    for(int j=offset>0?-1:0;j<WB_ROWS+(offset<0);++j) {
        unsigned row=first+j;
        if(row>=WB_COUNT) continue;
        int y=WB_TOP+WB_STEP*j+WB_STEP/2+offset;
        int current=row==editor.cursor;
        int tone=current?ON_ACCENT:WHITE_TEXT;
        if(current) rect(p,40,y-WB_STEP/2,452,WB_STEP,SELECTION_BG);
        if((w->target&255)==row+1) rect(p,42,y-27,5,54,ORANGE);
        white_sign(p,row,90,y,tone);
        ink(p,(gfx_english()?IMG_D_WB_0_0:IMG_D_WB_1_0)+row,146,y,LEFT,tone);
    }
    clip_rows(0,H);
    ink(p,sp_label(6),674,152,CENTER,DIM_TEXT);
    ink(p,sp_label(7),893,152,CENTER,DIM_TEXT);
    rect(p,565,344,409,78,SELECTION_BG);
    rect(p,805,359,1,48,0xff666666u);
    int k=w->temperature?w->temperature:(int)w->kelvin;
    if(k>=2500 && k<=10000) {
        white_wheel(p,663,k,1);
        ink(p,sp_label(11),750,383,LEFT,ON_ACCENT);
    } else ink(p,IMG_D_DASH,665,383,CENTER,ON_ACCENT);
    white_wheel(p,893,w->tint,0);
    ink(p,sp_label(8),754,615,RIGHT,editor.cursor==WB_MANUAL?WHITE_TEXT:DIM_TEXT);
    sp_disc(p,771,615,2,0,0xff999999u);
    ink(p,sp_label(w->result==2?13:9),787,615,LEFT,DIM_TEXT);
}
