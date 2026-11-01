#include "line_sensor.h"

/*
 * 红外循迹模块（临时占位版）
 * 负责人：陈宇航
 *
 * ⚠️ 当前是占位实现，只保证工程能编译：
 *    Line_GetError()  永远返回 0（"在正中间"）
 *    Line_IsOnLine()  永远返回 0（"脱线"）
 *
 * 真正的算法（白底标定 + 加权重心）由陈宇航实现，直接替换本文件即可。
 * 接口约定见 line_sensor.h。
 */

/* 初始化 + 白底标定（占位） */
void Line_Init(void)
{
    /* 真实现：上电时采样 20 次取平均，记录 8 路的白底值 */
}

/* 每 10ms 刷新一次（占位） */
void Line_Update(void)
{
    /* 真实现：算黑度 d[i]、加权重心 pos、脱线判断 */
}

/* 偏差值（占位） */
float Line_GetError(void)
{
    return 0.0f;                 /* 0 = 正中间 */
}

/* 是否在线（占位） */
uint8_t Line_IsOnLine(void)
{
    return 0;                    /* 0 = 脱线（状态机会立刻结束弧道） */
}
