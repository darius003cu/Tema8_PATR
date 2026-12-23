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

//=======================================================================//
// CONSTANTE
//=======================================================================//

#define BTN0				0x01
#define BTN1				0x02
#define BTN2				0x04
#define BTN3				0x08
#define LUNGIME_COADA 		8
#define LATIME_MAX_COADA 	sizeof(uint8_t)

//=======================================================================//
// VARIABILE
//=======================================================================//

static EventGroupHandle_t 	btnGroup;
static TaskHandle_t			xProc1;
static QueueHandle_t xQueue = NULL;

//=======================================================================//
// PROTOTIPURI DE FUNCTII
//=======================================================================//

void init_perif(void); // initializare periferice

/*-----------------------------------------------------------*/

XGpio led, btn, sw;

static void prvProces1( void *pvParameters);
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
			tskIDLE_PRIORITY,
			&xProc1 );

	xPortInstallInterruptHandler(XPAR_AXI_INTC_0_AXI_GPIO_2_IP2INTC_IRPT_INTR, btnInterrupt, &btn);
	vPortEnableInterrupt( XPAR_AXI_INTC_0_AXI_GPIO_2_IP2INTC_IRPT_INTR );
	XGpio_InterruptGlobalEnable(&btn);
	XGpio_InterruptEnable(&btn, XGPIO_IR_CH1_MASK);
	vTaskStartScheduler();
	for( ;; );
}

static void prvProces1( void *pvParameters)
{
	extern XGpio btn;
	EventBits_t evenimente;

	XGpio_InterruptClear( &btn, XGPIO_IR_CH1_MASK );
	XGpio_InterruptEnable(&btn, XGPIO_IR_CH1_MASK);


	for( ;; )
	{
		XGpio_DiscreteRead(&btn, 1);
		evenimente = xEventGroupGetBits( btnGroup );

	}
}

void btnInterrupt( void *CallbackRef )
{
	XGpio *pBtn = ( XGpio * ) CallbackRef;   /* same as &btn */


	XGpio_InterruptDisable(pBtn, XGPIO_IR_CH1_MASK);

	XGpio_InterruptClear( pBtn, XGPIO_IR_CH1_MASK );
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

