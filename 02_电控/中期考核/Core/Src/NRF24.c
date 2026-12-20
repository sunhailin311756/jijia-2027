#include "stm32f4xx_hal.h"
#include "MySPI.h"
#include "NRF24_Define.h"
#include "NRF24.h"

/* NRF24L01本体驱动 */

volatile uint8_t nrf24_tx_result;

uint8_t NRF24L01_TxPacket[NRF24L01_TX_PACKET_WIDTH];//发送缓冲区(全局变量)
uint8_t NRF24L01_RxPacket[NRF24L01_RX_PACKET_WIDTH];//接收缓冲区(全局变量)

uint8_t NRF24L01_RxAddress[5] = {0xFF,0xFF,0xFF,0xFF,0xFF};//接收地址
uint8_t NRF24L01_TxAddress[5] = {0xFF,0xFF,0xFF,0xFF,0xFF};//发送地址 

void nrf24_w_ce (uint8_t value)
{
	HAL_GPIO_WritePin(GPIOD,GPIO_PIN_13,(GPIO_PinState)(value != 0));
}//NRF24L01的CE写入

void nrf24_write_reg (uint8_t address,uint8_t data)
{
	myspi_start();
	
	myspi_exchange(W_REGISTER | address);
	myspi_exchange(data);
	
	myspi_stop();
}//写单字节寄存器

uint8_t nrf24_read_reg (uint8_t address)
{
	uint8_t data = 0;
	
	myspi_start();
	
	myspi_exchange(R_REGISTER | address);
	data = myspi_exchange(NOP);
	
	myspi_stop();
	
	return data;
}//读单字节寄存器

void nrf24_write_regS (uint8_t address,uint8_t *data_array,uint8_t count)
{
	uint8_t i;
	
	myspi_start();
	
	myspi_exchange(W_REGISTER | address);
	for(i = 0;i < count;i++)myspi_exchange(data_array[i]);
	
	myspi_stop();
}//写多字节寄存器

void nrf24_read_regS (uint8_t address,uint8_t *data_array,uint8_t count)
{	
	uint8_t i;
	
	myspi_start();
	
	myspi_exchange(R_REGISTER | address);
	for(i = 0;i < count;i++)data_array[i] = myspi_exchange(NOP);
	
	myspi_stop();
}//读多字节寄存器

void nrf24_write_TXFIFO (uint8_t *data_array,uint8_t count)
{
	uint8_t i;
	
	myspi_start();
	
	myspi_exchange(W_TX_PAYLOAD);
	for(i = 0;i < count;i++)myspi_exchange(data_array[i]);
	
	myspi_stop();
}//写发送FIFO

void nrf24_read_RXFIFO (uint8_t *data_array,uint8_t count)
{
	uint8_t i;
	
	myspi_start();
	
	myspi_exchange(R_RX_PAYLOAD);
	for(i = 0;i < count;i++)data_array[i] = myspi_exchange(NOP);
	
	myspi_stop();
}//读接收FIFO

void nrf24_flush_rx (void)
{
	myspi_start();
	myspi_exchange(FLUSH_RX);
	myspi_stop();
}//清除RXFIFO

void nrf24_flush_tx (void)
{
	myspi_start();
	myspi_exchange(FLUSH_TX);
	myspi_stop();
}//清除TXFIFO

uint8_t nrf24_read_status (void)
{
	uint8_t status;
	
	myspi_start();
	status = myspi_exchange(NOP);
	myspi_stop();
	
	return status;
}//快速读取状态寄存器

/* 功能函数  */

/* 只修改寄存器某一位:读->改->写  */

void nrf24_powerdown (void)
{
	uint8_t config;
	
	nrf24_w_ce(0);
	
	config = nrf24_read_reg(CONFIG);//读取CONFIG寄存器
	config &= ~0x02;//将CONFIG寄存器位1(PWR_UP)置0
	nrf24_write_reg(CONFIG,config);//写入CONFIG寄存器
}//掉电模式

void nrf24_standby1 (void)
{
	uint8_t config;
	
	nrf24_w_ce(0);
	
	config = nrf24_read_reg(CONFIG);//读取CONFIG寄存器
	config |= 0x02;//将CONFIG寄存器位1(PWR_UP)置1
	nrf24_write_reg(CONFIG,config);//写入CONFIG寄存器
}//待机模式1

void nrf24_rx (void)
{
	uint8_t config;
	
	nrf24_w_ce(0);
	
	config = nrf24_read_reg(CONFIG);//读取CONFIG寄存器
	config |= 0x03;//将CONFIG寄存器位1和位0(PWR_UP/PRIM_RX)置1
	nrf24_write_reg(CONFIG,config);//写入CONFIG寄存器
	
	nrf24_w_ce(1);	
}//接收模式

void nrf24_tx (void)
{
	uint8_t config;
	
	nrf24_w_ce(0);
	
	config = nrf24_read_reg(CONFIG);//读取CONFIG寄存器
	config |= 0x02;//将CONFIG寄存器位1(PWR_UP)置1
	config &= ~0x01;//将CONFIG寄存器位0(PRIM_RX)置0
	nrf24_write_reg(CONFIG,config);//写入CONFIG寄存器
	
	nrf24_w_ce(1);	
}//发送模式

void nrf24_Init (void)
{
	myspi_Init();
	nrf24_w_ce(0);//CE置0,退出收发模式
	
	nrf24_write_reg(CONFIG,0x0F);//配置:中断失能 + CRC(16位)使能 + PWR_UP=0 + PRIM_RX=0
	nrf24_write_reg(EM_AA,0x3F);//使能自动应答:默认值,使能自动应答
	nrf24_write_reg(EN_RXADD,0x01);//使能接收通道:00000001,只开启接收通道0
	nrf24_write_reg(SETUP_AW,0x03);//设置地址宽度:5字节
	nrf24_write_reg(SETUP_RETR,0x03);//设置自动重传:默认值,重传3次,延时250us
	nrf24_write_reg(RF_CH,0);//射频通道:频率 = 2.400GHz + 写入值*0.001
	nrf24_write_reg(RF_SETUP,0x0F);//射频参数;2Mbpm,0dBm,噪声放大增益开启

	nrf24_write_regS(RX_ADDR_P0,NRF24L01_RxAddress,5);//接收通道0地址
	
	nrf24_write_reg(RX_PW_P0,NRF24L01_RX_PACKET_WIDTH);//接收通道0数据宽度
	
	nrf24_rx();//默认为接收模式
}

void nrf24_send (void)
{
	uint8_t status;
  uint16_t timeout = 0;
	
	nrf24_w_ce(0);
	
	nrf24_flush_tx();//清除TXFIFO
	nrf24_write_regS(TX_ADDR,NRF24L01_TxAddress,5);//指定发送地址
	nrf24_write_TXFIFO(NRF24L01_TxPacket,NRF24L01_TX_PACKET_WIDTH);//写发送FIFO
	nrf24_write_regS(RX_ADDR_P0,NRF24L01_TxAddress,5);//指定通道0接收地址,用于接收应答,注意应与发送地址一致
	
	nrf24_tx();//发送
	
	/* 
	
	TX_DS:状态寄存器位5,MAX_RX:状态寄存器位4.
	
	未发送情况下TX_DS=1且MAX_RX=1,进入发送状态时硬件将TX_DS0和MAX_RX置0.
	
	发送成功:TX_DS=1,发送失败:MAX_RX=1.
	
	退出发送状态时软件将TX_DS0和MAX_RX置1.
	
	*/
	
	nrf24_tx_result = 0;
	while(1)
	{
		status = nrf24_read_status();

		if(status & 0x20)
		{
			nrf24_tx_result = 1;//发送成功
			
			break;
		}
		else if(status & 0x10)
		{
			nrf24_tx_result = 2;//发送失败
			
			break;
		}
		if(++timeout > 30000) break;
		// 发送超时
	}//发送结束
	
	nrf24_write_reg(STATUS,0x30);//软件将TX_DS0和MAX_RX置1
	
	nrf24_flush_tx();//清空TXFIFO,防止残留
	
	nrf24_write_regS(RX_ADDR_P0,NRF24L01_RxAddress,5);//将通道0接收地址转回原来的地址
	
	nrf24_rx();//返回接收模式
}

uint8_t nrf24_receive (void)
{
	uint8_t status;
  status = nrf24_read_status();	
	
	/* TX_DS:状态寄存器位5,接收成功置1*/
	
	if(status & 0x40)
	{
		nrf24_read_RXFIFO(NRF24L01_RxPacket,NRF24L01_RX_PACKET_WIDTH);
		
		nrf24_write_reg(STATUS,0x40);
		
		nrf24_flush_rx();
		
		return 1;//接收到新数据
	}
	return 0;//未接收到新数据
}
