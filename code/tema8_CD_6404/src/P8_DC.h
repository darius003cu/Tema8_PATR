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

#define DUTY_MIN				  0
#define DUTY_MAX				160
#define DUTY_STEP				 10

void init_perif(void); // initializare periferice
void btnInterrupt( void *CallbackRef );
void setPwm( uint8_t connector, uint8_t level );   /* prototype, before init_perif */


#ifdef __cplusplus
}
#endif

#endif /* P8_DC_H */
