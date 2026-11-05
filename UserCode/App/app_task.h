#ifndef __APP_TASK_H
#define __APP_TASK_H

#include "main.h"

/* 
 * 主任务与状态机模块
 * 负责人：王书宁
 * 功能：统筹所有模块，实现路径状态机与任务调度
 */

// 系统任务状态枚举（可后续增加）
typedef enum {
    TASK_STOP = 0,
    TASK_L,   
    TASK_X,   
    TASK_DEBUG
} CarTask_t;

// 初始化任务（按键、声光等）
void App_Init(void);

// 核心运行函数（放在 main.c 的 while(1) 中调用，每 10ms 一次）
void App_Run(void);

// 设置路线（附加题用）：legs 内容是 'L' / 'X'，n 是腿数
// 例如 char legs[3] = {'L','X','L'}; App_SetRouteLegs(legs, 3);
void App_SetRouteLegs(const uint8_t *legs, uint8_t n);

// 处理一条串口/蓝牙命令（由 App_Run 内部调用，也可供其它地方复用）
// 支持：L / X / LXL / S(start) / T(stop) / M<l>,<r> / ?
void App_Command(const char *cmd);

// 把当前状态转成一句人能看懂的文字，用于串口打印
// 例："RUN S0 STR" / "DONE S3 -" / "FAULT S1 ARC"
const char *App_GetStateText(void);

#endif
