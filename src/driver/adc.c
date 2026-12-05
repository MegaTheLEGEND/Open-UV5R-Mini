/* Open-UV5R-Mini: SAR ADC, polled. See driver/adc.h. */
#include "driver/adc.h"
#include "bsp/ac695n.h"
#include "driver/gpio.h"
#include "driver/wire.h"

#ifdef ADC_HOST_TEST
/* tests/adc_host.c: ADC_Sum and the caller's pause/resume, with the polled registers as words. */
static volatile uint32_t s_adc_con, s_adc_res;
#define ADC_CON s_adc_con
#define ADC_RES s_adc_res
#else
#define ADC_CON REG32(0x001E3100u)
#define ADC_RES REG32(0x001E3104u)
#endif

static void analog_pin(uint8_t pin)
{
	GPIO_Port_t *p = GPIO_PIN_TO_PORT(pin);
	uint32_t b = GPIO_PIN_TO_BIT(pin);

	REG32((uintptr_t)p + 0x20u) &= ~b;   /* as stock: the register after PD, bit cleared too */
	p->DIE &= ~b;
	p->DIR |= b;
	p->PD &= ~b;
	p->PU &= ~b;
}

void ADC_Init(void)
{
	analog_pin(IO_PORTA(1));
	analog_pin(IO_PORTB(3));
}

static int wait_ready(void)
{
#ifdef ADC_HOST_TEST
	return 1;
#else
	for (uint32_t i = 0; i < 100000u; i++)
		if (ADC_CON & 0x80u)
			return 1;
	return 0;
#endif
}

static uint32_t sum_of(uint8_t channel, uint8_t n)
{
	uint32_t sum = 0;

	ADC_CON = 0xF04Eu | (uint32_t)(channel & 15u) << 8;   /* stock 0xF06E without bit 5 */
	ADC_CON |= 0x10u;
	ADC_CON |= 0x40u;
	if (!wait_ready())                                       /* the first result after a switch is thrown away */
		return 0xFFFFFFFFu;
	(void)ADC_RES;
	ADC_CON |= 0x40u;
	for (uint8_t i = 0; i < n; i++) {
		if (!wait_ready())
			return 0xFFFFFFFFu;
		sum += ADC_RES & 0x3FFu;
		ADC_CON |= 0x40u;
	}
	return sum;
}

uint32_t ADC_Sum(uint8_t channel, uint8_t n)   /* the wire's sampling waits meanwhile (driver/wire.h) */
{
	bool w = WIRE_Pause();
	uint32_t sum = sum_of(channel, n);

	WIRE_Resume(w);
	return sum;
}

uint16_t ADC_Read(uint8_t channel, uint8_t n)
{
	uint32_t sum = ADC_Sum(channel, n ? n : 1);

	return sum == 0xFFFFFFFFu ? 0xFFFF : (uint16_t)(sum / (n ? n : 1u));
}
