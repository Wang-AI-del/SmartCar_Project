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

#endif