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

/* ================= 左右轮方向极性修正 =================
 * 现象：发 M30,30（两轮都应为"前进"）时，一个轮正转、一个轮反转。
 * 原因：两个电机的引出线极性相反（红/白对应关系不同），属正常现象，
 *       用软件取反即可，不必重焊。
 *
 * 用法：观察 M30,30 时哪个轮子朝车尾方向转，就把对应那一路改成 1。
 *       MOTOR_LEFT_INVERT  /  MOTOR_RIGHT_INVERT
 *       0 = 不取反（保持原逻辑）
 *       1 = 取反（该轮方向与指令相反）
 *
 * 改完重新编译烧录，再发 M30,30，两轮应同向。
 * 之后 M-30,-30 应两轮同时反转。
 * ======================================================= */
#define MOTOR_LEFT_INVERT     0
#define MOTOR_RIGHT_INVERT    1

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
