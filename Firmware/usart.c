#include "stm32f4xx.h"
#include "usart.h"
#include "stdint.h"
#include "circularBuffer.h"
// select board: FMAX2 or DISCOVERY 
#define FMAX2

// configuration
#define RX_BUFFER_SIZE 128U
#define USART_BAUDRATE 115200U
#define USART1_CLOCK_HZ 84000000U
#define USART2_CLOCK_HZ 42000000U

// static variables & functions
static uint8_t rxBuffer[RX_BUFFER_SIZE];
static volatile bool usart_tx_busy = false;
static CircularBuffer *pRxBuff;

#if defined FMAX2
// USART1 init and blocking funcs
void USART_Init(void)
{
    // enable GPIOA clocl
    RCC->AHB1ENR |= (1<<0);
    // enable USART1 clock 
    RCC->APB2ENR |= (1<<4);
    // PA9 and PA10 alt func mode
    GPIOA->MODER &= ~((3U<<18)|(3U<<20));
    GPIOA->MODER |=  ((2U<<18)|(2U<<20));
    // High speed and pull-up on PA9 (TX) / PA10 (RX) to prevent floating RX glitches
    GPIOA->OSPEEDR |= ((3U<<18)|(3U<<20));
    GPIOA->PUPDR &= ~((3U<<18)|(3U<<20));
    GPIOA->PUPDR |=  ((1U<<18)|(1U<<20));
    // AF7 for both PA9 and 10
    GPIOA->AFR[1] &= ~((15<<4)|(15<<8));
    GPIOA->AFR[1] |=  ((7<<4)|(7U<<8));
    // disable USART1 
    USART1->CR1 &= ~(1<<13);
    // 8bit-data, 1 start bit,no parity, oversampling by 16
    USART1->CR1 &= ~((1<<12)|(1<<10)|(1<<15));
    // 1 stop bit
    USART1->CR2 &= ~(3<<12);
    // 115200 Baud
    USART1->BRR =  USART1_CLOCK_HZ / USART_BAUDRATE;
    // Enable TX, RX, IDLE interrupt
    USART1->CR1 |= (1<<3)|(1<<2)|(1<<4);
    // NVIC mapping
    NVIC_EnableIRQ(USART1_IRQn);
    // enable USART1
    USART1->CR1 |= (1<<13);
}

// a read from SR and a write to DR clear TC flag
void USART_SendBuffer(const uint8_t *data, uint16_t length)
{
	for (uint16_t i = 0U; i < length; i++)
	{
		while (!(USART1->SR & (1U << 7))); // TXE flag
		USART1->DR = data[i];
	}
	while (!(USART1->SR & (1U << 6))); // TC flag
}

// DMA funcs
void USART_DMA_RX_Init(CircularBuffer *pCBuffer)
{
			pRxBuff = pCBuffer;
			// enable clocl for DMA
			RCC->AHB1ENR |= (1<<22);
			// disable DMA 
			DMA2_Stream2->CR &= ~(1<<0);
			while(DMA2_Stream2->CR & 1);
			// clear interrupt flags
			DMA2->LIFCR = (0x3F<<16);
			// set the peripheral register address
			DMA2_Stream2->PAR = (uint32_t)&USART1->DR;
			// set the memory adress 
			DMA2_Stream2->M0AR = (uint32_t)rxBuffer;
			// configure the total number of data transfer
			DMA2_Stream2->NDTR = RX_BUFFER_SIZE;
			
			/*   CR Configuration */
			DMA2_Stream2->CR = 0;
			// select channel 4 on stream 2
			DMA2_Stream2->CR |= (4<<25);
			// low priority, pep to mem, circular mode, memory incement mode, 8 bit pep-m
			DMA2_Stream2->CR |= (1<<10)|(1<<8); 
			// active DMA
			DMA2_Stream2->CR |= (1<<0);
			// clear any stale RXNE/ORE/FE/NE/PE/IDLE before enabling DMA RX & Error IRQ
			(void)USART1->SR;
			(void)USART1->DR;
			// enable USART1 DMAR (bit 6) and EIE error interrupt (bit 0)
			USART1->CR3 |= (1U<<6)|(1U<<0);
}

void USART_DMA_TX_Init(void)
{
		 // enable clock for DMA
		 RCC->AHB1ENR |= (1<<22);
		 // disable DMA
		 DMA2_Stream7->CR &= ~(1<<0);
		 while (DMA2_Stream7->CR & (1<<0));
		 // clear flags
		 DMA2->HIFCR = (0x3F<<22);
		 // set peripheral register address
		 DMA2_Stream7->PAR = (uint32_t)&USART1->DR;
		 
		 DMA2_Stream7->CR = 0;
		 //select channel 4
		 DMA2_Stream7->CR |= (4<<25);
	   // low priority, mem to pep, non-circular mode, memory incement mode, 8 bit pep-m, full and error interrupts
		 DMA2_Stream7->CR |= (1<<10)|(1<<6)|(1<<4)|(1<<2);
		 // NVIC 
		 NVIC_EnableIRQ(DMA2_Stream7_IRQn);
}

static bool USART_DMA_Receive(void)
{
	static uint16_t old_pos = 0U;
	uint16_t new_pos = (uint16_t)(RX_BUFFER_SIZE - DMA2_Stream2->NDTR);
	uint16_t length;

	if (new_pos == old_pos)
		return false;

	if (new_pos > old_pos)
	{
		length = (uint16_t)(new_pos - old_pos);
		if (!bufferPushArray(pRxBuff, (rxBuffer + old_pos), length))
		{
			return false;
		}
	}
	else // RX_DMA_BUFFER has wrapped around
	{
		length = (uint16_t)(RX_BUFFER_SIZE - old_pos + new_pos);
		if (length > (CBUFFER_SIZE - pRxBuff->count))
			return false;

		if (!bufferPushArray(pRxBuff, (rxBuffer + old_pos), (uint16_t)(RX_BUFFER_SIZE - old_pos)))
			return false;
		if (new_pos > 0U)
		{
			if (!bufferPushArray(pRxBuff, rxBuffer, new_pos))
				return false;
		}
	}
	old_pos = new_pos;
	return true;
}

bool USART_DMA_Transmit(const uint8_t *pBuff, uint16_t length)
{
	if (usart_tx_busy || !pBuff || length == 0U)
		return false;
	// disable USART DMA TX request (bit DMAT)
	USART1->CR3 &= ~(1U<<7);
	// disable DMA 
	DMA2_Stream7->CR &= ~(1U<<0);
	while (DMA2_Stream7->CR & (1U<<0));
	// set memory address and NDTR
	DMA2_Stream7->M0AR = (uint32_t)pBuff;
	DMA2_Stream7->NDTR = length;
	// clear flags
	DMA2->HIFCR = (0x3DU<<22);
	usart_tx_busy = true;
	// enable DMA
	DMA2_Stream7->CR |= (1U<<0);
	// enable USART DMA TX request
	USART1->CR3 |= (1U<<7);
	return true;
}

bool USART_DMA_TX_IsBusy(void)
{
	return usart_tx_busy;
}


/* Interrupt handlers */

// IDLE and error flags (ORE/NE/FE/PE) are cleared by reading SR then DR
void USART1_IRQHandler(void)
{
	uint32_t sr = USART1->SR;
	if (sr & ((1U<<4) | (1U<<3) | (1U<<2) | (1U<<1) | (1U<<0)))  // IDLE or ORE/NE/FE/PE
	{
		volatile uint32_t dr = USART1->DR;
		(void)dr;
		USART_DMA_Receive();
	}
}


void DMA2_Stream7_IRQHandler(void)
{
	uint32_t status = DMA2->HISR;
	if (status & (1<<25))  // transfer error 
	{
		DMA2->HIFCR = (1<<25);
		// disable USART1 TX DMA and DMA2 stream 7
		USART1->CR3 &= ~(1<<7);
		DMA2_Stream7->CR &= ~(1<<0);
		usart_tx_busy = false;
	}
	
	if (status & (1<<27)) // transfer full
	{
		DMA2->HIFCR = (1<<27);
		// disable USART1 TX DMA and DMA2 stream 7
		USART1->CR3 &= ~(1<<7);
		DMA2_Stream7->CR &= ~(1<<0);
		usart_tx_busy = false;
	}
}
#endif



#if defined DISCOVERY
// USART2 init and blocking funcs
void USART_Init(void)
{
    // enable GPIOA clocl
    RCC->AHB1ENR |= (1<<0);
    // enable USART1 clock 
    RCC->APB1ENR |= (1<<17);
    // PA2 and PA3 alt func mode
    GPIOA->MODER &= ~((3<<6)|(3<<4));
    GPIOA->MODER |=  ((2<<6)|(2<<4));
    // AF7 for both PA2 and PA3
		GPIOA->MODER &= ~((15<<12)|(15<<8));
    GPIOA->AFR[0] |=  ((7<<12)|(7<<8));
    // disable USART2
    USART2->CR1 &= ~(1<<13);
    // 8bit-data, 1 start bit,no parity, oversampling by 16
    USART2->CR1 &= ~((1<<12)|(1<<10)|(1<<15));
    // 1 stop bit
    USART2->CR2 &= ~(3<<12);
    // 115200 Baud
    USART2->BRR = USART2_CLOCK_HZ / USART_BAUDRATE;
    // Enable TX, RX, IDLE interrupt
    USART2->CR1 |= (1<<3)|(1<<2)|(1<<4);
    // NVIC mapping
    NVIC_EnableIRQ(USART2_IRQn);
    // enable USART2
    USART2->CR1 |= (1<<13);
}

// a read from SR and a write to DR clear TC flag
void USART_SendBuffer(const uint8_t *data, uint8_t length)
{
	for (int i=0;i<length;i++)
	{
		while (!(USART2->SR & (1<<7))); // TXE flag
		USART2->DR = data[i];
	}
	while(!(USART2->SR & (1<<6))); // TC flag
}

// DMA funcs
void USART_DMA_RX_Init(CircularBuffer *pCBuffer)
{
			pRxBuff = pCBuffer;
			// enable clocl for DMA1
			RCC->AHB1ENR |= (1<<21);
			// disable DMA1 
			DMA1_Stream5->CR &= ~(1<<0);
			while(DMA1_Stream5->CR & 1);
			// clear interrupt flags
			DMA1->HIFCR = (0x3F<<6);
			// set the peripheral register address
			DMA1_Stream5->PAR = (uint32_t)&USART2->DR;
			// set the memory adress 
			DMA1_Stream5->M0AR = (uint32_t)rxBuffer;
			// configure the total number of data transfer
			DMA1_Stream5->NDTR = RX_BUFFER_SIZE;
			
			/*   CR Configuration */
			DMA1_Stream5->CR = 0;
			// select channel 4 on stream 5
			DMA1_Stream5->CR |= (4<<25);
			// low priority, pep to mem, circular mode, memory incement mode, 8 bit pep-m
			DMA1_Stream5->CR |= (1<<10)|(1<<8); 
			// active DMA
			DMA1_Stream5->CR |= (1<<0);
			// enable USART1 DMAR bit
			USART2->CR3 |= (1<<6);        
}

void USART_DMA_TX_Init(void)
{
		 // enable clock for DMA1
		 RCC->AHB1ENR |= (1<<21);
		 // disable DMA
		 DMA1_Stream6->CR &= ~(1<<0);
		 while (DMA1_Stream6->CR & (1<<0));
		 // clear flags
		 DMA1->HIFCR = (0x3F<<16);
		 // set peripheral register address
		 DMA1_Stream6->PAR = (uint32_t)&USART2->DR;
		 
		 DMA1_Stream6->CR = 0;
		 //select channel 4 on stream 6 
		 DMA1_Stream6->CR |= (4<<25);
	   // low priority, mem to pep, non-circular mode, memory incement mode, 8 bit pep-m, full and error interrupts
		 DMA1_Stream6->CR |= (1<<10)|(1<<6)|(1<<4)|(1<<2);
		 // NVIC 
		 NVIC_EnableIRQ(DMA1_Stream6_IRQn);
}

static bool USART_DMA_Receive()
{
	uint8_t static old_pos = 0;
	uint8_t new_pos = RX_BUFFER_SIZE - DMA1_Stream5->NDTR;	
	uint8_t length;
	
	if (new_pos == old_pos)
		return false;
	
	else if (new_pos > old_pos)
	{
		length = new_pos - old_pos;
		if (!bufferPushArray(pRxBuff, (rxBuffer + old_pos), length))
		{
			return false;
		}
	}
	
	else // RX_DMA_BUFFER has wrapped around
	{
		length = RX_BUFFER_SIZE - old_pos + new_pos;
		if (length > (CBUFFER_SIZE - pRxBuff->count))
			return false;
		
			if (!bufferPushArray(pRxBuff, (rxBuffer + old_pos), RX_BUFFER_SIZE - old_pos))
				return false;
			if (new_pos > 0)
			{
			if (!bufferPushArray(pRxBuff, rxBuffer, new_pos))
				return false;
			}
	}
	old_pos = new_pos;
	return true;
}

bool USART_DMA_Transmit(const uint8_t *pBuff, uint8_t length)
{
	if (usart_tx_busy)
		return false;
	// disable USART DMA TX request (bit DMAT)
	USART2->CR3 &= ~(1<<7);
	// disable DMA 
	DMA1_Stream6->CR &= ~(1<<0);
	while (DMA1_Stream6->CR & (1<<0));
	// set memory address and NDTR
	DMA1_Stream6->M0AR = (uint32_t)pBuff;
	DMA1_Stream6->NDTR = length;
	// clear flags
	DMA1->HIFCR = (0x3F<<16);
	usart_tx_busy = 1;
	// enable DMA
	DMA1_Stream6->CR |= (1<<0);
	// enable USART DMA TX request
	USART2->CR3 |= (1<<7);
	return true;
}

bool USART_DMA_TX_IsBusy()
{
	return usart_tx_busy;
}


/* Interrupt handlers */

// IDLE flag is clear by a read to SR follow by a read to DR
void USART2_IRQHandler()
{
	if (USART2->SR & (1<<4))  // IDLE
	{
		volatile uint32_t dr = USART2->DR;
    (void)dr;
		USART_DMA_Receive();
//		USART_DMA_Transmit(&pRxBuff->buffer[pRxBuff->tail],pRxBuff->count);
	}
}


void DMA1_Stream6_IRQHandler()
{
	uint32_t status = DMA1->HISR;
	if (status & (1<<19))  // transfer error 
	{
		DMA1->HIFCR = (1<<19);
		// disable USART2 TX DMA and DMA1 stream 6
		USART2->CR3 &= ~(1<<7);
		DMA1_Stream6->CR &= ~(1<<0);
		usart_tx_busy = false;
	}
	
	if (status & (1<<21)) // transfer full
	{
		DMA1->HIFCR = (1<<21);
		// disable USART1 TX DMA and DMA2 stream 7
		USART2->CR3 &= ~(1<<7);
		DMA1_Stream6->CR &= ~(1<<0);
		usart_tx_busy = false;
	}
}
#endif

