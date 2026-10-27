#include "app_task.h"
#include "motor.h"
#include "line_sensor.h"

typedef enum { STATE_STOP, STATE_LINE_FOLLOW } CarState_t;
CarState_t current_state = STATE_STOP;

// 简易 PD 参数
float Kp = 10.0;
float Kd = 5.0;
float Last_Error = 0;

void App_Init(void) {
    current_state = STATE_STOP;
}

void App_Run(void) {
    switch(current_state) {
        case STATE_STOP:
            Motor_SetSpeed(0, 0);
            // 假设 PA1 是按键，低电平按下
            if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_RESET) {
                current_state = STATE_LINE_FOLLOW;
            }
            break;

        case STATE_LINE_FOLLOW:
				{
            float error = Line_GetError(); // 循迹同学的返回值
            float turn = Kp * error + Kd * (error - Last_Error);
            Last_Error = error;
            
            // 基础速度 40，加上修正值
            Motor_SetSpeed(40 + turn, 40 - turn); 
            
            // 如果检测到终点（比如全黑），停车
            if (Line_IsIntersection()) {
                current_state = STATE_STOP;
            }
            break;
					}
    }
}
