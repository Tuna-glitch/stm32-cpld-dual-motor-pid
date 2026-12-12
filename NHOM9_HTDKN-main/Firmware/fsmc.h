#ifndef _FSMC_H
#define _FSMC_H

#define BANK1_BASE_ADDR 0x60000000U
#define BANK2_BASE_ADDR 0x70000000U
#define BANK3_BASE_ADDR 0x80000000U
#define BANK4_BASE_ADDR 0x90000000U

#define getBank1Adress_16(ADDR) (BANK1_BASE_ADDR + 2U * (ADDR))
#define getBank1Adress_32(ADDR) (BANK1_BASE_ADDR + 4U * (ADDR))

void FSMC_Init(void);

#endif
