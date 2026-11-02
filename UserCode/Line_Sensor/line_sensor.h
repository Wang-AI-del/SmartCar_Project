#ifndef __LINE_SENSOR_H
#define __LINE_SENSOR_H

#include "main.h"

//============================================================
//红外循迹模块（8路灰度传感器）
//负责人：陈宇航
//功能：读取8路红外ADC，计算小车相对黑线的偏差
//
//硬件：8路模拟量模块→adc_dma_buf[0..7]
//引脚顺序PC0 PC1 PC2 PC3 PC4 PC5 PA2 PA3
//这个数组由adc.c里的DMA自动刷新，本模块只读不写
//
//调用顺序：
//1.上电调一次Line_Init()←调用时车必须在白底上，八路都不能压黑线
//2.每10ms调Line_Update()←放在main的10ms定拍块里、App_Run()之前
//3.其它模块随时读Line_GetError()/Line_IsOnLine()
//============================================================


//脱线时Line_GetError()返回的值
//99.0是个不可能出现的真实偏差（真值只在-3.5~+3.5），专门拿来做"无效"标记
#define LINE_ERROR_OFFLINE   99.0f


//初始化+白底标定
//内部先阻塞1.5秒给人摆车，再采样约32ms，总共约1.6秒
//必须在"白底/赛道无黑线处"调用，否则白底值记错，后面全错
//标定失败不会卡死，只是s_calib_ok保持0，模块会一直报脱线
void    Line_Init(void);


//刷新一次黑度、重心、在线状态
//必须每10ms调用，并且要在App_Run()之前调（PD要用最新的偏差）
void    Line_Update(void);


//获取偏差
//负数=线偏左，正数=线偏右，0=正中间
//范围约-3.5~+3.5（单位：探头序号，间距约8mm）
//脱线时返回LINE_ERROR_OFFLINE（99.0），调用方要先判这个再拿去打舵
float   Line_GetError(void);


//是否压在线（黑线）上：1=在线，0=脱线
uint8_t Line_IsOnLine(void);


#endif
