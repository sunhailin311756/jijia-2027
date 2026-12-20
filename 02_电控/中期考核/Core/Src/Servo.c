#include "stm32f4xx_hal.h"
#include "tim.h"

void servo_start (void)
{
	HAL_TIM_PWM_Start(&htim4,TIM_CHANNEL_1);	
	
	__HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_1,500);
}

void servo_angle (uint8_t angle)
{
	uint32_t ccr;
	
	if(angle > 180)angle = 180;
	
	ccr = (100*(angle + 45))/9;
	
	__HAL_TIM_SET_COMPARE(&htim4,TIM_CHANNEL_1,ccr);
}
