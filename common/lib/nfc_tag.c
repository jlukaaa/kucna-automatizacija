#include "nfc_tag.h"
#include <string.h>

uint16_t nfc_tag_crc(const uint8_t *data, size_t n)
{
    uint16_t crc=0x6363;
    while (n--) {
        crc ^= *data++;
        for (unsigned i=0;i<8;i++)
            crc=(uint16_t)((crc>>1)^((crc&1u)?0x8408u:0u));
    }
    return crc;
}

/* Small unchained I-block exchanges; rejects unsupported frames. */
static nfc_tag_result_t exchange(const nfc_tag_io_t *io, uint8_t *pcb,
    const uint8_t *apdu, size_t na, uint8_t *data, size_t nd)
{
    uint8_t tx[20], rx[37];
    if (na>sizeof(tx)-3 || nd>sizeof(rx)-5) return NFC_TAG_ARGUMENT;
    tx[0]=*pcb;
    memcpy(tx+1,apdu,na);
    uint16_t crc=nfc_tag_crc(tx,na+1);
    tx[na+1]=(uint8_t)crc; tx[na+2]=(uint8_t)(crc>>8);
    if (!io->tx(io->ctx,NFC_TAG_ADDR7,tx,na+3) ||
        !io->rx(io->ctx,NFC_TAG_ADDR7,rx,nd+5)) return NFC_TAG_IO;
    /* Errors can be short 5-byte status frames even for a read command. */
    if (nfc_tag_crc(rx,nd+5)!=0) {
        if (nd && rx[0]==*pcb && nfc_tag_crc(rx,5)==0 &&
            !(rx[1]==0x90 && rx[2]==0x00)) return NFC_TAG_STATUS;
        return NFC_TAG_CRC;
    }
    if (rx[0]!=*pcb) return NFC_TAG_PROTOCOL;
    if (rx[nd+1]!=0x90 || rx[nd+2]!=0x00) return NFC_TAG_STATUS;
    if (nd) memcpy(data,rx+1,nd);
    *pcb ^= 1u;
    return NFC_TAG_OK;
}

static bool valid(const nfc_tag_io_t *io)
{
    return io && io->tx && io->rx && io->release;
}

static nfc_tag_result_t start(const nfc_tag_io_t *io, uint8_t *pcb)
{
    const uint8_t get=0x26;
    const uint8_t app[]={0x00,0xA4,0x04,0x00,0x07,0xD2,0x76,
                         0x00,0x00,0x85,0x01,0x01,0x00};
    *pcb=0x02;
    if (!io->tx(io->ctx,NFC_TAG_ADDR7,&get,1)) return NFC_TAG_IO;
    return exchange(io,pcb,app,sizeof(app),NULL,0);
}

static nfc_tag_result_t finish(const nfc_tag_io_t *io, nfc_tag_result_t result)
{
    /* Even an ambiguous transport error may leave a token acquired. */
    return io->release(io->ctx) ? result : NFC_TAG_RELEASE;
}

nfc_tag_result_t nfc_tag_probe(const nfc_tag_io_t *io)
{
    uint8_t pcb;
    if (!valid(io)) return NFC_TAG_ARGUMENT;
    return finish(io,start(io,&pcb));
}

static nfc_tag_result_t select_file(const nfc_tag_io_t *io,uint8_t *pcb,uint16_t id)
{
    const uint8_t cmd[]={0,0xA4,0,0x0C,2,(uint8_t)(id>>8),(uint8_t)id};
    return exchange(io,pcb,cmd,sizeof(cmd),NULL,0);
}

static nfc_tag_result_t read_bytes(const nfc_tag_io_t *io,uint8_t *pcb,
    uint16_t offset,uint8_t *data,uint8_t n)
{
    const uint8_t cmd[]={0,0xB0,(uint8_t)(offset>>8),(uint8_t)offset,n};
    return exchange(io,pcb,cmd,sizeof(cmd),data,n);
}

nfc_tag_result_t nfc_tag_read(const nfc_tag_io_t *io, uint8_t *out,
                              size_t capacity, size_t *len)
{
    uint8_t pcb, cc[15], nlen[2];
    nfc_tag_result_t r;
    uint16_t file, maximum, mle, length;
    if (!valid(io) || !len || (!out && capacity)) return NFC_TAG_ARGUMENT;
    *len=0;
    r=start(io,&pcb);
    if (r!=NFC_TAG_OK) goto end;
    r=select_file(io,&pcb,0xE103);
    if (r!=NFC_TAG_OK) goto end;
    r=read_bytes(io,&pcb,0,cc,sizeof(cc));
    if (r!=NFC_TAG_OK) goto end;
    /* M24SR standard mapping: first TLV describes a regular NDEF file. */
    if ((((unsigned)cc[0]<<8)|cc[1])<15 || cc[7]!=0x04 || cc[8]!=6
        || cc[13]!=0) { r=NFC_TAG_PROTOCOL; goto end; }
    mle=(uint16_t)((cc[3]<<8)|cc[4]);
    file=(uint16_t)((cc[9]<<8)|cc[10]);
    maximum=(uint16_t)((cc[11]<<8)|cc[12]);
    if (mle<15 || maximum<2 || maximum>8192) {r=NFC_TAG_PROTOCOL;goto end;}
    r=select_file(io,&pcb,file);
    if (r!=NFC_TAG_OK) goto end;
    r=read_bytes(io,&pcb,0,nlen,2);
    if (r!=NFC_TAG_OK) goto end;
    length=(uint16_t)((nlen[0]<<8)|nlen[1]);
    if (length>maximum-2u) { r=NFC_TAG_PROTOCOL; goto end; }
    if (length>capacity) { r=NFC_TAG_CAPACITY; goto end; }
    for (uint16_t i=0;i<length;) {
        uint16_t n=(uint16_t)(length-i);
        if(n>32) n=32;
        if(n>mle) n=mle;
        r=read_bytes(io,&pcb,(uint16_t)(i+2),out+i,(uint8_t)n);
        if(r!=NFC_TAG_OK) goto end;
        i=(uint16_t)(i+n);
    }
    r=finish(io,NFC_TAG_OK);
    if (r==NFC_TAG_OK) *len=length;
    return r;
end:
    return finish(io,r);
}
