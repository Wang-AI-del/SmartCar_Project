#ifndef __MOTOR_H
#define __MOTOR_H

#include "main.h"

/* 
 * 电机控制模块
 * 负责人：王书宁
 * 功能：控制TB6612驱动左右轮的正反转与PWM调速
 */

// 初始化电机引脚（拉高STBY等）
void Motor_Init(void);

// 设置左右轮速度
// 参数范围：-100 到 +100 （负数代表反转，正数代表正转，0代表停止）
void Motor_SetSpeed(int16_t left_speed, int16_t right_speed);

// 紧急刹车停止
void Motor_Stop(void);

// --- 硬件引脚宏定义 (根据CubeMX配置确认) ---
#define MOTOR_STBY_PORT   GPIOC
#define MOTOR_STBY_PIN    GPIO_PIN_6

// 左轮方向控制 (AIN)
#define MOTOR_AIN1_PORT   GPIOA
#define MOTOR_AIN1_PIN    GPIO_PIN_4
#define MOTOR_AIN2_PORT   GPIOA
#define MOTOR_AIN2_PIN    GPIO_PIN_5

// 右轮方向控制 (BIN)
#define MOTOR_BIN1_PORT   GPIOB
#define MOTOR_BIN1_PIN    GPIO_PIN_8
#define MOTOR_BIN2_PORT   GPIOB
#define MOTOR_BIN2_PIN    GPIO_PIN_9

// PWM 通道 (TIM3)
#define MOTOR_PWM_TIM     &htim3
#define MOTOR_PWMA_CH     TIM_CHANNEL_1
#define MOTOR_PWMB_CH     TIM_CHANNEL_2


// 电机死区补偿值 (如果以后发现低速不转，把这个值调大，比如调到 18 或 20)
#define MOTOR_DEAD_ZONE  15

void Motor_Init(void);
void Motor_SetSpeed(int16_t left_speed, int16_t right_speed);
void Motor_Stop(void);

#endif
