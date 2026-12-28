#include "keypad.h"

bool keypad_init(keypad_t *k, keypad_io_t io, uint32_t now,
                 uint32_t settle_ms, uint32_t debounce_ms)
{
    if (!k || !io.drive || !io.read) return false;
    *k = (keypad_t){.io=io,.driven_at=now,.changed=now,
        .settle_ms=settle_ms,.debounce_ms=debounce_ms,
        .sample=KEYPAD_NONE,.candidate=KEYPAD_NONE,.stable=KEYPAD_NONE,
        .armed=true};
    for (unsigned i=0;i<4;i++) io.drive(io.ctx,i,false);
    io.drive(io.ctx,0,true);
    return true;
}

int keypad_poll(keypad_t *k, uint32_t now)
{
    if ((uint32_t)(now-k->driven_at) < k->settle_ms) return KEYPAD_NONE;
    for (unsigned c=0;c<4;c++) {
        if (k->io.read(k->io.ctx,c))
            k->sample = k->sample==KEYPAD_NONE ? (int)(4*k->row+c) : KEYPAD_MULTI;
    }
    k->io.drive(k->io.ctx,k->row,false);
    k->row = (k->row+1u)%4u;
    k->io.drive(k->io.ctx,k->row,true);
    k->driven_at=now;
    if (k->row) return KEYPAD_NONE;
    int s=k->sample;
    k->sample=KEYPAD_NONE;
    if (s!=k->candidate) { k->candidate=s; k->changed=now; }
    if (s==k->stable || (uint32_t)(now-k->changed)<k->debounce_ms)
        return KEYPAD_NONE;
    k->stable=s;
    if (s==KEYPAD_NONE) { k->armed=true; return KEYPAD_NONE; }
    if (s==KEYPAD_MULTI) { k->armed=false; return KEYPAD_MULTI; }
    if (!k->armed) return KEYPAD_NONE;
    k->armed=false;
    return s;
}

char keypad_character(int index)
{
    static const char keys[]="123A456B789C*0#D";
    return index>=0 && index<16 ? keys[index] : '\0';
}
