#include "bsp_timer.h"
#include "tim.h"


static uint32_t time_ms = 0;

void bsp_timer_init(void)
{
    HAL_TIM_Base_Start_IT(&htim3);
}

uint32_t bsp_timer_get_time(void)
{
    return time_ms;
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM3)
    {
        time_ms++;
    }
}


