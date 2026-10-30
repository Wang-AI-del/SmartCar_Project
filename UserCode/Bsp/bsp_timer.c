#include "bsp_timer.h"

/*
 * 系统毫秒心跳（SysTick）
 * 负责人：薛艺博
 *
 * 说明：原实现用 TIM3 的更新中断累加计数，但 TIM3 同时是电机 PWM 定时器。
 *       PWM 频率一改（1kHz → 10kHz），心跳就跟着快 10 倍，而且不报错。
 *       现改用 SysTick：HAL_Init() 里已经把它配成 1ms，独立于任何 PWM 定时器。
 *
 *       接口名 Bsp_Timer_GetTick() 保持不变，所以 imu.c 一行都不用改。
 */

void Bsp_Timer_Init(void)
{
    /* SysTick 由 HAL_Init() 启动，1kHz，此处无需任何配置 */
}

uint32_t Bsp_Timer_GetTick(void)
{
    return HAL_GetTick();
}
