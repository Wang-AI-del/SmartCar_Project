#ifndef __BSP_BT_H
#define __BSP_BT_H

#include "main.h"

/*
 * 串口命令通道（蓝牙 / USB 串口通用）
 * 负责人：王书宁
 *
 * 作用：把串口收到的字节攒成"一行命令"，交给应用层解析。
 *       物理层可以是 HC-05 蓝牙模块，也可以是 CH340 的 USB 串口，
 *       本模块不关心，只关心 UART 句柄。
 *
 * 用法：
 *   1. main() 里 Bt_Init(&huart1);        // 或 &huart3（蓝牙模块）
 *   2. 每 10ms 调一次 Bt_GetLine() 取命令
 *
 * 注意：本文件定义了 HAL_UART_RxCpltCallback / HAL_UART_ErrorCallback，
 *       全工程只能有一份，以后再挂别的串口接收要合并到这里。
 */

#define BT_RX_BUF_SIZE   64      /* 环形缓冲区大小，够放几条命令 */
#define BT_LINE_MAX      32      /* 单条命令最大长度 */

/* 绑定串口并启动接收中断 */
void    Bt_Init(UART_HandleTypeDef *huart);

/* 取一条完整命令（以 \r 或 \n 结尾）
 * 返回 1 = 取到，内容写入 buf；返回 0 = 暂时没有
 * 建议每 10ms 调一次，用 while 循环取干净 */
uint8_t Bt_GetLine(char *buf, uint8_t size);

/* 通过同一串口回一句（调试用） */
void    Bt_SendString(const char *str);

#endif
