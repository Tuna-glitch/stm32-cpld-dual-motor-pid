	#include "stm32f4xx.h"
	#include "fsmc.h"

	#define FSMC_BCR1    (*(volatile uint32_t *)0xA0000000U)
	#define FSMC_BTR1    (*(volatile uint32_t *)0xA0000004U)
	#define FSMC_BCR2    (*(volatile uint32_t *)0xA0000008U)
	#define FSMC_BTR2    (*(volatile uint32_t *)0xA000000CU)
	#define FSMC_BCR3    (*(volatile uint32_t *)0xA0000010U)
	#define FSMC_BTR3    (*(volatile uint32_t *)0xA0000014U)
	#define FSMC_BCR4    (*(volatile uint32_t *)0xA0000018U)
	#define FSMC_BTR4    (*(volatile uint32_t *)0xA000001CU)

	static void GPIO_AF12_Config(GPIO_TypeDef *GPIOx, uint8_t pin)
	{
			// ALT mode
			GPIOx->MODER &= ~(3U << (pin * 2U));
			GPIOx->MODER |=  (2U << (pin * 2U));
			
			// super ultra speed
			GPIOx->OSPEEDR &= ~(3U << (pin * 2U));
			GPIOx->OSPEEDR |=  (3U << (pin * 2U));
			
			// no pull up/down
			GPIOx->PUPDR &= ~(3U << (pin * 2U));

			// ALT12 for FSMC
			if(pin<8)
			{
					GPIOx->AFR[0] &= ~(0xFU<<(pin*4U));
					GPIOx->AFR[0] |=  (12U<<(pin*4U));
			}
			else
			{
					GPIOx->AFR[1] &= ~(0xFU<<((pin-8U)*4U));
					GPIOx->AFR[1] |=  (12U<<((pin-8U)*4U));
			}
	}

	static void FSMC_GPIO_Init(void)
	{
			/// enable clock B, D, E, G
			RCC->AHB1ENR |= (1<<6U)|(1<<4U)|(1<<3U)|(1<<1U);


			// AD0-AD3
			GPIO_AF12_Config(GPIOD, 14); // AD0
			GPIO_AF12_Config(GPIOD, 15); // AD1
			GPIO_AF12_Config(GPIOD, 0);  // AD2
			GPIO_AF12_Config(GPIOD, 1);  // AD3

			// AD4-AD12
			GPIO_AF12_Config(GPIOE, 7);  // AD4
			GPIO_AF12_Config(GPIOE, 8);  // AD5
			GPIO_AF12_Config(GPIOE, 9);  // AD6
			GPIO_AF12_Config(GPIOE, 10); // AD7
			GPIO_AF12_Config(GPIOE, 11); // AD8
			GPIO_AF12_Config(GPIOE, 12); // AD9
			GPIO_AF12_Config(GPIOE, 13); // AD10
			GPIO_AF12_Config(GPIOE, 14); // AD11
			GPIO_AF12_Config(GPIOE, 15); // AD12

			// AD13-AD15
			GPIO_AF12_Config(GPIOD, 8);  // AD13
			GPIO_AF12_Config(GPIOD, 9);  // AD14
			GPIO_AF12_Config(GPIOD, 10); // AD15
			
			//Control signals
			GPIO_AF12_Config(GPIOD, 7);  // NE1
			GPIO_AF12_Config(GPIOD, 4);  // NOE
			GPIO_AF12_Config(GPIOD, 5);  // NWE
			GPIO_AF12_Config(GPIOB, 7);  // NADV
	}


	void FSMC_Init(void)
	{
		// enable clock for fsmc
		RCC->AHB3ENR |= (1U<<0U);
		
		FSMC_GPIO_Init();
		
		// disable Bank1
		FSMC_BCR1 &= ~(1U<<0U);
		
		// timing configuration, HCLK = 168M
		// ADDSET = 3, ADDHLD = 1, DATAST = 15;
		FSMC_BTR1 = 0;
		FSMC_BTR1 |= (3U<<0U)|(1U<<4U)|(15U<<8U); 
		
		// control configuration
		// Multiplexed, NOR flash, 16 bits on data bus, NOR flash enable, write enable
		FSMC_BCR1 = 0;
		FSMC_BCR1 |= (1U<<12U)|(1U<<6U)|(1U<<4U)|(2U<<2U)|(1U<<1U);
		
	// enable Bank1
	FSMC_BCR1 |= (1U<<0U);
}
