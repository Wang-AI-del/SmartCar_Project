#ifndef __INDICATOR_H
#define __INDICATOR_H

#include "main.h"

/*
 * 声光提示模块
 * 负责人：王书宁
 * 功能：控制蜂鸣器和LED
 */
void Indicator_Init(void);
void Indicator_Beep(uint16_t time_ms);
void Indicator_LedOn(void);
void Indicator_LedOff(void);
void Indicator_Task(void);

#endif
