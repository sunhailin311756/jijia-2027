#ifndef __NRF24_H
#define __NRF24_H

#define NRF24L01_RX_PACKET_WIDTH 32 //接收缓冲区宽度
#define NRF24L01_TX_PACKET_WIDTH 32 //发送缓冲区宽度

extern uint8_t NRF24L01_TxPacket[NRF24L01_TX_PACKET_WIDTH];//发送缓冲区(全局变量)
extern uint8_t NRF24L01_RxPacket[NRF24L01_RX_PACKET_WIDTH];//接收缓冲区(全局变量)

extern volatile uint8_t nrf24_tx_result; // 0=超时, 1=TX_DS, 2=MAX_RT

void nrf24_w_ce (uint8_t value);
	
void nrf24_write_reg (uint8_t address,uint8_t data);
uint8_t nrf24_read_reg (uint8_t address);
void nrf24_write_regS (uint8_t address,uint8_t *data_array,uint8_t count);
void nrf24_read_regS (uint8_t address,uint8_t *data_array,uint8_t count);
void nrf24_write_TXFIFO (uint8_t *data_array,uint8_t count);
void nrf24_read_RXFIFO (uint8_t *data_array,uint8_t count);
void nrf24_flush_rx (void);
void nrf24_flush_tx (void);
uint8_t nrf24_read_status (void);
	
/* 功能函数  */
void nrf24_powerdown (void);
void nrf24_standby1 (void);
void nrf24_rx (void);
void nrf24_tx (void);
void nrf24_Init (void);
void nrf24_send (void);
uint8_t nrf24_receive (void);

#endif
