/*
    Copyright (C) 2017 Amazon.com, Inc. or its affiliates.  All Rights Reserved.
    Copyright (c) 2012 - 2020 Xilinx, Inc. All Rights Reserved.
	SPDX-License-Identifier: MIT


    http://www.FreeRTOS.org
    http://aws.amazon.com/freertos


    1 tab == 4 spaces!
 */

/* FreeRTOS includes. */
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "timers.h"
#include "event_groups.h"
/* Xilinx includes. */
#include "xil_printf.h"
#include "xparameters.h"
#include "xgpio.h"
#include "P8_DC.h"

//=======================================================================//
// CONSTANTE
//=======================================================================//

#define TIMER_ID	1
#define DELAY_20_SECONDS	20000UL
#define DELAY_1_SECOND		1000UL
#define DELAY_10MS	10UL
#define TIMER_CHECK_THRESHOLD	9999
#define LUNGIME_COADA 		8
#define LATIME_MAX_COADA 	sizeof(uint8_t)

//=======================================================================//
// VARIABILE
//=======================================================================//

static EventGroupHandle_t 	btnGroup;
static TaskHandle_t			xProc1;
static TaskHandle_t			xProc2;
static QueueHandle_t xQueue = NULL;
volatile uint8_t dutyCycle[4];
volatile uint8_t selectedCmd;


//=======================================================================//
// PROTOTIPURI DE FUNCTII
//=======================================================================//

void init_perif(void); // initializare periferice

/*-----------------------------------------------------------*/

XGpio led, btn, sw;

static void prvProces1( void *pvParameters);
static void prvProces2( void *pvParameters);
void btnInterrupt( void *CallbackRef );

int main( void )
{

	init_perif();
	xQueue = xQueueCreate( LUNGIME_COADA, LATIME_MAX_COADA );
	btnGroup = xEventGroupCreate();

	if( btnGroup == NULL )
	{
		xil_printf( "Grupul de evenimente pentru butoane NU a fost creat.\r\n" );
	}
	else
	{
		xil_printf( "Grupul de evenimente pentru butoane a fost creat.\r\n" );
	}

	xTaskCreate( prvProces1,
			( const char * ) "DC_Proces1",
			configMINIMAL_STACK_SIZE,
			NULL,
			tskIDLE_PRIORITY + 2,
			&xProc1 );

	xTaskCreate( prvProces2,
			( const char * ) "DC_Proces2",
			configMINIMAL_STACK_SIZE,
			NULL,
			tskIDLE_PRIORITY + 1,
			&xProc2 );

	xPortInstallInterruptHandler(XPAR_AXI_INTC_0_AXI_GPIO_2_IP2INTC_IRPT_INTR, btnInterrupt, &btn);
	vPortEnableInterrupt( XPAR_AXI_INTC_0_AXI_GPIO_2_IP2INTC_IRPT_INTR );
	XGpio_InterruptGlobalEnable(&btn);
	vTaskStartScheduler();
	for( ;; );
}

static void prvProces1( void *pvParameters)
{
	extern XGpio btn;
	uint8_t prevBtn;
	uint8_t now, rising, code;
	int i;

	prevBtn = XGpio_DiscreteRead(&btn, 1) & 0x0F;
	XGpio_InterruptClear(&btn, XGPIO_IR_CH1_MASK);
	XGpio_InterruptEnable(&btn, XGPIO_IR_CH1_MASK);

	for( ;; )
	{
		xEventGroupWaitBits( btnGroup, EV_BTN, pdTRUE, pdFALSE, portMAX_DELAY );
		vTaskDelay(DELAY_10MS);

		now = XGpio_DiscreteRead(&btn, 1) & 0x0F;
		rising = now & (~prevBtn);
		for(i = 0; i < 4; i++)
		{
			if(rising & (1 << i))
			{
				code = i;
				xQueueSend(xQueue, &code, 0);
			}
		}
		prevBtn = now;
		XGpio_InterruptClear( &btn, XGPIO_IR_CH1_MASK );
		XGpio_InterruptEnable(&btn, XGPIO_IR_CH1_MASK);
	}
}

static void prvProces2( void *pvParameters){
	uint8_t codeReceiver;
	for( ;; )
	{
		if(xQueueReceive(xQueue, &codeReceiver, portMAX_DELAY) == pdPASS)
		{
			xil_printf("Cod primit: %d\r\n", codeReceiver);
			switch(codeReceiver)
			{
			case CMD_SEL_DEC:
				xil_printf("Decrementare selectie\r\n");
				selectedCmd--;
				break;
			case CMD_SEL_INC:
				xil_printf("Incrementare selectie\r\n");
				selectedCmd++;
				break;
			case CMD_DUTY_DEC:
				xil_printf("Decrementare factor de umplere\r\n");
				if(dutyCycle[codeReceiver] <= 0)
				{
					dutyCycle[codeReceiver] = 0;
				}
				else if(dutyCycle[codeReceiver] >= 100)
				{
					dutyCycle[codeReceiver] = 100;
				}
				else
				{
					dutyCycle[codeReceiver] -= 10;
				}
				break;
			case CMD_DUTY_INC:
				xil_printf("Incrementare factor de umplere\r\n");
				if(dutyCycle[codeReceiver] <= 0)
				{
					dutyCycle[codeReceiver] = 0;
				}
				else if(dutyCycle[codeReceiver] >= 100)
				{
					dutyCycle[codeReceiver] = 100;
				}
				else
				{
					dutyCycle[codeReceiver] += 10;
				}
				break;
			}
		}

	}
}

void btnInterrupt( void *CallbackRef )
{
	BaseType_t flag = pdFALSE;
	XGpio *pBtn = ( XGpio * ) CallbackRef;
	XGpio_InterruptDisable(pBtn, XGPIO_IR_CH1_MASK);
	XGpio_InterruptClear( pBtn, XGPIO_IR_CH1_MASK );
	xEventGroupSetBitsFromISR( btnGroup, EV_BTN, &flag );
	portYIELD_FROM_ISR( flag );
}

void init_perif()
{
	extern XGpio led, btn, sw;

	// Initializare sw
	XGpio_Initialize(&sw, XPAR_AXI_GPIO_0_DEVICE_ID);
	XGpio_SetDataDirection(&sw, 1, 0xFFFF);

	// Initializare led
	XGpio_Initialize(&led, XPAR_AXI_GPIO_1_DEVICE_ID);
	XGpio_SetDataDirection(&led, 1, 0x0000);

	// Initializare butoane
	XGpio_Initialize(&btn, XPAR_AXI_GPIO_2_DEVICE_ID);
	XGpio_SetDataDirection(&btn, 1, 0xFFFF);
}

