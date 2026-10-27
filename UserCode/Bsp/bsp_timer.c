#include "bsp_timer.h"
#include "tim.h"

//静态变量time_ms，用于计时，每过1ms加1
static uint32_t time_ms = 0;

//初始化TIM3
void bsp_timer_init(void)
{
    HAL_TIM_Base_Start_IT(&htim3);
}

//返回time_ms的值
uint32_t bsp_timer_get_time(void)
{
    return time_ms;
}

//简介：定时器中断回调函数，每1ms触发中断，time_ms自加
//参数：htim用于判断是哪一个定时器发生中断
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM3)
    {
        time_ms++;
    }
}


