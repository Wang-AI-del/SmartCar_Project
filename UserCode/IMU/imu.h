#ifndef __IMU_H
#define __IMU_H

#include "main.h"

/* 
 * MPU6050 姿态模块
 * 负责人：薛艺博
 * 功能：通过I2C读取六轴数据，解算航向角（Yaw）
 */

// 初始化MPU6050（配置量程、解除休眠等）
void IMU_Init(void);

// 获取当前的航向角（Yaw）
// 约定返回值：单位度，范围 -180.0 到 180.0
float IMU_GetYaw(void);

// 判断小车是否已经转到了目标角度
// 比如 target_yaw 传 90，当前角度到了 88~92 之间返回1，否则返回0
uint8_t IMU_IsAtTargetYaw(float target_yaw);

void MPU6050_Update_Yaw(void);   // 10ms 调用一次，更新积分

#endif
