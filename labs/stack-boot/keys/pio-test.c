#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define USB_SYNC 0x80
#define USB_PID_DATA0 0xc3
#define USB_PID_OUT 0xe1
#define DMA_CH0_CTRL_TRIG_AHB_ERROR_BITS 1
typedef struct { unsigned tx_ch; } pio_port_t;
static struct {struct {unsigned ctrl_trig;} ch[8];} dma,*dma_hw=&dma;
static uint32_t now;
static unsigned tokens;
static uint32_t time_us_32(void){return now;}
static void park_receiver(pio_port_t *p){(void)p;}
static void pio_usb_bus_send_token(pio_port_t *p,unsigned pid,unsigned addr,unsigned ep){
 assert(p->tx_ch==7 && pid==USB_PID_OUT && addr==4 && ep==2); ++tokens;
}
static void pio_usb_bus_usb_transfer(pio_port_t *p,uint8_t *buf,unsigned n){
 assert(p && buf && n>=392 && n<=464);
}
static unsigned calc_usb_crc16(uint8_t *p,unsigned n){
 unsigned crc=65535;
 while(n--){crc^=*p++;for(int i=0;i<8;i++)crc=(crc>>1)^((crc&1)?0xa001:0);}
 return crc^65535;
}
#include "iso.inc"
int main(void){
 pio_port_t pp={7};
 int16_t pcm[96];
 memset(pcm,255,sizeof pcm);
 init_packets();
 iso.addr=4;iso.endpoint=2;iso.start=2;iso.wait=4;iso.mode=1;
 for(unsigned i=0;i<30000;i++){
   now+=1000;
   if(i>=4 && i!=17000)publish(iso.produced,pcm);
   r112_sof(&pp,i);
   if(i==17000)assert(iso.z==5 && !iso.muted);
 }
 assert(tokens==30000 && iso.music==29995 && iso.underruns==1 && iso.tx==30000);
 assert(iso.left==48*iso.music && iso.right==iso.left);
 iso.mode=0;r112_sof(&pp,30000);assert(tokens==30000);
 puts("PIO ISO simulation passed 30000 SOFs, 4 silent prefill, 1 underrun, 29995 stereo frames of 48 samples, endpoint 2, stop");
}
