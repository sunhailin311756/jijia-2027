#ifndef __NRF24_DEFINE_H
#define __NRF24_DEFINE_H

/* NRF24L01宏定义 */

/* 指令 */
#define R_REGISTER          0x00//读寄存器
#define W_REGISTER          0x20//写寄存器
#define R_RX_PAYLOAD        0x61//读接收FIFO
#define W_TX_PAYLOAD        0xA0//写发送FIFO
#define FLUSH_TX            0xE1//清除TXFIFO
#define FLUSH_RX            0xE2//清除RXFIFO
#define REUSE_TX_PL         0xE3
#define R_RX_PL_WID         0x60
#define W_ACK_PAYLOAD       0xA8
#define W_TX_PAYLOAD_NOACK  0xB0
#define NOP                 0xFF//空指令

/* 寄存器地址 */
#define CONFIG       0X00//配置
#define EM_AA        0X01//使能自动应答
#define EN_RXADD     0X02//使能接收通道
#define SETUP_AW     0X03//设置地址宽度
#define SETUP_RETR   0X04//设置自动重传
#define RF_CH        0X05//射频通道
#define RF_SETUP     0X06//射频参数
#define STATUS       0X07//状态
#define OBSERVE_TX   0X08//发送观察
#define RPD          0X09//接收功率检测
#define RX_ADDR_P0   0X0A//接收通道0地址(5字节)
#define RX_ADDR_P1   0X0B//接收通道1地址(5字节)
#define RX_ADDR_P2   0X0C//接收通道2地址(5字节)
#define RX_ADDR_P3   0X0D//接收通道3地址(5字节)
#define RX_ADDR_P4   0X0E//接收通道4地址(5字节)
#define RX_ADDR_P5   0X0F//接收通道5地址(5字节)
#define TX_ADDR      0X10//发送地址
#define RX_PW_P0     0X11//接收通道0数据宽度
#define RX_PW_P1     0X12//接收通道1数据宽度
#define RX_PW_P2     0X13//接收通道2数据宽度
#define RX_PW_P3     0X14//接收通道3数据宽度
#define RX_PW_P4     0X15//接收通道4数据宽度
#define RX_PW_P5     0X16//接收通道5数据宽度
#define FIFO_STATUS  0X17//FIFO状态
#define DYNPD        0X1C//使能动态包长
#define FEATURE      0X1D//使能高级特征

#endif
