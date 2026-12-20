#include "stm32f4xx_hal.h"
#include "tim.h"

void motor_start (void)
{
	HAL_TIM_PWM_Start(&htim3,TIM_CHANNEL_1);

	HAL_GPIO_WritePin(GPIOB,GPIO_PIN_3,GPIO_PIN_SET);
	HAL_GPIO_WritePin(GPIOA,GPIO_PIN_15,GPIO_PIN_SET);	
	
	__HAL_TIM_SET_COMPARE(&htim3,TIM_CHANNEL_1,0);
}

void motor_parameter (uint8_t direct,uint16_t speed)//direct:0/1   speed:0 -> 1000
{
			if(speed == 0)
			{
				HAL_GPIO_WritePin(GPIOB,GPIO_PIN_3,GPIO_PIN_SET);
				HAL_GPIO_WritePin(GPIOA,GPIO_PIN_15,GPIO_PIN_SET);	
			}

			if(direct)
			{
				HAL_GPIO_WritePin(GPIOB,GPIO_PIN_3,GPIO_PIN_SET);
				HAL_GPIO_WritePin(GPIOA,GPIO_PIN_15,GPIO_PIN_RESET);
			}
			if(!direct)
			{
				HAL_GPIO_WritePin(GPIOB,GPIO_PIN_3,GPIO_PIN_RESET);
				HAL_GPIO_WritePin(GPIOA,GPIO_PIN_15,GPIO_PIN_SET);
			}
			

			__HAL_TIM_SET_COMPARE(&htim3,TIM_CHANNEL_1,speed);	
}
