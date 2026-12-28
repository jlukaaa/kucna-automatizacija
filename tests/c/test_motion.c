#include "motion.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    motion_t m;
    motion_init(&m,100,true,60000,20);
    assert(motion_update(&m,100,true)==MOTION_WAIT);
    assert(motion_update(&m,60099,true)==MOTION_WAIT);
    assert(motion_update(&m,60100,false)==MOTION_IDLE);
    assert(motion_update(&m,60101,true)==MOTION_IDLE);
    assert(motion_update(&m,60119,false)==MOTION_IDLE);
    assert(motion_update(&m,60120,true)==MOTION_IDLE);
    assert(motion_update(&m,60140,true)==MOTION_ACTIVE);
    assert(motion_update(&m,60141,false)==MOTION_ACTIVE);
    assert(motion_update(&m,60161,false)==MOTION_IDLE);
    motion_init(&m,UINT32_MAX-5,false,10,5);
    assert(motion_update(&m,2,true)==MOTION_WAIT);
    assert(motion_update(&m,4,true)==MOTION_IDLE);
    assert(motion_update(&m,5,false)==MOTION_IDLE);
    assert(motion_update(&m,10,false)==MOTION_ACTIVE);
    puts("motion: PASS");
    return 0;
}
