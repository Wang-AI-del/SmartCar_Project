#include "app_indicator.h"

// ================= 引脚宏定义 =================
// 假设 LED 接在 PB1，低电平点亮（根据你们画图清单，通常低电平亮）
#define LED_PORT        GPIOB
#define LED_PIN         GPIO_PIN_1
#define LED_ON()        HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET)
#define LED_OFF()       HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_SET)

// 蜂鸣器接在 PE0（TMB12A05 有源蜂鸣器，经 Q1/S8050 驱动）
#define BEEP_PORT       GPIOE
#define BEEP_PIN        GPIO_PIN_0

/* ================= 蜂鸣器极性 / 使能 选择 =================
 * BEEP_MODE = 0：PE0 强制输出低（等于原始代码的上电状态）
 * BEEP_MODE = 1：高电平有效（NPN，基极经 R5 接 PE0）
 * BEEP_MODE = 2：低电平有效（写高即静音）
 * BEEP_MODE = 3：把 PE0 改成"高阻输入 + 下拉"，彻底不驱动三极管
 *                —— 不需要焊接的最后一招，用于"引脚漏电/默认电平"类问题
 * ========================================================= */
#define BEEP_MODE       3

#if   BEEP_MODE == 1
#define BEEP_ON()       HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_SET)
#define BEEP_OFF()      HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET)
#elif BEEP_MODE == 2
#define BEEP_ON()       HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET)
#define BEEP_OFF()      HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_SET)
#elif BEEP_MODE == 3
#define BEEP_ON()       do { } while (0)
#define BEEP_OFF()      do { } while (0)
#else
#define BEEP_ON()       HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET)
#define BEEP_OFF()      HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET)
#endif

// ================= 内部变量 =================
static uint32_t beep_end_tick = 0; // 记录蜂鸣器应该关闭的时间点

// ================= 函数实现 =================

void Indicator_Init(void) {
    LED_OFF();

#if BEEP_MODE == 3
    /* 把 PE0 从"推挽输出"改成"高阻输入 + 下拉"：
     * 引脚不再对外输出任何电平，三极管基极被内部下拉电阻钳到地，
     * 只要 Q1 本身是好的，蜂鸣器就一定截止。
     * 不需要焊接，是最温和的一招。 */
    {
        GPIO_InitTypeDef g = {0};
        g.Pin  = BEEP_PIN;
        g.Mode = GPIO_MODE_INPUT;
        g.Pull = GPIO_PULLDOWN;
        HAL_GPIO_Init(BEEP_PORT, &g);
    }
#else
    BEEP_OFF();
#endif

    beep_end_tick = 0;
}

void Indicator_LedOn(void) {
    LED_ON();
}

void Indicator_LedOff(void) {
    LED_OFF();
}

// 核心魔法：非阻塞蜂鸣器触发
void Indicator_Beep(uint16_t time_ms) {
    BEEP_ON(); // 马上响
    // 记录下“当前时间 + 需要响的时间”
    beep_end_tick = HAL_GetTick() + time_ms; 
}

// 核心魔法：后台守卫（需要放在 while(1) 里或 10ms 定时器里无限调用）
void Indicator_Task(void) {
    // 如果现在的时间 已经超过了 该关闭的时间点，并且蜂鸣器还在响
    if (beep_end_tick != 0) {
        // 处理 32 位无符号整型的时间溢出反转问题（大厂标准写法）
        if ((int32_t)(HAL_GetTick() - beep_end_tick) >= 0) {
            BEEP_OFF();     // 关掉蜂鸣器
            beep_end_tick = 0; // 清零标志位
        }
    }
}
