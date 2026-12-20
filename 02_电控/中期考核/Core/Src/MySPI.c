#include "stm32f4xx_hal.h"

/*

NRF24L01的SPI驱动
引脚定义:
CE -> PD13
SS/CSN -> PC7
SLK/SCK -> PC6
MOSI -> PE9
MISO -> PE11

*/

void myspi_w_ss (uint8_t value)
{
	HAL_GPIO_WritePin(GPIOC,GPIO_PIN_7,(GPIO_PinState)(value != 0));
}//SS写入

void myspi_w_mosi (uint8_t value)
{
	HAL_GPIO_WritePin(GPIOE,GPIO_PIN_9,(GPIO_PinState)(value != 0));
}//MOIS写入

void myspi_w_slk (uint8_t value)
{
	HAL_GPIO_WritePin(GPIOC,GPIO_PIN_6,(GPIO_PinState)(value != 0));
}//SLK写入

uint8_t myspi_r_miso (void)
{
	return HAL_GPIO_ReadPin(GPIOE,GPIO_PIN_11);
}//MISO读取

void myspi_Init (void)
{
	myspi_w_ss(1);//初始化后,SS默认1,不选择从机
	myspi_w_slk(0);//模式0,SLK默认0
}

/*

模式0字节交换规则：
1.空闲时,SLK为0 
2.SLK第一个边缘(上升缘)主/从机读取数据线,第二个边缘(下降缘)主/从机写入数据线
3.由2可知,在SLK第一个边缘前,就必须将第一位数据写入数据线,因此第一次数据写入发生在SLK第一个边缘前,通常为SS下降缘

*/

void myspi_start (void)
{
	myspi_w_ss(0);
}//SPI中,SS置0表示起始

void myspi_stop (void)
{
	myspi_w_ss(1);
}//SPI中,SS置1表示终止

uint8_t myspi_exchange (uint8_t bytesend)
{
	uint8_t i,bytereceive = 0x00;
	
	for(i = 0;i<8;i++)
	{
		myspi_w_mosi(bytesend & (0x80>>i));
		myspi_w_slk(1);
		if(myspi_r_miso() == 1){bytereceive |= (0x80>>i);}
		myspi_w_slk(0);
	}
	
	return bytereceive;
}//字节交换
