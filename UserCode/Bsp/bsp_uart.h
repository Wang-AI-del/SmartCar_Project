#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "main.h"

/*
 * 串口底层配置与重定向
 * 负责人：陈宇航
 * 功能：配置调试串口，实现 printf 打印
 */

// 初始化调试串口（CubeMX已配置基础，这里可做补充）
void Bsp_Uart_Init(void);

// 发送一个字符串（备用）
void Bsp_Uart_SendString(const char *str);

#endif
