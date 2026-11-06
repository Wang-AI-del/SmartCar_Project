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
 * BEEP_MODE = 0：完全禁用，PE0 不被驱动（比赛静音时用）
 * BEEP_MODE = 1：高电平有效（PE0 高 -> 基极导通 -> 响）
 * BEEP_MODE = 2：低电平有效（低电平触发模块，或 PNP 管驱动）
 *
 * 现在是面包板方案，选 2：
 *   江科大配套的有源蜂鸣器，低电平触发。
 *   接法 VCC->3.3V、GND->GND、IO->PE0。
 *   模块板上自带三极管和限流电阻，不用再外接三极管。
 *
 * 换回原板（Q1 是 S8050 NPN，R5 从 PE0 接基极，发射极接地）
 * 时必须改回 1，否则变成上电常响、该响时不响。
 *
 * 红线：模块 VCC 只能接 3.3V。接 5V 就是用 5V 去打 PE0，
 *       电流会经引脚内部 ESD 二极管倒灌进 3.3V 轨，可能烧口。
 * ========================================================= */
#define BEEP_MODE       2

#if   BEEP_MODE == 1
#define BEEP_ON()       HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_SET)
#define BEEP_OFF()      HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET)
#elif BEEP_MODE == 2
#define BEEP_ON()       HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_RESET)
#define BEEP_OFF()      HAL_GPIO_WritePin(BEEP_PORT, BEEP_PIN, GPIO_PIN_SET)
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
