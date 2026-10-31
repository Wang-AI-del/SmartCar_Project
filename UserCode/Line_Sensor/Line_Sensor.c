#include "line_sensor.h"

// line_sensor.c 最前面加
void Line_Init(void) {
    // 占位：以后陈宇航在这里做 ADC 初始化、数组清零
}

// 占位函数1：获取偏差
float Line_GetError(void) {
    return 0.0f; // 假装在正中间，没有偏差
}

// 占位函数2：判断是否到十字路口
uint8_t Line_IsIntersection(void) {
    return 0; // 假装没看到十字
}
