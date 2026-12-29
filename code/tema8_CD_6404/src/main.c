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
#include "xuartlite.h"
/* Custom includes. */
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
static TaskHandle_t			xProc3;
static TaskHandle_t			xProc4;
static QueueHandle_t xQueue = NULL;
volatile uint8_t dutyCycle[4] = {0, 0, 0, 0};
volatile int8_t selectedConn;

//=======================================================================//
// PROTOTIPURI DE FUNCTII
//=======================================================================//

static void prvProces1( void *pvParameters);
static void prvProces2( void *pvParameters);
static void prvProces3( void *pvParameters);
static void prvProces4( void *pvParameters);



/*-----------------------------------------------------------*/

XGpio led, btn, sw;
XUartLite uart;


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
			tskIDLE_PRIORITY + 4,
			&xProc1 );

	xTaskCreate( prvProces2,
			( const char * ) "DC_Proces2",
			configMINIMAL_STACK_SIZE,
			NULL,
			tskIDLE_PRIORITY + 3,
			&xProc2 );

	xTaskCreate( prvProces3,
			( const char * ) "DC_Proces3",
			configMINIMAL_STACK_SIZE,
			NULL,
			tskIDLE_PRIORITY + 2,
			&xProc3 );

	xTaskCreate( prvProces4,
			( const char * ) "DC_Proces4",
			configMINIMAL_STACK_SIZE,
			NULL,
			tskIDLE_PRIORITY + 1,
			&xProc4 );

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
			switch(codeReceiver)
			{
			case CMD_SEL_DEC:
				selectedConn--;
				if(selectedConn < 0) selectedConn = 3;
				break;
			case CMD_SEL_INC:
				selectedConn++;
				if(selectedConn > 3) selectedConn = 0;
				break;
			case CMD_DUTY_DEC:
				if(dutyCycle[selectedConn] >= DUTY_STEP)
				{
					dutyCycle[selectedConn] -= DUTY_STEP;
				}
				else
				{
					dutyCycle[selectedConn] = DUTY_MIN;
				}
				break;
			case CMD_DUTY_INC:
				if(dutyCycle[selectedConn] + DUTY_STEP <= DUTY_MAX)
				{
					dutyCycle[selectedConn] += DUTY_STEP;
				}
				else
				{
					dutyCycle[selectedConn] = DUTY_MAX;
				}
				break;
			}
			xil_printf("Servo %d: %d%%\r\n", selectedConn, dutyCycle[selectedConn]);
		}

	}
}

static void prvProces3( void *pvParameters){
	extern XGpio led;
	TickType_t xLastWakeTime;
	xLastWakeTime = xTaskGetTickCount();
	u32 pattern;
	u32 lastPattern = 0xFFFFFFFF;
	s8 selectedConn_local;
	u8 dutyCycle_local, N;

	for( ;; )
	{
		vTaskDelayUntil( &xLastWakeTime, pdMS_TO_TICKS(50) );
		selectedConn_local = selectedConn;
		dutyCycle_local = dutyCycle[selectedConn_local];
		N = dutyCycle_local / DUTY_STEP;
		if(N > 16) N = 16;
		pattern = (1UL << N) - 1;
		XGpio_DiscreteWrite(&led, 1, pattern);
		if(pattern != lastPattern)
		{
			xil_printf("Bar: conector %d, nivel %d, LED 0x%x\r\n", selectedConn_local, N, pattern);
			lastPattern = pattern;
		}
	}
}

static void prvProces4( void *pvParameters )
{
    u8 count;
    u8 cmd;
    s8 selectedConn_local;
    int i;

    for( ;; )
    {
        vTaskDelay( DELAY_10MS );

        count = XUartLite_Recv( &uart, &cmd, 1 );
        if( count > 0 )
        {
            switch( cmd )
            {
            case '?':
                xil_printf( "Lista comenzi:\r\n" );
                xil_printf( " ? - lista comenzi\r\n" );
                xil_printf( " p - factorii de umplere (conectorul selectat e marcat)\r\n" );
                break;

            case 'p':
                selectedConn_local = selectedConn;
                for( i = 0; i < 4; i++ )
                {
                    if( i == selectedConn_local )
                    {
                        xil_printf( "Conector %d: %d (selectat)\r\n", i, dutyCycle[i] );
                    }
                    else
                    {
                        xil_printf( "Conector %d: %d\r\n", i, dutyCycle[i] );
                    }
                }
                break;

            case '\r':
            case '\n':
                break;                      /* ignore Enter */

            default:
                xil_printf( "Comanda necunoscuta.\r\n" );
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
	int uartCheck;

	// Initializare sw
	XGpio_Initialize(&sw, XPAR_AXI_GPIO_0_DEVICE_ID);
	XGpio_SetDataDirection(&sw, 1, 0xFFFF);

	// Initializare led
	XGpio_Initialize(&led, XPAR_AXI_GPIO_1_DEVICE_ID);
	XGpio_SetDataDirection(&led, 1, 0x0000);

	// Initializare butoane
	XGpio_Initialize(&btn, XPAR_AXI_GPIO_2_DEVICE_ID);
	XGpio_SetDataDirection(&btn, 1, 0xFFFF);

	uartCheck = XUartLite_Initialize(&uart, XPAR_UARTLITE_0_DEVICE_ID);
	if(uartCheck != XST_SUCCESS) xil_printf("Uart neinitializat.\r\n");
}

