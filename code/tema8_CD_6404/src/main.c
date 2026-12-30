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
#include "xtmrctr.h"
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
#define PWM_CLK_HZ        XPAR_AXI_TIMER_1_CLOCK_FREQ_HZ   /* 100 MHz */
#define PWM_PERIOD_CYC    ( PWM_CLK_HZ / 50U )             /* 20 ms = 2,000,000 */
#define PWM_MIN_HIGH_CYC  ( PWM_CLK_HZ / 1000U )           /* 1 ms  =   100,000 */
#define PWM_MAX_HIGH_CYC  ( PWM_CLK_HZ / 500U )            /* 2 ms  =   200,000 */
#define PWM_MAX_LEVEL     16U
#define TASK_STACK  ( 2 * configMINIMAL_STACK_SIZE )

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
volatile u32      ledPattern   = 0;              /* written by Process 3 */
volatile u32      lostPresses  = 0;              /* written by Process 1 */
XTmrCtr pwmTimer[4];     /* index = connector; timer 1 -> conn 0 ... timer 4 -> conn 3 */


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
			TASK_STACK,
			NULL,
			tskIDLE_PRIORITY + 3,
			&xProc2 );

	xTaskCreate( prvProces3,
			( const char * ) "DC_Proces3",
			TASK_STACK,
			NULL,
			tskIDLE_PRIORITY + 2,
			&xProc3 );

	xTaskCreate( prvProces4,
			( const char * ) "DC_Proces4",
			TASK_STACK,
			NULL,
			tskIDLE_PRIORITY + 1,
			&xProc4 );

	xPortInstallInterruptHandler(XPAR_AXI_INTC_0_AXI_GPIO_2_IP2INTC_IRPT_INTR, btnInterrupt, &btn);
	vPortEnableInterrupt( XPAR_AXI_INTC_0_AXI_GPIO_2_IP2INTC_IRPT_INTR );
	XGpio_InterruptGlobalEnable(&btn);
	vTaskStartScheduler();
	for( ;; );
}

static void prvProces1( void *pvParameters )
{
	uint8_t prevBtn, now, rising, code;
	int i;

	prevBtn = XGpio_DiscreteRead( &btn, 1 ) & 0x0F;
	XGpio_InterruptClear( &btn, XGPIO_IR_CH1_MASK );
	XGpio_InterruptEnable( &btn, XGPIO_IR_CH1_MASK );

	for( ;; )
	{
		xEventGroupWaitBits( btnGroup, EV_BTN, pdTRUE, pdFALSE, portMAX_DELAY );

		now    = XGpio_DiscreteRead( &btn, 1 ) & 0x0F;
		rising = now & ( ~prevBtn );
		for( i = 0; i < 4; i++ )
		{
			if( rising & ( 1 << i ) )
			{
				code = i;
				if( xQueueSend( xQueue, &code, 0 ) != pdPASS )
					lostPresses++;
			}
		}
		vTaskDelay( pdMS_TO_TICKS( 30 ) );
		prevBtn = now;
		XGpio_InterruptClear( &btn, XGPIO_IR_CH1_MASK );
		XGpio_InterruptEnable( &btn, XGPIO_IR_CH1_MASK );
	}
}

static void prvProces2( void *pvParameters )
{
	uint8_t codeReceiver;
	int8_t  sel;

	for( ;; )
	{
		if( xQueueReceive( xQueue, &codeReceiver, portMAX_DELAY ) == pdPASS )
		{
			switch( codeReceiver )
			{
			case CMD_SEL_DEC:
				sel = selectedConn - 1;
				if( sel < 0 ) sel = 3;
				selectedConn = sel;
				break;

			case CMD_SEL_INC:
				sel = selectedConn + 1;
				if( sel > 3 ) sel = 0;
				selectedConn = sel;
				break;

			case CMD_DUTY_DEC:
				sel = selectedConn;
				if( dutyCycle[sel] >= DUTY_STEP ) dutyCycle[sel] -= DUTY_STEP;
				else                              dutyCycle[sel] = DUTY_MIN;
				setPwm( sel, dutyCycle[sel] / DUTY_STEP );
				break;

			case CMD_DUTY_INC:
				sel = selectedConn;
				if( dutyCycle[sel] + DUTY_STEP <= DUTY_MAX ) dutyCycle[sel] += DUTY_STEP;
				else                                         dutyCycle[sel] = DUTY_MAX;
				setPwm( sel, dutyCycle[sel] / DUTY_STEP );
				break;

			default:
				break;
			}

			sel = selectedConn;
			xil_printf( "Servo %d: nivel %d/%d\r\n", sel, dutyCycle[sel] / DUTY_STEP, PWM_MAX_LEVEL );
		}
	}
}

static void prvProces3( void *pvParameters )
{
	TickType_t xLastWakeTime;
	u32 pattern;
	u32 lastPattern = 0xFFFFFFFF;
	s8  selectedConn_local;
	u8  dutyCycle_local, N;

	xLastWakeTime = xTaskGetTickCount();

	for( ;; )
	{
		vTaskDelayUntil( &xLastWakeTime, pdMS_TO_TICKS( 50 ) );

		selectedConn_local = selectedConn;
		dutyCycle_local    = dutyCycle[selectedConn_local];
		N = dutyCycle_local / DUTY_STEP;
		if( N > 16 ) N = 16;

		pattern    = ( 1UL << N ) - 1;
		ledPattern = pattern;
		XGpio_DiscreteWrite( &led, 1, pattern );

		if( pattern != lastPattern )
		{
			xil_printf( "Bar: conector %d, nivel %d, LED 0x%x\r\n", selectedConn_local, N, pattern );
			lastPattern = pattern;
		}
	}
}

static void printPwm( void )
{
	int i;
	s8 sel = selectedConn;

	for( i = 0; i < 4; i++ )
	{
		xil_printf( "Conector %d: nivel %d/%d%s\r\n", i, dutyCycle[i] / DUTY_STEP,
				PWM_MAX_LEVEL, ( i == sel ) ? " (selectat)" : "" );
	}
}

static void prvProces4( void *pvParameters )
{
	u8 count;
	u8 cmd;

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
				xil_printf( " b - starea butoanelor\r\n" );
				xil_printf( " p - nivelul PWM al celor 4 conectori\r\n" );
				xil_printf( " l - modelul LED-urilor\r\n" );
				xil_printf( " s - tot (b, p, l, apasari pierdute)\r\n" );
				break;

			case 'b':
				xil_printf( "Butoane: 0x%x\r\n", XGpio_DiscreteRead( &btn, 1 ) & 0x0F );
				break;

			case 'p':
				printPwm();
				break;

			case 'l':
				xil_printf( "LED: 0x%x\r\n", ledPattern );
				break;

			case 's':
				xil_printf( "Butoane: 0x%x\r\n", XGpio_DiscreteRead( &btn, 1 ) & 0x0F );
				printPwm();
				xil_printf( "LED: 0x%x\r\n", ledPattern );
				xil_printf( "Apasari pierdute: %d\r\n", (int) lostPresses );
				break;

			case '\r':
			case '\n':
				break;

			default:
				xil_printf( "Comanda necunoscuta. Tasteaza ? pentru lista.\r\n" );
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

    int i;
    for( i = 0; i < 4; i++ )
    {
        if( XTmrCtr_Initialize( &pwmTimer[i], XPAR_AXI_TIMER_1_DEVICE_ID + i ) != XST_SUCCESS )
        {
            xil_printf( "Timer PWM %d neinitializat.\r\n", i );
        }
        setPwm( i, 0 );          /* start at the minimum pulse */
    }
}

void setPwm( u8 connector, u8 level )
{
    u32 high;

    if( connector > 3 ) return;
    if( level > PWM_MAX_LEVEL ) level = PWM_MAX_LEVEL;

    high = PWM_MIN_HIGH_CYC +
           ( (u32) level * ( PWM_MAX_HIGH_CYC - PWM_MIN_HIGH_CYC ) ) / PWM_MAX_LEVEL;

    XTmrCtr_PwmDisable( &pwmTimer[connector] );
    XTmrCtr_PwmConfigure( &pwmTimer[connector], PWM_PERIOD_CYC, high );
    XTmrCtr_PwmEnable( &pwmTimer[connector] );
}

