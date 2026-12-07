/*
 * acec - ACPI Embedded Controller (ports 0x62/0x66) read/write for
 *        CYX/ACEMAGIC-style LED registers (cf. acemagic-s3a-rgb protocol).
 *
 * Protocol (vendor tool equivalent):
 *   read:  poll 0x66 until IBF(0x02) clear; out 0x80 -> 0x66; out reg -> 0x62;
 *          poll until OBF(0x01) set; in 0x62.
 *   write: out 0x81 -> 0x66; out reg -> 0x62; out val -> 0x62 (IBF polling between).
 *
 * Writes are restricted to the two registers the CYX vendor tool uses:
 *   0xFC = lighting mode (0x00 off, 0x01 auto, 0x02 rainbow, 0x03 breathe, 0x04 color)
 *   0x22 = lamp bit0 (read-modify-write)
 *
 * Build:  gcc -O2 -Wall -o acec acec.c
 * Run:    sudo ./acec probe | read <reg> | mode <0-4> | lamp <on|off>
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/io.h>

#define EC_SC 0x66   /* status/command */
#define EC_DT 0x62   /* data */
#define IBF 0x02
#define OBF 0x01

static int wait_ibf(void){ for(long i=0;i<100000;i++){ if(!(inb(EC_SC)&IBF)) return 0; usleep(10);} return -1; }
static int wait_obf(void){ for(long i=0;i<100000;i++){ if(inb(EC_SC)&OBF) return 0; usleep(10);} return -1; }

static int ec_read(unsigned char reg, unsigned char *out){
  if(wait_ibf()) return -1;
  outb(0x80, EC_SC);
  if(wait_ibf()) return -1;
  outb(reg, EC_DT);
  if(wait_obf()) return -1;
  *out = inb(EC_DT);
  return 0;
}
static int ec_write(unsigned char reg, unsigned char val){
  if(wait_ibf()) return -1;
  outb(0x81, EC_SC);
  if(wait_ibf()) return -1;
  outb(reg, EC_DT);
  if(wait_ibf()) return -1;
  outb(val, EC_DT);
  return 0;
}

int main(int argc, char **argv){
  if(ioperm(EC_DT,1,1) || ioperm(EC_SC,1,1)){ perror("ioperm (run as root)"); return 1; }
  unsigned char v;
  if(argc>=2 && !strcmp(argv[1],"probe")){
    unsigned char fc=0, l22=0, d4=0;
    int r1=ec_read(0xFC,&fc), r2=ec_read(0x22,&l22), r3=ec_read(0xD4,&d4);
    printf("EC[0xFC]=0x%02X (%s) EC[0x22]=0x%02X (lamp %s) EC[0xD4]=0x%02X  [%s]\n",
      fc, r1?"read-fail":"ok", l22, r2?"?":((l22&1)?"on":"off"), d4,
      (r1|r2|r3)?"read errors":"all reads ok");
    return (r1|r2|r3)?1:0;
  }
  if(argc>=3 && !strcmp(argv[1],"read")){ unsigned r=strtoul(argv[2],0,0)&0xff; if(ec_read(r,&v)){ fprintf(stderr,"read timeout\n"); return 1; } printf("EC[0x%02X]=0x%02X\n",r,v); return 0; }
  if(argc>=3 && !strcmp(argv[1],"mode")){
    unsigned m=strtoul(argv[2],0,0)&0xff;
    if(m>4){ fprintf(stderr,"mode must be 0-4 (0 off, 1 auto, 2 rainbow, 3 breathe, 4 color)\n"); return 2; }
    if(ec_write(0xFC,(unsigned char)m)){ fprintf(stderr,"write timeout\n"); return 1; }
    if(ec_read(0xFC,&v)){ fprintf(stderr,"readback timeout\n"); return 1; }
    printf("mode 0xFC:=0x%02X readback=0x%02X\n",m,v);
    return v==m?0:1;
  }
  if(argc>=3 && !strcmp(argv[1],"lamp")){
    int on = !strcmp(argv[2],"on");
    if(ec_read(0x22,&v)){ fprintf(stderr,"read timeout\n"); return 1; }
    unsigned char nv = on ? (v|0x01) : (v&0xFE);
    if(ec_write(0x22,nv)){ fprintf(stderr,"write timeout\n"); return 1; }
    unsigned char rb; if(ec_read(0x22,&rb)){ fprintf(stderr,"readback timeout\n"); return 1; }
    printf("lamp 0x22: 0x%02X -> 0x%02X readback=0x%02X (lamp %s)\n",v,nv,rb,(rb&1)?"on":"off");
    return 0;
  }
  fprintf(stderr,"usage: %s probe | read <reg> | mode <0-4> | lamp <on|off>\n",argv[0]); return 1;
}
