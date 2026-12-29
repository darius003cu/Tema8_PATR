#ifndef P8_DC_H
#define P8_DC_H

#ifdef __cplusplus
extern "C" {
#endif

#define BTN0					0x01
#define BTN1					0x02
#define BTN2					0x04
#define BTN3					0x08
#define EV_BTN					0x01

#define CMD_SEL_DEC				0x00
#define CMD_SEL_INC				0x01
#define CMD_DUTY_DEC			0x02
#define CMD_DUTY_INC			0x03

static void prvProces1( void *pvParameters);
static void prvProces2( void *pvParameters);
void btnInterrupt( void *CallbackRef );

#ifdef __cplusplus
}
#endif

#endif /* MODULE_NAME_H */
