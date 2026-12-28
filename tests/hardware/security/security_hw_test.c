#include "security_hw_test.h"
#include "security_test_config.h"
#include "motion.h"
#include "keypad.h"
#include "nfc_tag.h"
#include <stdio.h>

static motion_t motion;
static keypad_t keypad;
static motion_state_t last_motion=MOTION_WAIT;
static uint16_t seen;
static unsigned motion_seen;
static I2C_HandleTypeDef *bus;
static void (*print)(const char *);
static const uint16_t rows[4]=SECURITY_ROWS, cols[4]=SECURITY_COLS;

static void row_drive(void *ctx,unsigned r,bool low)
{
    (void)ctx;
    HAL_GPIO_WritePin(SECURITY_KEYPAD_PORT,rows[r],
                      low?GPIO_PIN_RESET:GPIO_PIN_SET);
}
static bool col_read(void *ctx,unsigned c)
{
    (void)ctx;
    return HAL_GPIO_ReadPin(SECURITY_KEYPAD_PORT,cols[c])==GPIO_PIN_RESET;
}
static bool wait_ready(I2C_HandleTypeDef *i2c,uint8_t addr)
{
    uint32_t start=HAL_GetTick();
    do {
        if(HAL_I2C_IsDeviceReady(i2c,(uint16_t)(addr<<1),1,10)==HAL_OK)
            return true;
        HAL_Delay(1);
    } while((uint32_t)(HAL_GetTick()-start)<100);
    return false;
}
static bool tag_tx(void *ctx,uint8_t addr,const uint8_t *p,size_t n)
{
    I2C_HandleTypeDef *i2c=ctx;
    if(HAL_I2C_Master_Transmit(i2c,(uint16_t)(addr<<1),(uint8_t *)p,
                               (uint16_t)n,100)!=HAL_OK) return false;
    if(n==1 && p[0]==0x26) return wait_ready(i2c,addr);
    return true;
}
static bool tag_rx(void *ctx,uint8_t addr,uint8_t *p,size_t n)
{
    I2C_HandleTypeDef *i2c=ctx;
    return wait_ready(i2c,addr) &&
        HAL_I2C_Master_Receive(i2c,(uint16_t)(addr<<1),p,(uint16_t)n,100)==HAL_OK;
}
static void configure_line(GPIO_TypeDef *port,uint16_t pin,uint32_t mode)
{
    GPIO_InitTypeDef cfg={0};
    cfg.Pin=pin;cfg.Mode=mode;cfg.Pull=GPIO_NOPULL;
    cfg.Speed=GPIO_SPEED_FREQ_VERY_HIGH;cfg.Alternate=SECURITY_NFC_I2C_AF;
    HAL_GPIO_Init(port,&cfg);
}
static bool bus_idle(void)
{
    return HAL_GPIO_ReadPin(SECURITY_NFC_SCL_PORT,SECURITY_NFC_SCL_PIN)==GPIO_PIN_SET &&
           HAL_GPIO_ReadPin(SECURITY_NFC_SDA_PORT,SECURITY_NFC_SDA_PIN)==GPIO_PIN_SET;
}
static void scl(GPIO_PinState s){HAL_GPIO_WritePin(SECURITY_NFC_SCL_PORT,SECURITY_NFC_SCL_PIN,s);}
static void sda(GPIO_PinState s){HAL_GPIO_WritePin(SECURITY_NFC_SDA_PORT,SECURITY_NFC_SDA_PIN,s);}

/* M24SR64-Y datasheet section 7.4, Table 78 (40 ms maximum).
 * Exclusive single-master bus required. External I2C pull-ups required.
 * No interrupts/DMA/other tasks may use the I2C bus during this operation.
 * Restores the GPIO AF open-drain configuration before returning.
 */
static bool release_token(void *ctx)
{
    I2C_HandleTypeDef *i2c=ctx;
    if(HAL_I2C_GetState(i2c)!=HAL_I2C_STATE_READY ||
       __HAL_I2C_GET_FLAG(i2c,I2C_FLAG_BUSY) || !bus_idle()) return false;
    __HAL_I2C_DISABLE(i2c);
    scl(GPIO_PIN_SET);sda(GPIO_PIN_SET);
    configure_line(SECURITY_NFC_SCL_PORT,SECURITY_NFC_SCL_PIN,GPIO_MODE_OUTPUT_OD);
    configure_line(SECURITY_NFC_SDA_PORT,SECURITY_NFC_SDA_PIN,GPIO_MODE_OUTPUT_OD);
    HAL_Delay(1);
    bool ok=bus_idle();
    if(ok){
        sda(GPIO_PIN_RESET); HAL_Delay(1); /* START */
        scl(GPIO_PIN_RESET); HAL_Delay(1);
        sda(GPIO_PIN_SET); /* device-select MSB = 1 */
        HAL_Delay(50);    /* deliberately exceed tSTART_OUT_MAX */
        scl(GPIO_PIN_SET); HAL_Delay(1);
        ok=HAL_GPIO_ReadPin(SECURITY_NFC_SCL_PORT,SECURITY_NFC_SCL_PIN)==GPIO_PIN_SET;
        scl(GPIO_PIN_RESET); HAL_Delay(1);
        sda(GPIO_PIN_RESET); HAL_Delay(1);
        scl(GPIO_PIN_SET); HAL_Delay(1);
        sda(GPIO_PIN_SET); HAL_Delay(1); /* STOP */
        ok=ok && bus_idle();
    }
    scl(GPIO_PIN_SET);sda(GPIO_PIN_SET);
    configure_line(SECURITY_NFC_SCL_PORT,SECURITY_NFC_SCL_PIN,GPIO_MODE_AF_OD);
    configure_line(SECURITY_NFC_SDA_PORT,SECURITY_NFC_SDA_PIN,GPIO_MODE_AF_OD);
    __HAL_I2C_ENABLE(i2c);
    return ok;
}

void SecurityTest_Init(I2C_HandleTypeDef *i2c,void (*log)(const char *))
{
    bus=i2c;print=log;
    if(!print) return;
    HAL_GPIO_WritePin(SECURITY_MOTION_EN_PORT,SECURITY_MOTION_EN_PIN,GPIO_PIN_SET);
    HAL_GPIO_WritePin(SECURITY_NFC_DIS_PORT,SECURITY_NFC_DIS_PIN,GPIO_PIN_RESET);
    uint32_t now=HAL_GetTick();
    motion_init(&motion,now,SECURITY_MOTION_ACTIVE_HIGH,60000,20);
    keypad_io_t kio={NULL,row_drive,col_read};
    (void)keypad_init(&keypad,kio,now,2,25);
    last_motion=MOTION_WAIT;seen=0;motion_seen=0;
    print("[MOTION] Warming up for 60 s\r\n");
    print("[KEYPAD] Press all 16 keys separately\r\n");
    print("[NFC] Write text with phone, remove phone, press n to read\r\n");
}

void SecurityTest_Task(uint32_t now)
{
    if(!print) return;
    bool raw=HAL_GPIO_ReadPin(SECURITY_MOTION_OUT_PORT,SECURITY_MOTION_OUT_PIN)==GPIO_PIN_SET;
    motion_state_t state=motion_update(&motion,now,raw);
    if(state!=last_motion && state!=MOTION_WAIT){
        print(state==MOTION_ACTIVE?"[MOTION] ON\r\n":"[MOTION] OFF\r\n");
        unsigned old=motion_seen;
        motion_seen |= state==MOTION_ACTIVE?2u:1u;
        if(motion_seen==3 && old!=3) print("[MOTION] PASS: both levels\r\n");
    }
    last_motion=state;
    int event=keypad_poll(&keypad,now);
    if(event==KEYPAD_MULTI) print("[KEYPAD] Multiple keys; release all\r\n");
    else if(event>=0 && event<16){
        char line[40];
        snprintf(line,sizeof(line),"[KEYPAD] %c\r\n",keypad_character(event));
        print(line);
        uint16_t old=seen;
        seen|=(uint16_t)(1u<<event);
        if(seen==0xFFFF && old!=seen) print("[KEYPAD] PASS: 16/16 keys\r\n");
    }
}

void SecurityTest_NFC(void)
{
    if(!print || !bus) return;
    uint8_t data[256];
    size_t n=0;
    char line[80];
    nfc_tag_io_t io={bus,tag_tx,tag_rx,release_token};
    nfc_tag_result_t r=nfc_tag_read(&io,data,sizeof(data),&n);
    if(r!=NFC_TAG_OK){
        snprintf(line,sizeof(line),"[NFC] FAIL: result %d\r\n",(int)r);
        print(line); return;
    }
    snprintf(line,sizeof(line),"[NFC] PASS: read %u NDEF bytes\r\n",(unsigned)n);
    print(line);
    for(size_t i=0;i<n;i+=16){
        size_t end=n-i>16?i+16:n;
        unsigned pos=0;
        for(size_t j=i;j<end;j++){
            int written=snprintf(line+pos,sizeof(line)-pos,"%02X ",(unsigned)data[j]);
            if(written<0) break;
            pos+=(unsigned)written;
        }
        snprintf(line+pos,sizeof(line)-pos,"\r\n");
        print(line);
    }
    print("[NFC] I2C session release sequence sent; verify phone reads again\r\n");
}
