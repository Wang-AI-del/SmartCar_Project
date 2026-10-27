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

// 核心运行函数（放在 main.c 的 while(1) 中调用）
void App_Run(void);

#endif
