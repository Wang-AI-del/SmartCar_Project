/**
 * @file    bsp_uart.h
 * @brief   串口1驱动 —— printf 重定向
 * @author  陈宇航
 * @date    2026.10.22
 *
 * 串口底层配置与重定向。
 * 功能：配置调试串口，实现 printf 打印。
 */

#ifndef __BSP_UART_H
#define __BSP_UART_H

#include "main.h"
#include <stdio.h>          /* FILE 类型，fputc 重定向必须 */

/**
 * @brief  初始化调试串口
 * @note   CubeMX 已配置基础部分（波特率、引脚），此函数只做补充。
 * @retval 无
 */
void Bsp_Uart_Init(void);

/**
 * @brief  发送一个字符串（备用）
 * @param  str  要发送的字符串，不能为 NULL
 * @retval 无
 */
void Bsp_Uart_SendString(const char *str);

#endif /* __BSP_UART_H */
