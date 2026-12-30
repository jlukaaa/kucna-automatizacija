#include "keypad.h"
#include <assert.h>
#include <stdio.h>
typedef struct { unsigned active; uint16_t keys; } matrix_t;
static void drive(void *ctx,unsigned row,bool low)
{
    matrix_t *m=ctx;
    if(low) { assert(m->active==0); m->active=1u<<row; }
    else m->active &= ~(1u<<row);
}
static bool read_col(void *ctx,unsigned col)
{
    matrix_t *m=ctx;
    for(unsigned r=0;r<4;r++)
        if((m->active&(1u<<r))&&(m->keys&(1u<<(r*4+col)))) return true;
    return false;
}
static int advance(keypad_t *k,uint32_t *now,unsigned ms)
{
    int event=KEYPAD_NONE;
    for(unsigned i=0;i<ms;i++){
        int v=keypad_poll(k,++*now);
        if(v!=KEYPAD_NONE){ assert(event==KEYPAD_NONE); event=v; }
    }
    return event;
}
int main(void)
{
    matrix_t m={0}; keypad_t k; uint32_t now=UINT32_MAX-20;
    keypad_io_t io={&m,drive,read_col};
    assert(keypad_init(&k,io,now,2,25));
    assert(advance(&k,&now,60)==KEYPAD_NONE);
    for(int i=0;i<16;i++){
        m.keys=(uint16_t)(1u<<i);
        assert(advance(&k,&now,80)==i);
        assert(keypad_character(i)=="123A456B789C*0#D"[i]);
        assert(advance(&k,&now,80)==KEYPAD_NONE);
        m.keys=0;
        assert(advance(&k,&now,80)==KEYPAD_NONE);
    }
    m.keys=3; assert(advance(&k,&now,80)==KEYPAD_MULTI);
    m.keys=1; assert(advance(&k,&now,80)==KEYPAD_NONE);
    m.keys=0; assert(advance(&k,&now,80)==KEYPAD_NONE);
    m.keys=1; assert(advance(&k,&now,80)==0);
    m.keys=0; advance(&k,&now,80);
    m.keys=2; advance(&k,&now,8); m.keys=0;
    assert(advance(&k,&now,80)==KEYPAD_NONE);
    assert(keypad_character(-1)==0 && keypad_character(16)==0);
    puts("keypad: PASS");
    return 0;
}
