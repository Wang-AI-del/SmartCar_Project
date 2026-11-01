#include "bsp_timer.h"

/*
 * 系统毫秒心跳
 * 负责人：薛艺博
 * 功能：给姿态解算和状态机提供毫秒级时间基准
 * 实现：基于 SysTick（HAL_Init 已配置 1kHz），与 PWM 定时器无关
 */

void Bsp_Timer_Init(void)
{
    /* SysTick 由 HAL_Init() 启动，1kHz，此处无需任何配置 */
}

uint32_t Bsp_Timer_GetTick(void)
{
    return HAL_GetTick();
}
