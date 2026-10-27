#include "motor.h"
#include "tim.h"

// 1. 初始化电机
void Motor_Init(void) {
    // 拉高 STBY (PC6)，让 TB6612 进入工作状态
    HAL_GPIO_WritePin(MOTOR_STBY_PORT, MOTOR_STBY_PIN, GPIO_PIN_SET);
    
    // 开启 TIM3 的两个 PWM 通道输出
    HAL_TIM_PWM_Start(MOTOR_PWM_TIM, MOTOR_PWMA_CH);
    HAL_TIM_PWM_Start(MOTOR_PWM_TIM, MOTOR_PWMB_CH);
    
    // 初始状态给 0 速度，防止上电乱跑
    Motor_SetSpeed(0, 0);
}

// 2. 设置左右轮速度 (核心差速与驱动逻辑)
// 参数范围：-100 到 +100 （负数反转，正数正转）
void Motor_SetSpeed(int16_t left_speed, int16_t right_speed) {
    
    // --- 步骤 A：限幅保护 ---
    // 如果算出来的速度大于100或小于-100，强制掐断在100/-100，防止溢出或电机暴走
    if (left_speed > 100) left_speed = 100;
    if (left_speed < -100) left_speed = -100;
    if (right_speed > 100) right_speed = 100;
    if (right_speed < -100) right_speed = -100;

    // --- 步骤 B：左轮方向控制 (AIN1 / AIN2) ---
    if (left_speed >= 0) {
        // 正转
        HAL_GPIO_WritePin(MOTOR_AIN1_PORT, MOTOR_AIN1_PIN, GPIO_PIN_SET);
        HAL_GPIO_WritePin(MOTOR_AIN2_PORT, MOTOR_AIN2_PIN, GPIO_PIN_RESET);
    } else {
        // 反转
        HAL_GPIO_WritePin(MOTOR_AIN1_PORT, MOTOR_AIN1_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(MOTOR_AIN2_PORT, MOTOR_AIN2_PIN, GPIO_PIN_SET);
        left_speed = -left_speed; // 反转时，PWM占空比还是要给正数
    }

    // --- 步骤 C：右轮方向控制 (BIN1 / BIN2) ---
    if (right_speed >= 0) {
        // 正转
        HAL_GPIO_WritePin(MOTOR_BIN1_PORT, MOTOR_BIN1_PIN, GPIO_PIN_SET);
        HAL_GPIO_WritePin(MOTOR_BIN2_PORT, MOTOR_BIN2_PIN, GPIO_PIN_RESET);
    } else {
        // 反转
        HAL_GPIO_WritePin(MOTOR_BIN1_PORT, MOTOR_BIN1_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(MOTOR_BIN2_PORT, MOTOR_BIN2_PIN, GPIO_PIN_SET);
        right_speed = -right_speed;
    }

    // --- 步骤 D：将速度输出给 PWM 寄存器 ---
    // 注意：CubeMX里我们把周期设为了 99。这里的速度刚好是 0-100，直接塞进去就是对应的占空比！
    __HAL_TIM_SET_COMPARE(MOTOR_PWM_TIM, MOTOR_PWMA_CH, left_speed);
    __HAL_TIM_SET_COMPARE(MOTOR_PWM_TIM, MOTOR_PWMB_CH, right_speed);
}

// 3. 紧急刹车
void Motor_Stop(void) {
    Motor_SetSpeed(0, 0);
}
