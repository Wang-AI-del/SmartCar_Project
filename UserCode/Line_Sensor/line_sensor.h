#ifndef __LINE_SENSOR_H
#define __LINE_SENSOR_H

#include "main.h"

/* 
 * 红外循迹模块
 * 负责人：陈宇航
 * 功能：读取8路红外ADC数据，计算小车偏离黑线的偏差
 */

// 初始化循迹模块（如果有数组清零等操作可放这里）
void Line_Init(void);

// 获取当前的黑线偏差值
// 约定返回值：负数代表偏左，正数代表偏右，0代表在正中央
float Line_GetError(void);

// 判断是否检测到特殊标记（如十字路口、起止线ABCD点）
// 约定返回值：1代表检测到十字/全黑，0代表正常在直线上
uint8_t Line_IsIntersection(void);

#endif
