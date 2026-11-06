#include "motor.h"
#include "tim.h"

/* 左右轮补偿系数：标定后填写，范围 0.85 ~ 1.15 */
#define LEFT_TRIM    1.04f
#define RIGHT_TRIM   1.00f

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

    /* --- 步骤 0：方向极性修正 ---
     * 见 motor.h 中的 MOTOR_LEFT_INVERT / MOTOR_RIGHT_INVERT。
     * 在这里先把符号翻过来，后续方向与死区逻辑完全不用改。
     * 取反只影响方向；PWM 用的是取反后的绝对值，转速不受影响。 */
#if MOTOR_LEFT_INVERT
    left_speed = -left_speed;
#endif
#if MOTOR_RIGHT_INVERT
    right_speed = -right_speed;
#endif

    // --- 步骤 A：限幅保护 ---
    if (left_speed > 100) left_speed = 100;
    if (left_speed < -100) left_speed = -100;
    if (right_speed > 100) right_speed = 100;
    if (right_speed < -100) right_speed = -100;

    // --- 步骤 B：左轮方向控制与死区补偿 ---
    if (left_speed > 0) {
        HAL_GPIO_WritePin(MOTOR_AIN1_PORT, MOTOR_AIN1_PIN, GPIO_PIN_SET);
        HAL_GPIO_WritePin(MOTOR_AIN2_PORT, MOTOR_AIN2_PIN, GPIO_PIN_RESET);
        // 👇 死区补偿逻辑
        if (left_speed < MOTOR_DEAD_ZONE) left_speed = MOTOR_DEAD_ZONE;
    } 
    else if (left_speed < 0) {
        HAL_GPIO_WritePin(MOTOR_AIN1_PORT, MOTOR_AIN1_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(MOTOR_AIN2_PORT, MOTOR_AIN2_PIN, GPIO_PIN_SET);
        left_speed = -left_speed; // 取绝对值给PWM
        // 👇 死区补偿逻辑
        if (left_speed < MOTOR_DEAD_ZONE) left_speed = MOTOR_DEAD_ZONE;
    } 
    else {
        // 速度为0：自由滑行
        HAL_GPIO_WritePin(MOTOR_AIN1_PORT, MOTOR_AIN1_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(MOTOR_AIN2_PORT, MOTOR_AIN2_PIN, GPIO_PIN_RESET);
    }

    // --- 步骤 C：右轮方向控制与死区补偿 ---
    if (right_speed > 0) {
        HAL_GPIO_WritePin(MOTOR_BIN1_PORT, MOTOR_BIN1_PIN, GPIO_PIN_SET);
        HAL_GPIO_WritePin(MOTOR_BIN2_PORT, MOTOR_BIN2_PIN, GPIO_PIN_RESET);
        if (right_speed < MOTOR_DEAD_ZONE) right_speed = MOTOR_DEAD_ZONE;
    } 
    else if (right_speed < 0) {
        HAL_GPIO_WritePin(MOTOR_BIN1_PORT, MOTOR_BIN1_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(MOTOR_BIN2_PORT, MOTOR_BIN2_PIN, GPIO_PIN_SET);
        right_speed = -right_speed;
        if (right_speed < MOTOR_DEAD_ZONE) right_speed = MOTOR_DEAD_ZONE;
    } 
    else {
        HAL_GPIO_WritePin(MOTOR_BIN1_PORT, MOTOR_BIN1_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(MOTOR_BIN2_PORT, MOTOR_BIN2_PIN, GPIO_PIN_RESET);
    }

    // --- 步骤 D：将速度输出给 PWM 寄存器 ---
	  // 注意：CubeMX里我们把周期设为了 99。这里的速度刚好是 0-100，直接塞进去就是对应的占空比！
    float lv = left_speed  * LEFT_TRIM;
    float rv = right_speed * RIGHT_TRIM;
    if (lv > 100.0f) lv = 100.0f;
    if (rv > 100.0f) rv = 100.0f;
    __HAL_TIM_SET_COMPARE(MOTOR_PWM_TIM, MOTOR_PWMA_CH, (uint32_t)lv);
    __HAL_TIM_SET_COMPARE(MOTOR_PWM_TIM, MOTOR_PWMB_CH, (uint32_t)rv);
}

// 3. 紧急刹车
void Motor_Stop(void)
{
    /* TB6612 短路刹车：IN1=IN2=1 且 PWM 占空比 100% */
    HAL_GPIO_WritePin(MOTOR_AIN1_PORT, MOTOR_AIN1_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(MOTOR_AIN2_PORT, MOTOR_AIN2_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(MOTOR_BIN1_PORT, MOTOR_BIN1_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(MOTOR_BIN2_PORT, MOTOR_BIN2_PIN, GPIO_PIN_SET);

    /* ARR=99，所以 100 就是 100% 占空比 */
    __HAL_TIM_SET_COMPARE(MOTOR_PWM_TIM, MOTOR_PWMA_CH, 100);
    __HAL_TIM_SET_COMPARE(MOTOR_PWM_TIM, MOTOR_PWMB_CH, 100);
}
