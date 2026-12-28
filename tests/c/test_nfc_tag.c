#include "nfc_tag.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
typedef struct {
    unsigned phase, releases, reads;
    bool bad_crc, bad_status, fail_tx, fail_release;
    uint8_t pcb;
    uint16_t file, offset;
    unsigned count;
} fake_t;
static bool tx(void *ctx,uint8_t address,const uint8_t *p,size_t n)
{
    fake_t *f=ctx;
    assert(address==0x56);
    if(f->fail_tx) return false;
    if(!f->phase){assert(n==1 && p[0]==0x26); f->phase=1;f->pcb=2;return true;}
    assert(p[0]==f->pcb && nfc_tag_crc(p,n)==0);
    if(f->phase==1){
        const uint8_t select[]={0x02,0,0xA4,4,0,7,0xD2,0x76,0,0,0x85,1,1,0,0x35,0xC0};
        assert(n==sizeof(select) && !memcmp(p,select,n));
        f->count=0;
    } else if(p[2]==0xA4) {
        assert(n==10 && p[4]==0x0C && p[5]==2);
        f->file=(uint16_t)((p[6]<<8)|p[7]);f->count=0;
        assert(f->file==0xE103 || f->file==1);
    } else {
        assert(p[2]==0xB0 && n==8);
        f->offset=(uint16_t)((p[3]<<8)|p[4]);f->count=p[5];
    }
    f->phase++;
    return true;
}
static const uint8_t cc[15]={0,15,0x20,0,0xF6,0,0xF6,4,6,0,1,0x20,0,0,0};
static const uint8_t ndef[]={0xD1,1,5,'T',2,'e','n','O','K'};
static bool rx(void *ctx,uint8_t address,uint8_t *p,size_t n)
{
    fake_t *f=ctx; assert(address==0x56 && n==f->count+5);
    p[0]=f->pcb;
    if(f->count){
        if(f->file==0xE103){assert(f->offset==0 && f->count==15);memcpy(p+1,cc,15);}
        else if(f->offset==0){assert(f->count==2);p[1]=0;p[2]=sizeof(ndef);}
        else {assert(f->offset==2 && f->count==sizeof(ndef));memcpy(p+1,ndef,sizeof(ndef));}
    }
    p[n-4]=f->bad_status?0x6A:0x90;p[n-3]=f->bad_status?0x82:0;
    uint16_t crc=nfc_tag_crc(p,n-2);
    p[n-2]=(uint8_t)crc;p[n-1]=(uint8_t)(crc>>8);
    if(f->bad_crc) p[n-1]^=1;
    f->pcb^=1;f->reads++;
    return true;
}
static bool release(void *ctx){fake_t *f=ctx;f->phase=0;f->releases++;return !f->fail_release;}
int main(void)
{
    fake_t f={0};nfc_tag_io_t io={&f,tx,rx,release};
    const uint8_t v[]={0xC2};
    assert(nfc_tag_crc(v,1)==0xB4E0);
    assert(nfc_tag_probe(&io)==NFC_TAG_OK && f.releases==1);
    uint8_t buf[64];size_t n=0;
    assert(nfc_tag_read(&io,buf,sizeof(buf),&n)==NFC_TAG_OK);
    assert(n==sizeof(ndef) && !memcmp(buf,ndef,n));
    assert(nfc_tag_read(&io,buf,1,&n)==NFC_TAG_CAPACITY && n==0);
    f.bad_crc=true;assert(nfc_tag_probe(&io)==NFC_TAG_CRC);f.bad_crc=false;
    f.bad_status=true;assert(nfc_tag_probe(&io)==NFC_TAG_STATUS);f.bad_status=false;
    f.fail_tx=true;assert(nfc_tag_probe(&io)==NFC_TAG_IO);f.fail_tx=false;
    f.fail_release=true;assert(nfc_tag_probe(&io)==NFC_TAG_RELEASE);
    assert(f.releases==7);
    assert(nfc_tag_probe(NULL)==NFC_TAG_ARGUMENT);
    puts("nfc_tag: PASS");
    return 0;
}
