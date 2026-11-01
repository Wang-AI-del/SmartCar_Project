#ifndef __LINE_SENSOR_H
#define __LINE_SENSOR_H

#include "main.h"

/*
 * 红外循迹模块
 * 负责人：陈宇航
 * 功能：读取 8 路红外 ADC，计算小车相对黑线的偏差
 *
 * 硬件：8 路模拟量模块 → adc_dma_buf[0..7]
 *       （PC0 PC1 PC2 PC3 PC4 PC5 PA2 PA3，由 adc.c 的 DMA 自动刷新）
 *
 * 调用顺序：
 *   1. 初始化阶段调 Line_Init()        ← 上电时车必须在白底上
 *   2. 每 10ms 调一次 Line_Update()
 *   3. 其它模块随时读 Line_GetError() / Line_IsOnLine()
 */

/* 脱线时 Line_GetError() 的返回值 */
#define LINE_ERROR_OFFLINE   99.0f

/* 初始化 + 白底标定
 * ⚠️ 必须在“白底/赛道无黑线处”调用，否则标定值错
 * 内部多次采样取平均，约耗时 100ms */
void    Line_Init(void);

/* 刷新一次计算结果，必须每 10ms 调用
 * 放在 main 的 10ms 定拍块里、App_Run() 之前 */
void    Line_Update(void);

/* 获取偏差
 * 负数 = 线偏左，正数 = 线偏右，0 = 正中间
 * 范围约 -3.5 ~ +3.5（单位：探头序号，间距约 8mm）
 * 脱线时返回 LINE_ERROR_OFFLINE */
float   Line_GetError(void);

/* 是否压在线（黑线）上：1 = 在线，0 = 脱线 */
uint8_t Line_IsOnLine(void);

#endif
