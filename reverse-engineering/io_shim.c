/* Log-only io.dll shim for capturing the AceMagic CYX_RGB_LED_Tool EC traffic.
 *
 * Drop-in replacement for the InpOut32 io.dll. Exports the 4 procs the tool
 * resolves: Out32, Inp32, IsInpOutDriverOpen, IsXP64Bit. It NEVER touches real
 * I/O ports - it only logs, and mirrors the EC index/data state machine so it can:
 *   (1) decode raw Out32 writes into high-level EC_WRITE[addr]=val lines, and
 *   (2) answer the tool's signature probe (EC[0x2000]=0x55, EC[0x2001]=0x70)
 *       so the tool passes its self-check and runs all the button handlers.
 *
 * Writes "cyx_io.log" in the current working directory. Place this io.dll next to
 * the vendor tool, run it, click each button, then read the log.
 *
 * Cross-compile for 32-bit Windows (the vendor tool is 32-bit):
 *   i686-w64-mingw32-gcc -shared -O2 -o io.dll io_shim.c -Wl,--kill-at
 *
 * SPDX-License-Identifier: MIT
 */
#include <windows.h>
#include <stdio.h>

static FILE* lg(void){
    static FILE* f = NULL;
    if(!f) f = fopen("cyx_io.log","a");
    return f;
}

/* mirror of the EC access state machine */
static unsigned char cur_index = 0;   /* last value written to SIO index port 0x4e */
static unsigned char selector  = 0;   /* SIO reg 0x2e: 0x11=addr-hi 0x10=addr-lo 0x12=data */
static unsigned int  ec_addr   = 0;   /* assembled 16-bit EC RAM address */

__declspec(dllexport) void WINAPI Out32(short PortAddress, short Data){
    unsigned short p = (unsigned short)PortAddress;
    unsigned char  d = (unsigned char)Data;
    FILE* f = lg();
    if(f) fprintf(f, "OUT %04X %02X\n", p, d);
    if(p == 0x4e){
        cur_index = d;
    } else if(p == 0x4f){
        if(cur_index == 0x2e){
            selector = d;
        } else if(cur_index == 0x2f){
            if(selector == 0x11)      ec_addr = (ec_addr & 0x00ff) | ((unsigned)d << 8);
            else if(selector == 0x10) ec_addr = (ec_addr & 0xff00) | d;
            else if(selector == 0x12){
                if(f) fprintf(f, "    >>> EC_WRITE [%04X] = %02X\n", ec_addr, d);
                ec_addr = (ec_addr + 1) & 0xffff;   /* EC auto-increments */
            }
        }
    }
    if(f) fflush(f);
}

__declspec(dllexport) short WINAPI Inp32(short PortAddress){
    unsigned short p = (unsigned short)PortAddress;
    unsigned char ret = 0;
    if(p == 0x4f && cur_index == 0x2f && selector == 0x12){
        if(ec_addr == 0x2000)      ret = 0x55;   /* controller signature */
        else if(ec_addr == 0x2001) ret = 0x70;
        else                       ret = 0x00;
        ec_addr = (ec_addr + 1) & 0xffff;
    }
    FILE* f = lg();
    if(f){ fprintf(f, "IN  %04X -> %02X\n", p, ret); fflush(f); }
    return (short)ret;
}

__declspec(dllexport) int WINAPI IsInpOutDriverOpen(void){
    FILE* f = lg();
    if(f){ fprintf(f, "IsInpOutDriverOpen -> 1\n"); fflush(f); }
    return 1;
}

__declspec(dllexport) int WINAPI IsXP64Bit(void){
    FILE* f = lg();
    if(f){ fprintf(f, "IsXP64Bit -> 0\n"); fflush(f); }
    return 0;
}
