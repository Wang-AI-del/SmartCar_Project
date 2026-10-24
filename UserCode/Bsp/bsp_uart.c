/**
 * @file    bsp_uart.c
 * @brief   串口1驱动 —— printf 重定向的实现
 * @author  陈宇航
 * @date    2026.10.22
 *
 * 把 printf 的输出改道到串口1。
 * 串口的初始化（波特率、引脚那些）CubeMX 已经生成在 usart.c 里了，
 * 这边只管重定向，不要重复初始化，否则会重复定义报错。
 */

#include "bsp_uart.h"
#include "usart.h"
#include <string.h>         /* strlen */

/**
 * @brief  printf 重定向
 * @note   printf 把参数格式化成一条完整字符串后，一个字符一个字符地
 *         交给底层输出函数 fputc。标准库里 fputc 是空的，我把它实现
 *         出来，让每个字节都从 USART1 发出去 —— 这就是重定向。
 *         仅对 Keil AC5 有效，且需在 Options for Target -> Target
 *         里勾选 Use MicroLIB，不勾的话 printf 一个字符都不输出。
 * @param  ch  printf 传来的一个字符
 * @param  f   文件指针（标准库要求有这个参数，实际用不到）
 * @retval 原样返回 ch
 */
int fputc(int ch, FILE *f)
{
    uint8_t c = (uint8_t)ch;
    HAL_UART_Transmit(&huart1, &c, 1, 100);
    return ch;
}

/**
 * @brief  发送一个字符串（备用）
 * @param  str  要发送的字符串，不能为 NULL
 * @retval 无
 */
void Bsp_Uart_SendString(const char *str)
{
    if (str == NULL)
    {
        return;
    }
    HAL_UART_Transmit(&huart1, (uint8_t *)str, strlen(str), 100);
}

/**
 * @brief  串口初始化
 * @note   CubeMX 已生成 MX_USART1_UART_Init()，并在 main() 中自动调用，
 *         故此函数无需再次配置，留空只为接口统一。
 * @retval 无
 */
void Bsp_Uart_Init(void)
{
    /* 空：初始化由 CubeMX 完成 */
}
