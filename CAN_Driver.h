/**
 * @file    can_driver.h
 * @brief   CAN2 peripheral driver for LPC2129
 *
 * Configures CAN2 (P0.23 = RD2, P0.24 = TD2) at 500 kbps on a 60 MHz PCLK.
 * Implements basic data-frame TX and blocking RX for a multi-ECU bus.
 *
 * Hardware:  LPC2129 (ARM7TDMI-S)
 * Transceiver: MCP2551 / SN65HVD230
 * Bus speed:   500 kbps  (C2BTR = 0x001C001D, PCLK = 60 MHz)
 *
 * CAN Message IDs used in this project:
 *   0x100  →  ECU-2 (Vehicle): battery%, pwm_flag (speed level)
 *   0x101  →  ECU-1 (Engine) : temperature (°C), fuel distance (cm)
 */

#ifndef CAN_DRIVER_H
#define CAN_DRIVER_H

#include <lpc21xx.h>

/* ── Type aliases ─────────────────────────────────────────────────────────── */
typedef unsigned int  u32;
typedef unsigned char u8;

/* ── CAN message structure ────────────────────────────────────────────────── */
/**
 * @brief Represents one Classical CAN 2.0A data or remote frame.
 *
 * byteA maps to C2TDA1/C2RDA (data bytes 0–3)
 * byteB maps to C2TDB1/C2RDB (data bytes 4–7)
 * For this project each payload fits in a single u32 field per frame half.
 */
typedef struct st
{
	u32 id;
	u8 rtr;
	u8 dlc;
	u32 byteA;
	u32 byteB;
}CAN_MSG;
void can_init(void);
void can_tx(CAN_MSG);
void can_rx(CAN_MSG*);
void can_init(void){
	PINSEL1 |=0x00014000;//P0.23-->RD2 & P0.24-->TD2
	VPBDIV =1; //PCLK=60MHz
	C2MOD=0x1; //CAN2 into Reset  Mode 
	AFMR=0x2; //accept all receiving messages(data/remote)
	C2BTR=0x001C001D; //B125Kbps @ PLCK=60MHz(BRP=Pclk/bit rate*16)
	C2MOD=0x0; //CAN1 into Normal Mode
}
void can_tx(CAN_MSG m1)
{
  C2TID1=m1.id;
  C2TFI1=(m1.dlc<<16);	
	if(m1.rtr==0) //if data frame
	{
		C2TFI1&=~(1<<30);//RTR=0
		C2TDA1=m1.byteA; //lower 4bytes of data
		C2TDB1=m1.byteB; //upper 4bytes of data
	}
	else{
		C2TFI1|=(1<<30); //RTR=1
	}
	C2CMR=(1<<0)|(1<<5);//Start Xmission & select Tx Buf1
	//C2CMR=(3<<0)|(1<<5);//Start Xmission & select Tx Buf1
	while((C2GSR&(1<<3))==0);//wait for data Xmission.
}
void can_rx(CAN_MSG* m1){
	while((C2GSR&0X1)==0);
	m1->id = C2RID;
	m1->dlc = (C2RFS>>16)&0xf;
	m1->rtr = (C2RFS>>30)&0x1;
	if(m1->rtr == 0){
		m1->byteA = C2RDA;
		m1->byteB = C2RDB;
	}
	C2CMR = (1<<2);//free receive buffer
}

#endif /* CAN_DRIVER_H */
