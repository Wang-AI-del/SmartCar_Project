#ifndef __BSP_TIMER_H
#define __BSP_TIMER_H

#include "main.h"

/*
 * 定时器中断底层配置
 * 负责人：薛艺博
 * 功能：提供系统心跳，给姿态解算和状态机提供毫秒级时间
 */

// 初始化定时器（建议配置为 1ms 触发一次中断）
void Bsp_Timer_Init(void);

// 获取系统当前运行的毫秒数（极其关键，大家都要用）
uint32_t Bsp_Timer_GetTick(void);

#endif
