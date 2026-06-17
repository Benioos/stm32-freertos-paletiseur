/*
 * main.c
 *
 *  Created on: Oct 4, 2025
 *      Author: benja
 */


#include "stm32f0xx.h"
#include "bsp.h"
#include "main.h"

#define tailletab 4
#define SENSOR_TABLE_SIZE 2

static void SystemClock_Config (void);
// FreeRTOS tasks
void vTask1 	(void *pvParameters);
void vTask2 	(void *pvParameters);
void Task_Pub 	(void *pvParameters);

/*
* Kernel objects
*/
xQueueHandle xSubscribeQueue;
xSemaphoreHandle xSem1;
xSemaphoreHandle xSem2;

// Message d'abonnement
typedef struct
{
	uint8_t sem_id;				// Semaphore ID to use for publication
	uint8_t sensor_id;			// Awaited sensor ID
	uint8_t sensor_state;		// Awaited sensor State
}subscribe_message_t;

uint8_t sensor[SENSOR_TABLE_SIZE]={0};

// Main function
int main()
{
	// Configure System Clock
	SystemClock_Config();

	// Initialize LED pin
	BSP_LED_Init();

	// Initialize Debug Console
	BSP_Console_Init();

	// Initialize the user Push-Button
	BSP_PB_Init();

	// Initialize NVIC
	//BSP_NVIC_Init();
	my_printf("\r\n\nConsole ready!\r\n");

	// Start Trace Recording
	xTraceEnable(TRC_START);

	// Create Semaphore object (this is not a 'give')
	xSem1 = xSemaphoreCreateBinary();
	xSem2 = xSemaphoreCreateBinary();

	// Give a nice name to the Queue in the trace recorder
	vTraceSetQueueName(xSubscribeQueue, "Subscribe Queue");

    // Create Queue to hold console messages
	xSubscribeQueue = xQueueCreate(3, sizeof(subscribe_message_t));

	// Create Tasks
	xTaskCreate(vTask2, "Task_2", 256, NULL,3, NULL);
	xTaskCreate(vTask1, "Task_1", 256, NULL, 2, NULL);
	xTaskCreate(Task_Pub, "Task_Pub", 256, NULL, 1, NULL);
	// Start the Scheduler
	vTaskStartScheduler();

	while(1)
	{
		// The program should never be here...
	}
}

/*
 * 	Clock configuration for the Nucleo STM32F072RB board
 * 	HSE input Bypass Mode 			-> 8MHz
 * 	SYSCLK, AHB, APB1 			-> 48MHz
 *  	PA8 as MCO with /16 prescaler 		-> 3MHz
 */

static void SystemClock_Config()
{
	uint32_t	HSE_Status;
	uint32_t	PLL_Status;
	uint32_t	SW_Status;
	uint32_t	timeout = 0;
	timeout = 1000000;
	// Start HSE in Bypass Mode
	RCC->CR |= RCC_CR_HSEBYP;
	RCC->CR |= RCC_CR_HSEON;
	// Wait until HSE is ready
	do
	{
		HSE_Status = RCC->CR & RCC_CR_HSERDY_Msk;
		timeout--;
	} while ((HSE_Status == 0) && (timeout > 0));
	// Select HSE as PLL input source
	RCC->CFGR &= ~RCC_CFGR_PLLSRC_Msk;
	RCC->CFGR |= (0x02 <<RCC_CFGR_PLLSRC_Pos);
	// Set PLL PREDIV to /1
	RCC->CFGR2 = 0x00000000;
	// Set PLL MUL to x6
	RCC->CFGR &= ~RCC_CFGR_PLLMUL_Msk;
	RCC->CFGR |= (0x04 <<RCC_CFGR_PLLMUL_Pos);
	// Enable the main PLL
	RCC-> CR |= RCC_CR_PLLON;
	// Wait until PLL is ready
	do
	{
		PLL_Status = RCC->CR & RCC_CR_PLLRDY_Msk;
		timeout--;
	} while ((PLL_Status == 0) && (timeout > 0));
        // Set AHB prescaler to /1
	RCC->CFGR &= ~RCC_CFGR_HPRE_Msk;
	RCC->CFGR |= RCC_CFGR_HPRE_DIV1;
	//Set APB1 prescaler to /1
	RCC->CFGR &= ~RCC_CFGR_PPRE_Msk;
	RCC->CFGR |= RCC_CFGR_PPRE_DIV1;
	// Enable FLASH Prefetch Buffer and set Flash Latency
	FLASH->ACR = FLASH_ACR_PRFTBE | FLASH_ACR_LATENCY;
	/* --- Until this point, MCU was still clocked by HSI at 8MHz ---*/
	/* --- Switching to PLL at 48MHz Now!  Fasten your seat belt! ---*/
	// Select the main PLL as system clock source
	RCC->CFGR &= ~RCC_CFGR_SW;
	RCC->CFGR |= RCC_CFGR_SW_PLL;
	// Wait until PLL becomes main switch input
	do
	{
		SW_Status = (RCC->CFGR & RCC_CFGR_SWS_Msk);
		timeout--;
	} while ((SW_Status != RCC_CFGR_SWS_PLL) && (timeout > 0));
	/* --- Here we go! ---*/
	/*--- Use PA8 as MCO output at 48/16 = 3MHz ---*/
	// Set MCO source as SYSCLK (48MHz)
	RCC->CFGR &= ~RCC_CFGR_MCO_Msk;
	RCC->CFGR |=  RCC_CFGR_MCOSEL_SYSCLK;
	// Set MCO prescaler to /16 -> 3MHz
	RCC->CFGR &= ~RCC_CFGR_MCOPRE_Msk;
	RCC->CFGR |=  RCC_CFGR_MCOPRE_DIV16;
	// Enable GPIOA clock
	RCC->AHBENR |= RCC_AHBENR_GPIOAEN;
	// Configure PA8 as Alternate function
	GPIOA->MODER &= ~GPIO_MODER_MODER8_Msk;
	GPIOA->MODER |= (0x02 <<GPIO_MODER_MODER8_Pos);
	// Set to AF0 (MCO output)
	GPIOA->AFR[1] &= ~(0x0000000F);
	GPIOA->AFR[1] |=  (0x00000000);
	// Update SystemCoreClock global variable
	SystemCoreClockUpdate();
}

/*
 *	Task1 ongoing_activity_ms
 */
void vTask1 (void *pvParameters)
{
	subscribe_message_t subscribe_message;
	uint8_t etat =0;
	while(1)
	{
		switch(etat)
		{
	    	case 0:
	    		subscribe_message.sem_id=1;
	    		subscribe_message.sensor_id=1;
	    		subscribe_message.sensor_state=1;
	    		xQueueSendToBack(xSubscribeQueue, &subscribe_message, 0);
	    		etat =1;
	    	case 1:
	    		xSemaphoreTake(xSem1, portMAX_DELAY);
	    		etat =2;
	    		break;
			case 2:
				if(sensor[0]==1)
				{
					etat =3;
				}
				break;

			case 3:
				BSP_LED_On();
				delay_ms(100);
				BSP_LED_Off();
				etat =4;
		        break;
			case 4:
	    		subscribe_message.sem_id=1;
	    		subscribe_message.sensor_id=1;
	    		subscribe_message.sensor_state=0;
	    		xQueueSendToBack(xSubscribeQueue, &subscribe_message, 0);
	    		etat = 5;
				break;
	    	case 5:
	    		xSemaphoreTake(xSem1, portMAX_DELAY);
	    		etat =6;
	    		break;
		    case 6:
				if(sensor[0]==0)
				{
					etat =7;
				}
		        break;
		    case 7:
		    	BSP_LED_On();
		    	delay_ms(100);
		    	BSP_LED_Off();
		    	delay_ms(200);
		    	BSP_LED_On();
		    	delay_ms(100);
		    	BSP_LED_Off();
		    	etat =0;
		    	break;

		    default:
		    	my_printf("Probleme : pas censé etre la");
		        break;
		}

	}
}

/*
 *	Task_2
 */
void vTask2 (void *pvParameters)
{
	subscribe_message_t subscribe_message;
	uint8_t etat =0;
	while(1)
	{
		switch(etat)
		{
	    	case 0:
	    		subscribe_message.sem_id=2;
	    		subscribe_message.sensor_id=2;
	    		subscribe_message.sensor_state=1;
	    		xQueueSendToBack(xSubscribeQueue, &subscribe_message, 0);
	    		etat =1;
	    	case 1:
	    		xSemaphoreTake(xSem2, portMAX_DELAY);
	    		etat =2;
	    		break;
			case 2:
				if(sensor[1]==1)
				{
					etat =3;
				}
				break;

			case 3:
				BSP_LED_On();
				delay_ms(100);
				BSP_LED_Off();
				etat =4;
		        break;
			case 4:
	    		subscribe_message.sem_id=2;
	    		subscribe_message.sensor_id=2;
	    		subscribe_message.sensor_state=0;
	    		xQueueSendToBack(xSubscribeQueue, &subscribe_message, 0);
	    		etat = 5;
				break;
	    	case 5:
	    		xSemaphoreTake(xSem2, portMAX_DELAY);
	    		etat =6;
	    		break;
		    case 6:
				if(sensor[1]==0)
				{
					etat =7;
				}
		        break;
		    case 7:
		    	BSP_LED_On();
		    	delay_ms(500);
		    	BSP_LED_Off();
		    	delay_ms(250);
		    	BSP_LED_On();
		    	delay_ms(500);
		    	BSP_LED_Off();
		    	etat =0;
		    	break;

		    default:
		    	my_printf("Probleme : pas censé etre la");
		        break;
		}

	}
}
/*
 *	Task_Pub
 */
void Task_Pub (void *pvParameters)
{
	subscribe_message_t subscribe_message;
	portTickType	xLastWakeTime;
	xLastWakeTime = xTaskGetTickCount();
	subscribe_message_t Subscription_Table[tailletab]={0};


	//Variables :
	uint8_t index =0;
	uint8_t duplicata=0;
	uint16_t rx_byte=0;
	while(1)
	{
		if (xQueueReceive(xSubscribeQueue, &subscribe_message, 0))
		{
			my_printf("\r\n Subscribing : SemID= %d SensID=%d State=%d \r\n", subscribe_message.sem_id, subscribe_message.sensor_id, subscribe_message.sensor_state);

			duplicata =0;
			// Cherche duplicata :
			for (uint8_t i = 0; i < tailletab; i++)
			{
				if (Subscription_Table[i].sem_id == subscribe_message.sem_id && Subscription_Table[i].sensor_id   == subscribe_message.sensor_id &&  Subscription_Table[i].sensor_state == subscribe_message.sensor_state)
				{
					duplicata = 1;
				}
			}
			// Affiche la solution correspondante :
			if(duplicata == 0)
			{
				if(index > tailletab-1)
				{
					index =0;
				}
				Subscription_Table[index]=subscribe_message;
				my_printf("Adding subscription in slot [%d]", index);
				for (uint8_t i = 0; i < tailletab; i++)
				{
				my_printf("\n\r [%d] %d %d %d\n\r", i, Subscription_Table[i].sem_id, Subscription_Table[i].sensor_id, Subscription_Table[i].sensor_state);
				}
				index = index+1;
				if(index >tailletab-1)
				{
					index=0;
				}

			}else{
				my_printf("Subscription already exists\r\n");
				for (uint8_t i = 0; i < tailletab; i++)
				{
				my_printf("\n\r [%d] %d %d %d\n\r", i, Subscription_Table[i].sem_id, Subscription_Table[i].sensor_id, Subscription_Table[i].sensor_state);
				}
			}
		}else{
			my_printf(".");
		};

		// If there is something in USART RDR register
		if ( (USART2->ISR & USART_ISR_RXNE) == USART_ISR_RXNE )
		{
			// Read and report the content of RDR
			rx_byte = USART2->RDR;
			uint8_t slot_delete=SENSOR_TABLE_SIZE+1;
			if(rx_byte == 'a')
			{
				sensor[0]=0;
				my_printf("\n\r Sensors State = [ %d %d ]\n\r", sensor[0], sensor[1]);
				for (uint8_t i = 0; i < tailletab; i++)
				{
					if (Subscription_Table[i].sem_id == 1 && Subscription_Table[i].sensor_id   == 1 &&  Subscription_Table[i].sensor_state == 0)
					{
						slot_delete=i;
						xSemaphoreGive(xSem1);
						my_printf("Giving Semaphore #1\r\n");
					}
				}
				if(slot_delete<SENSOR_TABLE_SIZE)
				{
					Subscription_Table[slot_delete].sem_id = 0;
					Subscription_Table[slot_delete].sensor_id =0;
					Subscription_Table[slot_delete].sensor_state =0;
					my_printf("Delete subscription at slot [%d] ",slot_delete);
					index = index-slot_delete;
					if(index > tailletab-1)
					{
						index =0;
					}
				}
			}
			if (rx_byte == 'b')
			{
				sensor[0]=1;
				my_printf("\n\r Sensors State = [ %d %d ]\n\r", sensor[0], sensor[1]);
				for (uint8_t i = 0; i < tailletab; i++)
				{
					if (Subscription_Table[i].sem_id == 1 && Subscription_Table[i].sensor_id   == 1 &&  Subscription_Table[i].sensor_state == 1)
					{
						slot_delete=i;
						xSemaphoreGive(xSem1);
						my_printf("Giving Semaphore #1\r\n");
					}
				}
				if(slot_delete<SENSOR_TABLE_SIZE)
				{
					Subscription_Table[slot_delete].sem_id = 0;
					Subscription_Table[slot_delete].sensor_id =0;
					Subscription_Table[slot_delete].sensor_state =0;
					my_printf("Delete subscription at slot [%d] ",slot_delete);
					index = index-slot_delete;
					if(index > tailletab-1)
					{
						index =0;
					}
				}
			}
			if(rx_byte == 'c')
			{
				sensor[1]=0;
				my_printf("\n\r Sensors State = [ %d %d ]\n\r", sensor[0], sensor[1]);
				for (uint8_t i = 0; i < tailletab; i++)
				{
					if (Subscription_Table[i].sem_id == 2 && Subscription_Table[i].sensor_id   == 2 &&  Subscription_Table[i].sensor_state == 0)
					{
						slot_delete=i;
						xSemaphoreGive(xSem2);
						my_printf("Giving Semaphore #2\r\n");
					}
				}
				if(slot_delete<SENSOR_TABLE_SIZE)
				{
					Subscription_Table[slot_delete].sem_id = 0;
					Subscription_Table[slot_delete].sensor_id =0;
					Subscription_Table[slot_delete].sensor_state =0;
					my_printf("Delete subscription at slot [%d] ",slot_delete);
					index = index-slot_delete;
					if(index > tailletab-1)
					{
						index =0;
					}
				}
			}
			if (rx_byte == 'd')
			{
				sensor[1]=1;
				my_printf("\n\r Sensors State = [ %d %d ]\n\r", sensor[0], sensor[1]);
				for (uint8_t i = 0; i < tailletab; i++)
				{
					if (Subscription_Table[i].sem_id == 2 && Subscription_Table[i].sensor_id   == 2 &&  Subscription_Table[i].sensor_state == 1)
					{
						slot_delete=i;
						xSemaphoreGive(xSem2);
						my_printf("Giving Semaphore #2\r\n");
					}
				}
				if(slot_delete<SENSOR_TABLE_SIZE)
				{
					Subscription_Table[slot_delete].sem_id = 0;
					Subscription_Table[slot_delete].sensor_id =0;
					Subscription_Table[slot_delete].sensor_state =0;
					my_printf("Delete subscription at slot [%d] ",slot_delete);
					index = index-slot_delete;
					if(index > tailletab-1)
					{
						index =0;
					}
				}
			}




		}

		vTaskDelayUntil (&xLastWakeTime, (200/portTICK_RATE_MS));
	}
}



