#include "app_indicator.h"

// ================= 引脚宏定义 =================
// 假设 LED 接在 PB1，低电平点亮（根据你们画图清单，通常低电平亮）
#define LED_PORT        GPIOB
#define LED_PIN         GPIO_PIN_1
#define LED_ON()        HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_RESET)
#define LED_OFF()       HAL_GPIO_WritePin(LED_PORT, LED_PIN, GPIO_PIN_SET)

// 假设蜂鸣器接在 PE0，高电平触发（有源蜂鸣器）
#define BEEP_PORT       GPIOE
#define BEEP_PIN        GPIO_PIN_0

/* BEEP_ENABLE = 0：完全禁用蜂鸣器（硬件异常或比赛静音时用）
 *                 此时 BEEP_ON / BEEP_OFF 都编译成空操作，PE0 不再被驱动
 * BEEP_ENABLE = 1：正常使用蜂鸣器 */
#define BEEP_ENABLE     0

#if BEEP_ENABLE
#define BEEP_ON()       HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_SET)
#define BEEP_OFF()      HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET)
#else
#define BEEP_ON()       do { } while (0)
#define BEEP_OFF()      do { } while (0)
#endif

// ================= 内部变量 =================
static uint32_t beep_end_tick = 0; // 记录蜂鸣器应该关闭的时间点

// ================= 函数实现 =================

void Indicator_Init(void) {
    LED_OFF();
    BEEP_OFF();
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
