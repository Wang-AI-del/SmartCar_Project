#include "app_task.h"
#include "motor.h"
#include "line_sensor.h"
#include "imu.h"
#include "app_indicator.h" 

typedef enum { 
    STATE_STOP, 
    STATE_LINE_FOLLOW 
} CarState_t;

CarState_t current_state = STATE_STOP;

float Kp = 10.0;
float Kd = 5.0;
float Last_Error = 0;

uint8_t cross_count = 0;
uint8_t last_is_cross = 0; 

void App_Init(void) {
    current_state = STATE_STOP;
    cross_count = 0;
    Last_Error = 0;
    last_is_cross = 0; 
    Motor_Stop();
}

void App_Run(void) {
    switch(current_state) {
        case STATE_STOP:
            Motor_Stop();
            if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_RESET) {
                HAL_Delay(20); 
                if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_RESET) {
                    Last_Error = 0; 
                    cross_count = 0; 
                    last_is_cross = 0;
                    current_state = STATE_LINE_FOLLOW;
                    Indicator_Beep(100);
                }
            }
            break;

        case STATE_LINE_FOLLOW:
        {
            float error = Line_GetError(); 
            float turn = Kp * error + Kd * (error - Last_Error);
            
            if (turn > 30) turn = 30;
            if (turn < -30) turn = -30;
            
            Last_Error = error;
            Motor_SetSpeed(40 + turn, 40 - turn); 
            
            uint8_t current_is_cross = Line_IsIntersection(); 
            
            // 进点（上升沿）
            if (current_is_cross == 1 && last_is_cross == 0) {
                cross_count++;
                Indicator_Beep(50); 
                Indicator_LedOn();  
                
                if (cross_count >= 4) {
                    current_state = STATE_STOP;
                    Motor_Stop();
                    Indicator_Beep(500); // 终点长鸣
                }
            }
            
            // 👇【修改点】加一个 else if，确保如果刚刚已经触发停车了，就不要再响出线音了
            else if (current_is_cross == 0 && last_is_cross == 1) {
                Indicator_Beep(100); 
                Indicator_LedOff();  
            }
            
            last_is_cross = current_is_cross; 
            
            break;
        }
    }
}
