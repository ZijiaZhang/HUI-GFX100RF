/* Run from the repository root with the stock GFX100RF 1.14 image. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "auto_limits.h"

static const unsigned menu[]={2217,2204,2230};
static const unsigned storage[]={2224,2211,2237};
static unsigned saved[3][3]={{4,3,2},{22,22,22},{26,26,26}};
static unsigned selector=39,deny,drop,writes,last_key,last_code;

unsigned stock_setting(unsigned key,unsigned factory) {
    assert(!factory);
    for(unsigned f=0;f<3;f++)
        if(key-storage[f]<3) return saved[f][key-storage[f]];
    assert(0);
    return ~0u;
}
unsigned stock_param_get(unsigned key) {
    assert(key==2193);
    return selector;
}
unsigned stock_param_allowed(unsigned key,unsigned code) {
    assert((key==2217 && code<7) || (key==2204 && code<23) ||
           (key==2230 && code>=2 && code<=26));
    return deny;
}
void stock_param_set(unsigned key,unsigned code) {
    ++writes;
    last_key=key;
    last_code=code;
    for(unsigned f=0;f<3;f++) {
        unsigned bank=key==menu[f]?selector-37:key-storage[f];
        if(bank>=3) continue;
        if(!drop) saved[f][bank]=code;
        return;
    }
    assert(0);
}

static uint32_t word(FILE *image,long offset) {
    unsigned char b[4];
    assert(!fseek(image,offset,SEEK_SET));
    assert(fread(b,1,4,image)==4);
    return b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);
}

/* Check every displayed row against both the menu descriptor and the
   conversion table. The speed table uses units of 1/100000 second. */
static void check_tables(void) {
    FILE *image=fopen("sd/stock-114/ffboot.bin","rb");
    assert(image);
    static const unsigned descriptor[]={0x18bb6f8,0x18ba5e8,0x18bb340};
    static const unsigned profile[]={0x19a5998,0x19a5548,0x19a5770};
    for(unsigned f=0;f<3;f++) {
        assert(word(image,descriptor[f])==menu[f]);
        unsigned codes=word(image,descriptor[f]+24);
        unsigned table=word(image,0x1c6f228+menu[f]*8);
        for(unsigned bank=0;bank<3;bank++) {
            for(unsigned mode=33;mode<=36;mode++)
                assert(word(image,profile[f]+(mode*3+bank)*4)==storage[f]+bank);
            assert(word(image,0x1c6f228+(storage[f]+bank)*8)==table);
        }
        for(unsigned row=0;row<limits_count(f);row++) {
            unsigned code=word(image,codes+row*16);
            assert(code==row+(f==2?2:0) && word(image,table+code*16)==code);
            unsigned value=limits_value(f,row);
            if(f==2) value=!value?0x7ffffffe:row>=18?value*100000:(100000+value/2)/value;
            assert(word(image,table+code*16+12)==value);
        }
        assert(word(image,codes+limits_count(f)*16)==0x7ffffffe);
    }
    fclose(image);
}

static void check_commits(void) {
    for(unsigned active=0;active<3;active++) {
        selector=37+active;
        assert(limits_active()==active);
        for(unsigned b=0;b<3;b++) {
            saved[0][b]=0;
            saved[1][b]=22;
            for(unsigned f=0;f<3;f++) {
                for(unsigned row=0;row<limits_count(f);row++) {
                    unsigned expected[3][3],code=row+(f==2?2:0);
                    memcpy(expected,saved,sizeof expected);
                    expected[f][b]=code;
                    unsigned changed=saved[f][b]!=code;
                    writes=0;
                    assert(limits_commit(b,f,row) && limits_read(b,f)==row);
                    assert(!memcmp(expected,saved,sizeof saved));
                    assert(writes==changed && limits_active()==active);
                    if(changed) {
                        assert(last_key==(b==active?menu[f]:storage[f]+b));
                        assert(last_code==code);
                    }
                }
                if(f==0) saved[0][b]=0;
            }
        }
    }
}

int main(void) {
    check_tables();
    for(unsigned b=0;b<3;b++) {
        assert(limits_value(0,limits_read(b,0))==(800u<<b));
        assert(limits_value(1,limits_read(b,1))==80);
        assert(limits_read(b,2)==24);
    }
    check_commits();
    writes=0;
    for(unsigned m=0;m<7;m++) {
        saved[0][1]=m;
        for(unsigned i=0;i<23;i++) {
            saved[1][1]=i;
            int compatible=limits_value(0,m)>=limits_value(1,i);
            assert(limits_allowed(1,0,m)==compatible);
            assert(limits_allowed(1,1,i)==compatible);
        }
    }
    saved[0][1]=4;
    saved[1][1]=12;
    assert(!limits_commit(1,0,5) && !limits_commit(1,1,11));
    assert(!limits_commit(3,0,0) && !limits_commit(0,3,0));
    assert(!limits_commit(1,2,25) && !limits_commit(0,0,~0u));
    saved[2][1]=1;
    assert(limits_read(1,2)==~0u && !limits_commit(1,2,24));
    saved[2][1]=26;
    for(deny=1;deny<=3;deny++) assert(!limits_commit(1,2,0));
    assert(!writes);
    deny=0; drop=1;
    assert(!limits_commit(1,2,0) && writes==1 && limits_read(1,2)==24);
    selector=0;
    assert(limits_active()==0);
    puts("OK: Auto ISO 1.14 tables, three independent banks, limits and readback");
}
