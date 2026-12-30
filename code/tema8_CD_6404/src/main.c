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
// CONSTANTS
//=======================================================================//

#define DELAY_10MS          10UL
#define DELAY_DEBOUNCE_MS   30UL
#define DELAY_BAR_MS        50UL

#define QUEUE_LENGTH        8U
#define QUEUE_ITEM_SIZE     sizeof( u8 )

#define NUM_CHANNELS        4U
#define BTN_MASK            0x0FU

#define PWM_CLK_HZ          XPAR_AXI_TIMER_1_CLOCK_FREQ_HZ   /* 100 MHz */
#define PWM_PERIOD_CYC      ( PWM_CLK_HZ / 50U )             /* 20 ms = 2,000,000 */
#define PWM_MIN_HIGH_CYC    ( PWM_CLK_HZ / 1000U )           /* 1 ms  =   100,000 */
#define PWM_MAX_HIGH_CYC    ( PWM_CLK_HZ / 500U )            /* 2 ms  =   200,000 */
#define PWM_MAX_LEVEL       16U

#define TASK_STACK          ( 2 * configMINIMAL_STACK_SIZE )

//=======================================================================//
// VARIABLES
//=======================================================================//

static EventGroupHandle_t DC_btnGroup = NULL;
static QueueHandle_t      DC_queue   = NULL;

volatile u8  dutyCycle[NUM_CHANNELS] = { 0, 0, 0, 0 };
volatile s8  selectedConn            = 0;
volatile u32 ledPattern              = 0;
volatile u32 lostPresses             = 0;

XGpio     led;
XGpio     btn;
XUartLite uart;
XTmrCtr   pwmTimer[NUM_CHANNELS]; /* index = connector; timer 1 -> conn 0 ... timer 4 -> conn 3 */


//=======================================================================//
// FUNCTION PROTOTYPES
//=======================================================================//

static void DC_proces1( void *pvParameters );
static void DC_proces2( void *pvParameters );
static void DC_proces3( void *pvParameters );
static void DC_proces4( void *pvParameters );
static void printPwm( void );


/*-----------------------------------------------------------*/

int main( void )
{
    BaseType_t status;

    init_perif();

    DC_queue = xQueueCreate( QUEUE_LENGTH, QUEUE_ITEM_SIZE );
    if( DC_queue == NULL )
    {
        xil_printf( "EROARE: Coada pentru butoane NU a fost creata.\r\n" );
        for( ;; );
    }

    DC_btnGroup = xEventGroupCreate();
    if( DC_btnGroup == NULL )
    {
        xil_printf( "EROARE: Grupul de evenimente pentru butoane NU a fost creat.\r\n" );
        for( ;; );
    }
    else
    {
        xil_printf( "Grupul de evenimente pentru butoane a fost creat.\r\n" );
    }

    status = xTaskCreate( DC_proces1,
                          "DC_proces1",
                          configMINIMAL_STACK_SIZE,
                          NULL,
                          tskIDLE_PRIORITY + 4,
                          NULL );
    if( status != pdPASS )
    {
        xil_printf( "EROARE: Procesul 1 NU a fost creat.\r\n" );
        for( ;; );
    }

    status = xTaskCreate( DC_proces2,
                          "DC_proces2",
                          TASK_STACK,
                          NULL,
                          tskIDLE_PRIORITY + 3,
                          NULL );
    if( status != pdPASS )
    {
        xil_printf( "EROARE: Procesul 2 NU a fost creat.\r\n" );
        for( ;; );
    }

    status = xTaskCreate( DC_proces3,
                          "DC_proces3",
                          TASK_STACK,
                          NULL,
                          tskIDLE_PRIORITY + 2,
                          NULL );
    if( status != pdPASS )
    {
        xil_printf( "EROARE: Procesul 3 NU a fost creat.\r\n" );
        for( ;; );
    }

    status = xTaskCreate( DC_proces4,
                          "DC_proces4",
                          TASK_STACK,
                          NULL,
                          tskIDLE_PRIORITY + 1,
                          NULL );
    if( status != pdPASS )
    {
        xil_printf( "EROARE: Procesul 4 NU a fost creat.\r\n" );
        for( ;; );
    }

    xPortInstallInterruptHandler( XPAR_AXI_INTC_0_AXI_GPIO_2_IP2INTC_IRPT_INTR,
                                  btnInterrupt,
                                  &btn );
    vPortEnableInterrupt( XPAR_AXI_INTC_0_AXI_GPIO_2_IP2INTC_IRPT_INTR );
    XGpio_InterruptGlobalEnable( &btn );

    vTaskStartScheduler();

    for( ;; );
}

/**
 * @brief  Procesul 1: gestionarea butoanelor (bazat pe intreruperi, detectie pe front crescator).
 *
 * @details Se blocheaza pe bitul de eveniment EV_BTN, setat de btnInterrupt()
 *          cand se modifica starea GPIO-ului butoanelor. ISR-ul dezactiveaza
 *          intreruperea GPIO, deci task-ul este trezit o singura data pentru
 *          o serie de schimbari (bounce).
 *          Dupa trezire, task-ul:
 *            1. citeste cele 4 butoane (mascate cu BTN_MASK),
 *            2. calculeaza fronturile crescatoare fata de starea anterioara,
 *            3. trimite in DC_queue cate un index de buton (0..3) pentru fiecare
 *               front crescator (fara blocare; daca coada este plina se
 *               incrementeaza lostPresses),
 *            4. asteapta DELAY_DEBOUNCE_MS pentru stabilizarea contactului,
 *            5. memoreaza starea stabilizata ca stare anterioara,
 *            6. sterge si reactiveaza intreruperea GPIO.
 *
 * @note   Scrie: DC_queue, lostPresses.
 *         Citeste: GPIO-ul butoanelor.
 *         Prioritate: cea mai mare dintre cele patru procese.
 *
 * @param  pvParameters neutilizat.
 */
static void DC_proces1( void *pvParameters )
{
    u8 prevBtn;
    u8 now;
    u8 rising;
    u8 code;
    u8 i;

    ( void ) pvParameters;

    prevBtn = ( u8 ) ( XGpio_DiscreteRead( &btn, 1 ) & BTN_MASK );
    XGpio_InterruptClear( &btn, XGPIO_IR_CH1_MASK );
    XGpio_InterruptEnable( &btn, XGPIO_IR_CH1_MASK );

    for( ;; )
    {
        xEventGroupWaitBits( DC_btnGroup, EV_BTN, pdTRUE, pdFALSE, portMAX_DELAY );

        now    = ( u8 ) ( XGpio_DiscreteRead( &btn, 1 ) & BTN_MASK );
        rising = ( u8 ) ( now & ( ~prevBtn ) );

        for( i = 0; i < NUM_CHANNELS; i++ )
        {
            if( rising & ( 1U << i ) )
            {
                code = i;
                if( xQueueSend( DC_queue, &code, 0 ) != pdPASS )
                {
                    lostPresses++;
                }
            }
        }

        vTaskDelay( pdMS_TO_TICKS( DELAY_DEBOUNCE_MS ) );
        prevBtn = ( u8 ) ( XGpio_DiscreteRead( &btn, 1 ) & BTN_MASK );
        XGpio_InterruptClear( &btn, XGPIO_IR_CH1_MASK );
        XGpio_InterruptEnable( &btn, XGPIO_IR_CH1_MASK );
    }
}

/**
 * @brief  Procesul 2: primeste comenzile de la butoane si ajusteaza iesirile PWM.
 *
 * @details Se blocheaza pe DC_queue (portMAX_DELAY). Maparea butoanelor:
 *            - BTN0 (CMD_SEL_DEC):  selecteaza conectorul anterior (0 -> 3 ciclic)
 *            - BTN1 (CMD_SEL_INC):  selecteaza conectorul urmator (3 -> 0 ciclic)
 *            - BTN2 (CMD_DUTY_DEC): scade nivelul conectorului selectat
 *            - BTN3 (CMD_DUTY_INC): creste nivelul conectorului selectat
 *          Valoarea memorata in dutyCycle[] este intre 0 si DUTY_MAX, in pasi
 *          de DUTY_STEP, adica 16 niveluri (cate unul pentru fiecare LED al
 *          bargraf-ului). Valoarea satureaza la DUTY_MIN si DUTY_MAX. Dupa
 *          fiecare modificare a factorului de umplere, setPwm() actualizeaza
 *          timer-ul hardware al conectorului respectiv.
 *          Scrie in log o linie pentru fiecare comanda primita.
 *
 * @note   Acesta este singurul proces care SCRIE dutyCycle[] si selectedConn.
 *         Procesele 3 si 4 doar le citesc.
 *
 * @param  pvParameters neutilizat.
 */
static void DC_proces2( void *pvParameters )
{
    u8 codeReceiver;
    s8 sel;

    ( void ) pvParameters;

    for( ;; )
    {
        if( xQueueReceive( DC_queue, &codeReceiver, portMAX_DELAY ) == pdPASS )
        {
            switch( codeReceiver )
            {
            case CMD_SEL_DEC:
                sel = selectedConn - 1;
                if( sel < 0 )
                {
                    sel = ( s8 ) ( NUM_CHANNELS - 1 );
                }
                selectedConn = sel;
                break;

            case CMD_SEL_INC:
                sel = selectedConn + 1;
                if( sel >= ( s8 ) NUM_CHANNELS )
                {
                    sel = 0;
                }
                selectedConn = sel;
                break;

            case CMD_DUTY_DEC:
                sel = selectedConn;
                if( dutyCycle[sel] >= DUTY_STEP )
                {
                    dutyCycle[sel] -= DUTY_STEP;
                }
                else
                {
                    dutyCycle[sel] = DUTY_MIN;
                }
                setPwm( ( u8 ) sel, ( u8 ) ( dutyCycle[sel] / DUTY_STEP ) );
                break;

            case CMD_DUTY_INC:
                sel = selectedConn;
                if( dutyCycle[sel] + DUTY_STEP <= DUTY_MAX )
                {
                    dutyCycle[sel] += DUTY_STEP;
                }
                else
                {
                    dutyCycle[sel] = DUTY_MAX;
                }
                setPwm( ( u8 ) sel, ( u8 ) ( dutyCycle[sel] / DUTY_STEP ) );
                break;

            default:
                break;
            }

            sel = selectedConn;
            xil_printf( "Servo %d: nivel %d/%d\r\n",
                        sel,
                        dutyCycle[sel] / DUTY_STEP,
                        PWM_MAX_LEVEL );
        }
    }
}

/**
 * @brief  Procesul 3: bargraf cu LED-uri pentru nivelul PWM al conectorului selectat.
 *
 * @details Task periodic, cu perioada DELAY_BAR_MS (50 ms), folosind
 *          vTaskDelayUntil(), astfel incat perioada sa nu derive in functie
 *          de timpul de executie.
 *          In fiecare perioada copiaza in variabile locale selectedConn si
 *          factorul de umplere al acestuia, calculeaza nivelul (0..16) si
 *          aprinde cele mai putin semnificative "nivel" LED-uri:
 *              pattern = (1 << level) - 1      (0 -> 0x0000, 16 -> 0xFFFF)
 *          Modelul este scris in GPIO-ul LED-urilor si publicat in ledPattern
 *          pentru Procesul 4. Se afiseaza o linie de log doar cand modelul
 *          se schimba, pentru a nu inunda portul serial.
 *
 * @note   Citeste: selectedConn, dutyCycle[].
 *         Scrie: GPIO-ul LED-urilor, ledPattern.
 *
 * @param  pvParameters neutilizat.
 */
static void DC_proces3( void *pvParameters )
{
    TickType_t xLastWakeTime;
    u32 pattern;
    u32 lastPattern = 0xFFFFFFFFU;
    s8  selectedConnLocal;
    u8  dutyCycleLocal;
    u8  level;

    ( void ) pvParameters;

    xLastWakeTime = xTaskGetTickCount();

    for( ;; )
    {
        vTaskDelayUntil( &xLastWakeTime, pdMS_TO_TICKS( DELAY_BAR_MS ) );

        selectedConnLocal = selectedConn;
        dutyCycleLocal    = dutyCycle[selectedConnLocal];
        level             = ( u8 ) ( dutyCycleLocal / DUTY_STEP );
        if( level > PWM_MAX_LEVEL )
        {
            level = ( u8 ) PWM_MAX_LEVEL;
        }

        pattern    = ( 1UL << level ) - 1U;
        ledPattern = pattern;
        XGpio_DiscreteWrite( &led, 1, pattern );

        if( pattern != lastPattern )
        {
            xil_printf( "Bar: conector %d, nivel %d, LED 0x%x\r\n",
                        selectedConnLocal,
                        level,
                        pattern );
            lastPattern = pattern;
        }
    }
}

static void printPwm( void )
{
    u8 i;
    s8 sel = selectedConn;

    for( i = 0; i < NUM_CHANNELS; i++ )
    {
        xil_printf( "Conector %d: nivel %d/%d%s\r\n",
                    i,
                    dutyCycle[i] / DUTY_STEP,
                    PWM_MAX_LEVEL,
                    ( ( s8 ) i == sel ) ? " (selectat)" : "" );
    }
}

/**
 * @brief  Procesul 4: interfata seriala si logger.
 *
 * @details Interogheaza UART-ul la fiecare 10 ms cu XUartLite_Recv() fara
 *          blocare (un caracter la un moment dat) si raspunde la comenzile
 *          de interogare:
 *            - '?'  lista comenzilor
 *            - 'b'  starea curenta a celor 4 butoane (hexazecimal)
 *            - 'p'  nivelul (0..16) celor 4 conectori PWM, cel selectat fiind marcat
 *            - 'l'  modelul curent al bargraf-ului de LED-uri
 *            - 's'  stare completa: butoane, niveluri PWM, model LED-uri,
 *                   apasari pierdute
 *          Tasta Enter ('\r', '\n') este ignorata; orice alt caracter
 *          afiseaza mesajul "comanda necunoscuta".
 *
 * @note   Doar citeste datele partajate (dutyCycle[], selectedConn,
 *         ledPattern, lostPresses). Cea mai mica prioritate dintre cele
 *         patru procese.
 *
 * @param  pvParameters neutilizat.
 */
static void DC_proces4( void *pvParameters )
{
    u8 count;
    u8 cmd;

    ( void ) pvParameters;

    for( ;; )
    {
        vTaskDelay( pdMS_TO_TICKS( DELAY_10MS ) );

        count = ( u8 ) XUartLite_Recv( &uart, &cmd, 1 );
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
                xil_printf( "Butoane: 0x%x\r\n", XGpio_DiscreteRead( &btn, 1 ) & BTN_MASK );
                break;

            case 'p':
                printPwm();
                break;

            case 'l':
                xil_printf( "LED: 0x%x\r\n", ledPattern );
                break;

            case 's':
                xil_printf( "Butoane: 0x%x\r\n", XGpio_DiscreteRead( &btn, 1 ) & BTN_MASK );
                printPwm();
                xil_printf( "LED: 0x%x\r\n", ledPattern );
                xil_printf( "Apasari pierdute: %d\r\n", ( int ) lostPresses );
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

/**
 * @brief  ISR-ul butoanelor: semnalizeaza Procesul 1.
 * @details Dezactiveaza si sterge intreruperea GPIO (bounce-ul nu o mai
 *          poate redeclansa), apoi seteaza EV_BTN in DC_btnGroup cu varianta
 *          FromISR a API-ului si cedeaza procesorul daca a fost trezit un
 *          task cu prioritate mai mare. Procesul 1 reactiveaza intreruperea
 *          dupa ce contactul s-a stabilizat.
 * @param  CallbackRef pointer catre instanta XGpio a butoanelor.
 */
void btnInterrupt( void *CallbackRef )
{
    BaseType_t flag = pdFALSE;
    XGpio     *pBtn = ( XGpio * ) CallbackRef;

    XGpio_InterruptDisable( pBtn, XGPIO_IR_CH1_MASK );
    XGpio_InterruptClear( pBtn, XGPIO_IR_CH1_MASK );
    xEventGroupSetBitsFromISR( DC_btnGroup, EV_BTN, &flag );
    portYIELD_FROM_ISR( flag );
}

void init_perif( void )
{
    int status;
    u8  i;

    // Initializare led
    XGpio_Initialize( &led, XPAR_AXI_GPIO_1_DEVICE_ID );
    XGpio_SetDataDirection( &led, 1, 0x0000 );

    // Initializare butoane
    XGpio_Initialize( &btn, XPAR_AXI_GPIO_2_DEVICE_ID );
    XGpio_SetDataDirection( &btn, 1, 0xFFFF );

    // Initializare uart
    status = XUartLite_Initialize( &uart, XPAR_UARTLITE_0_DEVICE_ID );
    if( status != XST_SUCCESS )
    {
        xil_printf( "Uart neinitializat.\r\n" );
    }

    // Initializare timere
    for( i = 0; i < NUM_CHANNELS; i++ )
    {
        if( XTmrCtr_Initialize( &pwmTimer[i], XPAR_AXI_TIMER_1_DEVICE_ID + i ) != XST_SUCCESS )
        {
            xil_printf( "Timer PWM %d neinitializat.\r\n", i );
        }
        setPwm( i, 0 ); // start la puls minim
    }
}

/**
 * @brief  Seteaza semnalul PWM al unui conector.
 * @details Perioada 20 ms (PWM_PERIOD_CYC). Timpul in starea inalta este
 *          liniar in functie de nivel: nivel 0 -> 1 ms, nivel 16 -> 2 ms
 *          (stil servo). Timer-ul 1 comanda conectorul 0 ... timer-ul 4
 *          comanda conectorul 3; timer-ul 0 (tick-ul RTOS) nu este atins
 *          niciodata. Secventa: dezactivare, configurare, activare.
 * @param  connector 0..3
 * @param  level     0..PWM_MAX_LEVEL (limitat la acest interval)
 */
void setPwm( u8 connector, u8 level )
{
    u32 high;

    if( connector >= NUM_CHANNELS )
    {
        return;
    }
    if( level > PWM_MAX_LEVEL )
    {
        level = ( u8 ) PWM_MAX_LEVEL;
    }

    high = PWM_MIN_HIGH_CYC +
           ( ( u32 ) level * ( PWM_MAX_HIGH_CYC - PWM_MIN_HIGH_CYC ) ) / PWM_MAX_LEVEL;

    XTmrCtr_PwmDisable( &pwmTimer[connector] );
    XTmrCtr_PwmConfigure( &pwmTimer[connector], PWM_PERIOD_CYC, high );
    XTmrCtr_PwmEnable( &pwmTimer[connector] );
}
