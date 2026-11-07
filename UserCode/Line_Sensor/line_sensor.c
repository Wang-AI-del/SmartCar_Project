#include "line_sensor.h"
#include "adc.h"
#include "bsp_uart.h"

//============================================================
//红外循迹模块（8路灰度传感器）
//负责人：陈宇航
//
//实现分四步：
//1.上电标定：每路都记住自己"对着白纸"时的读数，存进s_white[]
//2.算黑度：dark=当前读数-白底读数（比白纸暗了多少）
//3.算重心：pos=Σ(下标×黑度)/Σ黑度，落在0~7之间
//4.算偏差：error=pos-3.5，负=线偏左，正=线偏右
//
//接口约定见line_sensor.h
//============================================================


//----------------宏定义----------------

#define LS_NUM            8 //探头数量
#define LS_WHITE_SAMPLES  32 //白底采样轮数（32个样本取平均）
#define LS_SAMPLE_GAP_MS  1 //每轮之间的间隔，单位ms
#define LS_STARTUP_DELAY  1500 //上电后留给"把车摆到白纸上"的时间，单位ms

#define LS_MID            3.5f //8路的几何中心下标：(0+7)/2
/* 8 路黑度总和阈值。
 * 原来 300 比噪声还低：对比度只有 300 码时，归一化放大 3.85 倍，
 * 8 路噪声之和最坏可达 460，白底上 on 一直为 1，
 * 导致弧道段永远不结束、出弯无法触发。 */
#define LS_DARK_TH        700
/* 辅助判据：只要有一路真正压到黑线（d 很大），
 * 即使总和不够也算在线。避免“线只压到一路”时误判脱线。 */
#define LS_DARK_MAX       500
#define LS_BLACK_REF      3960 //黑线的典型读数，用来当"满量程"；换黑线材质要重测
#define LS_DARK_FULL      1000 //归一化后的满量程
#define LS_LPF_ALPHA      0.3f//一阶滞后滤波系数

//----------------模块内部变量----------------

static uint32_t s_white[8]; //8路各自的白底值，上电标定得到
static uint16_t s_calib_ok=0; //标定是否成功：0=不可用，1=可用
static float   s_error; //上一次算出的偏差，专供Line_GetError()读
static uint8_t s_on_line; //上一次是否在线，专供Line_IsOnLine()读
static uint16_t s_dark[8]; //每一路的黑度（归一化后0~1000），只供调试查看


//----------------初始化+白底标定----------------
//流程：等1.5秒→采32轮求平均→校验合理性→通过才盖章
void Line_Init(void)
{
    //先等1.5秒，让人有时间把车平放到白纸上（八路都不能压到黑线）
    HAL_Delay(LS_STARTUP_DELAY);

    //8路各自的累加和。必须是uint32_t：32轮×最大4095远超16位范围
    uint32_t sum[LS_NUM]={0};

    //最小值/最大值，用来判断这次标定靠不靠谱
    //初值取最大S值"（vmin取最大、vmax取最小），这样第一次比较必然成立
    uint16_t vmin=0xFFFF;
    uint16_t vmax=0;
    int i,n;

    //第一段：采32轮，每轮把8路各累加一次
    //每轮之间延时1ms，是为了让32个样本互相独立
    //（不延时的话32轮总共只要几十微秒，比DMA刷一轮还快，读到的是同一份数据）
    for(i=0;i<LS_WHITE_SAMPLES;i++)
    {
        for(n=0;n<LS_NUM;n++)
        {
            sum[n]+=adc_dma_buf[n]; //adc_dma_buf由adc.c的DMA持续刷新，这里只读
        }
        HAL_Delay(LS_SAMPLE_GAP_MS);
    }

    //第二段：求平均得到白底值，同时统计8路里的最小值和最大值
    for(i=0;i<8;i++)
    {
        s_white[i]=sum[i]/LS_WHITE_SAMPLES; //这一路的白底
        if (s_white[i]<vmin) vmin=s_white[i]; //记录最小
        if (s_white[i]>vmax) vmax=s_white[i]; //记录最大
    }

    //第三段：合法性校验。三个条件任意成立一个，就判这次标定失败
    //vmin<200：某一路读数接近0，探头贴地/短路了
    //vmax>3900：某一路顶到满量程，探头浮空、没接好或者对着空气
    //span>800：8路之间差得太多，说明有探头坏了，或者上电时压在黑线上
    if (vmin < 200 || vmax > 3900 || (vmax - vmin) > 1200)
    {
        s_calib_ok = 0; //明确标记"不可用"
        //打印失败原因，便于串口定位：min最小值、max最大值、span极差
        printf("LINE INIT FAIL  min=%u max=%u span=%u\r\n",
               (unsigned)vmin, (unsigned)vmax, (unsigned)(vmax - vmin));
        return; //直接退出，下面打印白底那行不会执行
    }

    //打印8路白底值供核对。8个数应彼此接近
    printf("%d %d %d %d %d %d %d %d\r\n",s_white[0],s_white[1],s_white[2],s_white[3],s_white[4],s_white[5],s_white[6],s_white[7]);

    s_calib_ok=1; //全部走完才盖章，这是唯一"授权模块开始工作"的地方
}


//只往s_error/s_on_line这两个缓存变量里写，别的地方只读它们
void Line_Update(void)
{
    //入口第一件事先看状态：没标定成功就直接报脱线
    if (!s_calib_ok)
    {
        s_error=LINE_ERROR_OFFLINE;
        s_on_line=0;
        return;
    }

    //sum_dark：8路黑度总和（分母，也代表"强度"）
    //sum_pos：(下标×黑度)的和（分子，位置加权后的总和）
    //两个都必须uint32_t：sum_pos最大7×4095×8≈23万，16位装不下
    uint32_t sum_dark=0;
    uint32_t sum_pos=0;
    uint32_t dmax=0;      /* 单路最大黑度，用于辅助判据 */

    for(int i=0;i<LS_NUM;i++)
    {
        //两边都先转成int再相减。
        //不转的话是无符号运算，0-5会变成43亿这种天文数字，而不是-5
		int w=(int)s_white[i]; //这一路的白底
        int d=(int)adc_dma_buf[i]-w;
        int span=LS_BLACK_REF-w; //这一路的满量程=黑线读数-白底读数
		
		if (span<100) span=100;
        if (d<0) d=0; //噪声导致的负黑度按0处理
        if (d>span) d=span; //超过黑线读数按满量程算，防止归一化后大于1000
		
		d=d*LS_DARK_FULL/span;
        s_dark[i]=(uint16_t)d;    //存下来，调试时能看到哪一路看到黑线
        if ((uint32_t)d > dmax) dmax = (uint32_t)d;
        sum_dark+=(uint32_t)d; //累加强度
        sum_pos+=(uint32_t)(i*d); //累加"第几路×这一路有多黑"
    }

    //总和不够、且没有任何一路真正压到线，才判脱线
    if (sum_dark < LS_DARK_TH && dmax < LS_DARK_MAX)
    {
        s_error=LINE_ERROR_OFFLINE;
        s_on_line=0;
        return; //必须return，否则下面会除0
    }

    //加权重心：除以强度总和得到0~7的位置，再减中心3.5变成偏差
    //两个(float)强转不能省：uint32_t直接相除是整数除法，小数会被整个砍掉，
    //位置只能得到0、1、2这种整数，分辨率退化成8mm，车会一格一格地抖
    float pos = (float)sum_pos / (float)sum_dark;

#if LINE_DIR_INVERT
    /* 探头阵列装反 180°：把序号镜像回来，再算偏差 */
    float raw = LS_MID - pos;
#else
    float raw = pos - LS_MID;
#endif

    //一阶低通滤波：新值占30%，上一拍占70%，专门压单帧抖动
	if(!s_on_line)s_error=raw;
    //刚从脱线恢复的第一帧不滤波，直接采信本拍，
    //否则要从99.0按30%的速度爬回来，前几拍全是假的
    s_error=(1-LS_LPF_ALPHA)*s_error+LS_LPF_ALPHA*raw;

    s_on_line=1; //走到这里说明在线，且偏差有效
}


//负=线偏左，正=线偏右
//只搬运s_error，不在这里重新读ADC——计算只在Line_Update里做
float Line_GetError(void)
{
    return s_error; //0=正中间，99.0=脱线
}


//标定位：是否在线
uint8_t Line_IsOnLine(void)
{
    return s_on_line; //0=脱线，1=在线
}


//标定是否成功
//没有串口/蓝牙时，上层靠它决定是否允许发车；0 表示这次上电白底没标定成功
uint8_t Line_IsReady(void)
{
    return s_calib_ok; //0=标定失败，1=可用
}


//----------------对外接口：某一路的黑度（调试用）----------------
//返回归一化后的黑度 0~1000，0=白底，1000=黑线满量程
//下标 0~7 从左到右，对应 D1~D8；越界返回 0
uint16_t Line_GetDark(uint8_t i)
{
    return (i < 8) ? s_dark[i] : 0;
}
