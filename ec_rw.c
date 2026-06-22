/*
 * ec_rw - raw Embedded Controller (EC) read/write over the Super-I/O
 *         index/data ports (0x4E/0x4F) on the AceMagic M2A Starship.
 *
 * EC access protocol:
 *   port 0x4E = index, port 0x4F = data
 *   write 0x2E to index, then a selector to data to choose a sub-register;
 *   write 0x2F to index, then read/write the value via data:
 *     selector 0x11 = EC address high byte
 *     selector 0x10 = EC address low byte
 *     selector 0x12 = EC data at the selected address (read or write)
 *
 * Build:  make            (or: gcc -O2 -o ec_rw ec_rw.c)
 * Run:    sudo ./ec_rw probe
 *
 * WARNING: writing arbitrary EC addresses can hang or power-cycle the machine.
 * Only the addresses documented in the README are known safe on this model.
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/io.h>

#define IDX 0x4e
#define DAT 0x4f

static void sio_w(unsigned char reg, unsigned char val){ outb(reg, IDX); outb(val, DAT); }
static unsigned char sio_r(unsigned char reg){ outb(reg, IDX); return inb(DAT); }
static void ec_addr(unsigned int a){ sio_w(0x2e,0x11); sio_w(0x2f,(a>>8)&0xff); sio_w(0x2e,0x10); sio_w(0x2f,a&0xff); }
static unsigned char ec_read(unsigned int a){ ec_addr(a); sio_w(0x2e,0x12); return sio_r(0x2f); }
static void ec_write(unsigned int a, unsigned char d){ ec_addr(a); sio_w(0x2e,0x12); sio_w(0x2f,d); }

int main(int argc, char**argv){
  if(ioperm(IDX,2,1)){ perror("ioperm (run as root)"); return 1; }
  if(argc>=2 && !strcmp(argv[1],"probe")){
    unsigned char s0=ec_read(0x2000), s1=ec_read(0x2001);
    printf("EC[0x2000]=0x%02X EC[0x2001]=0x%02X (expect 0x55, 0x70/0x71)\n", s0, s1);
    printf("%s\n", (s0==0x55 && (s1==0x70||s1==0x71)) ? "*** SIGNATURE MATCH - protocol verified ***" : "no match");
    return 0;
  }
  if(argc>=3 && !strcmp(argv[1],"dump")){
    unsigned int b=strtoul(argv[2],0,0);
    for(unsigned int a=b;a<b+0x80;a++){ if((a&0xf)==0)printf("\n%04X:",a); printf(" %02X",ec_read(a)); }
    printf("\n"); return 0;
  }
  if(argc>=3 && !strcmp(argv[1],"read")){ unsigned int a=strtoul(argv[2],0,0); printf("EC[0x%04X]=0x%02X\n",a,ec_read(a)); return 0; }
  if(argc>=4 && !strcmp(argv[1],"write")){ unsigned int a=strtoul(argv[2],0,0); unsigned char d=strtoul(argv[3],0,0); ec_write(a,d); printf("EC[0x%04X]:=0x%02X readback=0x%02X\n",a,d,ec_read(a)); return 0; }
  fprintf(stderr,"usage: %s probe | read <addr> | dump <base> | write <addr> <val>\n", argv[0]); return 1;
}
