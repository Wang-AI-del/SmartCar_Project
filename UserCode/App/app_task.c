#include "app_task.h"
#include <math.h>
#include "motor.h"
#include "line_sensor.h"
#include "imu.h"
#include "app_indicator.h"
#include "bsp_bt.h"
#include <stdio.h>
#include <stdlib.h>      /* strtol */

/* =========================================================================
 *  可调参数区（全部需要实测确定，先给经验初值）
 * ========================================================================= */

#define BASE_SPEED        80       /* 直道基础速度 0~100 */
#define ARC_SPEED         55       /* 弧道基础速度：35 太慢，提到 55 */
#define SPEED_MIN         15       /* 单轮最低速度：降到 15，内轮可以更慢，转得更急 */

#define TURN_MAX          32.0f    /* 循迹转向差速上限 */
#define CORR_MAX          25.0f    /* 航向保持差速上限 */

#define KP_LINE           50.0f    /* 循迹 比例 */
#define KD_LINE            15.0f    /* 循迹 微分 */

#define KP_YAW             1.5f    /* 航向 比例（每度差速） */
#define KD_YAW             0.2f    /* 航向 微分 */

#define ARC_LOST_TICKS     8       /* 连续几拍检测不到线 = 弧线结束：8 拍=80ms，弧道中途偶发丢线不会误切段 */
#define ARC_ACQUIRE_MS  1500       /* 弧线入口多久没找到线 = 故障（原 5000 太远，车会冲出去） */
#define ARC_MIN_MS       300       /* 入弧后至少停留这么久，才允许判"弧线结束" */
#define ARC_SEARCH_SPEED  40.0f    /* 入弧搜索阶段速度：40，向 55 过渡不至于突变 */
#define ARC_SEARCH_TURN    6.0f    /* 搜索阶段转向修正上限 */
#define ARC_SEARCH_DEADBAND 15.0f  /* 搜索阶段航向死区：偏差小于 15° 不修正 */

/* 弧内循迹 PD 使用的偏差符号：
 *   +1.0f = 与 Line_GetError() 同号
 *   -1.0f = 取反（入弯方向对、但弧内跟随方向相反时用）
 * 注意：只影响弧内 PD，不影响串口打印的 err=、也不影响入弯方向。 */
#define LINE_TRACK_SIGN   (-1.0f)
#define ARC_SOFT_MS      250       /* 刚压上线的前 250ms 做转向软启动 */

/* ---- 弧道「停车对准」----
 * 压上黑线后先停一下，等滤波收敛、读到稳定偏差，
 * 再用低速 + 大增益一边往前一边把偏差拉回 0，
 * 等偏差连续多久都很小，才提速进入正常循迹。 */
#define ARC_ALIGN_STOP_MS  200     /* 压线后先停多久 */
#define ARC_ALIGN_SPEED    18.0f   /* 对准阶段的前进速度 */
#define ARC_ALIGN_KP       26.0f   /* 对准阶段增益（比正常循迹大） */
#define ARC_ALIGN_TOL       0.6f   /* 偏差小于它就算对准 */
#define ARC_ALIGN_HOLD_MS  120     /* 连续对准多久才提速 */
#define ARC_ALIGN_MAX_MS  1200     /* 对准阶段最长多久，超时强行进入循迹 */

/* ---- 角度积分：用陀螺仪给弧道加一个几何约束 ----
 * 进弯时（停车对准开始那一刻）记下基准航向，
 * 弧内每拍算「已转过多少度」，转到 ARC_EXIT_DEG 就认为弧道结束，
 * 不再只依赖“丢线拍数”。
 * 180° 和 −180° 在环形角度上是同一个方向，所以取绝对值就行。 */
/* ---- 入线时的姿态调整（原地转向）----
 * 压线后停车，量出车头相对直道航向的偏差，
 * 然后以陀螺仪为反馈原地转到正（闭环，不需标定系数）。 */
#define ARC_ENTRY_TOL_DEG   3.0f   /* 航向偏差小于 3° 就不转 */
#define ARC_ROT_SPEED      22.0f   /* 原地旋转的轮速 */
#define ARC_ROT_MAX_MS      600    /* 单次旋转最长多久，超时强制进入对准 */
#define ARC_ROT_SKIP_DEG   18.0f   /* 偏差超过这个角度就不硬掰：
                                    * 斜线进弧时本来就有约 30° 的几何夹角，
                                    * 那不是车摆歪了，硬掰反而更远 */

#define ARC_EXIT_DEG      165.0f   /* 转过这么多度就认为弧道结束（留 15° 余量） */
#define CORR_MS           400      /* 出弧后多久内做航向纠正 */
#define CORR_SPEED        45       /* 纠正期间的速度上限 */
#define CORR_KP_MUL       2.5f     /* 纠正期间的 KP_YAW 倍数 */
#define ARC_SOFT_TURN    15.0f     /* 软启动期间的差速上限 */

#define LAP_TOTAL          1       /* 跑几圈：先 1 圈，跑稳后改 4 */

/* ---------------- 是否自动发车 ----------------
 * AUTO_START_ENABLE = 1：复位后倒计时自动启动（没按键、没蓝牙时用）
 * AUTO_START_ENABLE = 0：等按键或蓝牙命令启动（现在有蓝牙，用 S 命令启动）
 * 蓝牙命令：S 启动 / T 急停 / L 选L / X 选X / ? 查状态 / M40,40 手动驱动
 * ---------------------------------------------------------------------- */
#define AUTO_START_ENABLE    0
#define AUTO_START_DELAY_MS  3000   /* 自动模式下：每秒滴一声，滴完就走 */

/* =========================================================================
 *  路线表
 *  每段只有两种：直道（靠 yaw 保持） / 弧道（靠循迹）
 * ========================================================================= */

typedef enum
{
    SEG_STRAIGHT = 0,              /* 直道：param = 持续时间 ms */
    SEG_ARC                        /* 弧道：param = 脱线确认拍数 */
} SegType_t;

typedef struct
{
    SegType_t type;
    uint16_t  param;
    int16_t   turn_deg;   /* 出弯后目标航向 = 基准 + 本值 */
    int16_t   exit_deg;   /* 转过这么多度就算弧道结束（直道填 0） */
} Segment_t;

/* L 路线：A→B→C→D→A */
static const Segment_t ROUTE_L[] =
{
    { SEG_STRAIGHT, 8000,    0,   0 },        /* A→B 约 140cm */
    { SEG_ARC,      ARC_LOST_TICKS, 180, 165 }, /* B→C 相切半圆，物理转 180° */
    { SEG_STRAIGHT, 8000,    0,   0 },        /* C→D */
    { SEG_ARC,      ARC_LOST_TICKS, 180, 165 }  /* D→A */
};

/* X 路线：A→C→B→D→A */
/* X 路线（8 字）：A→C→B→D→A
 * 两条对角线在场地中间交叉，两次经过有黑线的圆弧，轨迹成“8”字。
 *
 * 斜线长度按考核地图算：
 *   长直边 = 220 − 2×40（两端各扣掉半径 40 的圆弧）= 140 cm
 *   两竖向间距 = 80 cm
 *   对角线 = √(140² + 80²) ≈ 161 cm
 *
 * 时间按 L 路线实测比例折算（同一台车、同一速度）：
 *   140 cm ↔ 7500 ms   →   161 cm ↔ 7500 × 161 ÷ 140 ≈ 8600 ms
 * 弧道段不看时间，由“连续 ARC_LOST_TICKS 拍丢线”结束。 */
static const Segment_t ROUTE_X[] =
{
    { SEG_STRAIGHT, 10000,    0,   0 },         /* A→C 斜线 161cm */
    { SEG_ARC,      ARC_LOST_TICKS,  120, 215 },/* C→B：斜线以 29.7° 切入，累积转角约 210°，出弯判据 215 */
    { SEG_STRAIGHT, 10000,    0,   0 },         /* B→D 斜线 161cm */
    { SEG_ARC,      ARC_LOST_TICKS, -120, 215 } /* D→A：对称 */
};

#define SEGS_PER_LEG   4
#define ROUTE_MAX_SEGS 16          /* 最多拼 4 条腿，附加题 3 条够用 */

static Segment_t        route_buf[ROUTE_MAX_SEGS];
static const Segment_t *route     = ROUTE_L;
static uint8_t          route_len = 0;

/* =========================================================================
 *  状态机状态
 * ========================================================================= */

typedef enum
{
    ST_IDLE = 0,                   /* 等待按键 */
    ST_RUN,                        /* 执行路线 */
    ST_DONE,                       /* 全程完成 */
    ST_FAULT                       /* 异常 */
} AppState_t;

static AppState_t st = ST_IDLE;

static uint8_t  seg_idx    = 0;    /* 当前段号 */
static uint32_t seg_t0     = 0;    /* 当前段开始时间 */
static float    seg_yaw    = 0.0f; /* 直道目标航向（进段时锁定） */
static uint8_t  lost_cnt   = 0;    /* 弧道脱线连续计数 */
static uint8_t  arc_seen   = 0;    /* 本弧段是否已经压到线 */
static float    last_line  = 0.0f; /* 循迹上一次误差 */
static float    last_turn  = 0.0f; /* 循迹上一次转向量 */
static float    last_yerr  = 0.0f; /* 航向上一次误差 */
static uint8_t  fault_rpt  = 0;    /* 故障是否已提示 */
static uint8_t  lap_cnt    = 0;    /* 已完成的圈数 */

/* 手动驱动模式（串口 M 命令用，标定/测试） */
static uint8_t  manual_mode = 0;
static int16_t  man_l = 0;
static int16_t  man_r = 0;

/* 自动发车 / 标定失败报警 */
#if AUTO_START_ENABLE
static uint8_t  auto_state = 0;      /* 0=未开始 1=倒计时中 2=已启动 */
static uint32_t auto_t0    = 0;
static uint8_t  auto_beep  = 0xFF;
#endif
static uint8_t  calib_fail_reported = 0;   /* 标定失败只报警一次 */
static uint8_t  arc_prev_on = 0;           /* 上一拍的"在线"状态，用于进出线边沿检测 */
static uint32_t arc_in_tick = 0;           /* 本段刚压上线的时刻（用于软启动） */
static float    arc_entry_yaw = 0.0f;
static float    arc_accum     = 0.0f;   /* 弧道累积转角（不回绕，单调累加） */
static float    arc_last_yaw  = 0.0f;   /* 上一拍的航向 */      /* 进入弧道时的航向，用来算出弧后的目标航向 */

/* 弧道子阶段：搜索 → 停车 → 对准 → 循迹 */
typedef enum
{
    ARC_SUB_SEARCH = 0,
    ARC_SUB_STOP,
    ARC_SUB_ROTATE_IN,   /* 入线：原地转向，把车头扳回直道航向 */
    ARC_SUB_ALIGN,
    ARC_SUB_FOLLOW
} ArcSub_t;

static ArcSub_t arc_sub    = ARC_SUB_SEARCH;
static uint32_t arc_sub_t0 = 0;
static uint16_t arc_hold_ms = 0;

/* 标定失败是否发声：1=响一次（默认），0=完全不响 */
#define LINE_FAIL_ALARM   1

/* =========================================================================
 *  内部工具
 * ========================================================================= */

/* 脱线判断：直接问循迹模块 */
static uint8_t Line_On(void)
{
    return Line_IsOnLine();
}

/* 按键扫描：每 10ms 调用一次，返回 1 表示"刚按下" */
static uint8_t Btn_Scan(void)
{
    static uint8_t last = 0;
    static uint8_t cnt  = 0;

    uint8_t now = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1) == GPIO_PIN_RESET) ? 1 : 0;

    if (now == last)
    {
        if (cnt < 6) cnt++;
    }
    else
    {
        cnt  = 0;
        last = now;
    }

    if (cnt == 3) return now;      /* 连续 3 拍稳定，产生一次边沿 */
    return 0;
}

/* 限幅 */
static float Clampf(float v, float lo, float hi)
{
    if (v > hi) return hi;
    if (v < lo) return lo;
    return v;
}

/* =========================================================================
 *  段调度
 * ========================================================================= */

static void Seg_Begin(void);

static void Seg_Next(void)
{
    /* 段切换的声音统一放到 Seg_Begin() 里按新段类型发，这里不再响 */
    seg_idx++;

    if (route == 0 || seg_idx >= route_len)
    {
        lap_cnt++;

        if (lap_cnt < LAP_TOTAL)
        {
            seg_idx = 0;
            Seg_Begin();               /* 直接开始下一圈，不停车 */
            return;
        }

        st = ST_DONE;
        Motor_Stop();
        Indicator_LedOff();
        Indicator_Beep(500);
        printf("[DONE] all segments done, laps=%d\r\n", (int)lap_cnt);
        return;
    }

    Seg_Begin();
}

static void Seg_Begin(void)
{
    const Segment_t *s = &route[seg_idx];

    st        = ST_RUN;
    seg_t0    = HAL_GetTick();
    lost_cnt  = 0;
    arc_seen  = 0;
    arc_prev_on = 0;          /* 每段开始时复位进出线边沿标志 */
    arc_in_tick = 0;
    arc_sub      = ARC_SUB_SEARCH;
    arc_sub_t0   = 0;
    arc_accum    = 0.0f;
    arc_last_yaw = IMU_GetYaw();
    arc_hold_ms = 0;
    last_line = 0.0f;
    last_turn = 0.0f;
    last_yerr = 0.0f;

    if (s->type == SEG_STRAIGHT)
    {
        /* 直道的目标航向：
         * • 第一段或上一段不是弧道 → 以当前实际航向为准；
         * • 刚从弧道出来 → 用「入弧航向 + 该弧应转角度」，
         *   而不是直接采信当前航向。
         *   否则弧道里少转的那几度会被当成正确方向保留下来，
         *   直道就会斜着跑。用名义角度作为目标，弧后的 yaw 闭环
         *   才会把残余误差主动纠回来。 */
        if (seg_idx > 0 && route[seg_idx - 1].type == SEG_ARC)
        {
            float y = arc_entry_yaw + (float)route[seg_idx - 1].turn_deg;
            while (y >  180.0f) y -= 360.0f;
            while (y < -180.0f) y += 360.0f;
            seg_yaw = y;
        }
        else
        {
            seg_yaw = IMU_GetYaw();
        }
    }
    else
    {
        arc_entry_yaw = IMU_GetYaw();   /* 入弧：记下此刻航向 */
    }

    /* ---- 段切换提示音（用时长区分，非阻塞）----
     * 第 0 段          ：长响 300ms —— 发车
     * 进入弧道（ARC）   ：短响  80ms —— 嘀（进弯）
     * 回到直道（出弯）  ：中响 250ms —— 嘀——（出弯）
     * 靠听就能知道车走到哪一段，调车时不用一直盯串口。 */
    if (seg_idx == 0)
        Indicator_Beep(300);                  /* 发车 */
    else if (s->type == SEG_ARC)
        Indicator_Beep(80);                   /* 进弯道：短促一声 */
    else
        Indicator_Beep(250);                  /* 出弯道：较长一声 */

    printf("[SEG] begin #%d  %s  param=%d  yaw=%.1f\r\n",
           (int)seg_idx,
           (s->type == SEG_STRAIGHT) ? "STRAIGHT" : "ARC",
           (int)s->param,
           (double)seg_yaw);
}

/* =========================================================================
 *  直道：航向闭环（IMU yaw 反馈）
 * ========================================================================= */

static void Run_Straight(void)
{
    const Segment_t *s = &route[seg_idx];

    float err = seg_yaw - IMU_GetYaw();

    while (err >  180.0f) err -= 360.0f;
    while (err < -180.0f) err += 360.0f;

    float d   = err - last_yerr;
    last_yerr = err;

    /* ---- 出弧后的航向回正 ----
     * 刚从弧道出来时，车头往往差几度到十几度。
     * 前 CORR_MS 内用 2.5 倍的 KP_YAW 快速把车头扳正，
     * 并且限速到 CORR_SPEED，不让它带着弯冲出去。 */
    float  kp   = KP_YAW;
    int16_t spd = BASE_SPEED;

    if (seg_idx > 0 && route[seg_idx - 1].type == SEG_ARC &&
        HAL_GetTick() - seg_t0 < CORR_MS)
    {
        kp  = KP_YAW * CORR_KP_MUL;
        spd = CORR_SPEED;
    }

    float corr = kp * err + KD_YAW * d;
    corr = Clampf(corr, -CORR_MAX, CORR_MAX);

    int16_t l = (int16_t)(spd - corr);
    int16_t r = (int16_t)(spd + corr);

    if (l < SPEED_MIN) l = SPEED_MIN;
    if (r < SPEED_MIN) r = SPEED_MIN;

    Motor_SetSpeed(l, r);

    if (HAL_GetTick() - seg_t0 >= s->param)
        Seg_Next();
}

/* =========================================================================
 *  弧道：循迹闭环（红外偏差反馈）
 * ========================================================================= */

static void Run_Arc(void)
{
    const Segment_t *s = &route[seg_idx];
    uint8_t on_now = Line_On();

    /* ---- 角度累积：每拍记增量，不回绕 ----
     * 用回绕后的绝对值判断会出错：
     * X 路线总转角约 210°，超过 180° 后符号会翻，
     * 导致在 3/4 处就误判出弯。 */
    {
        float dyaw = IMU_GetYaw() - arc_last_yaw;
        while (dyaw >  180.0f) dyaw -= 360.0f;
        while (dyaw < -180.0f) dyaw += 360.0f;
        arc_accum   += dyaw;
        arc_last_yaw = IMU_GetYaw();
    }

    /* ---- 进出黑线的提示音（边沿触发：只在状态变化的那一拍响）----
     * 进线：120ms（嘀）
     * 出线：60ms（更短一声，表示丢线）
     * 期间同时打一行串口，方便对照录音和日志。 */
    if (on_now != arc_prev_on)
    {
        arc_prev_on = on_now;

        if (on_now)
        {
            arc_in_tick = HAL_GetTick();
            Indicator_Beep(120);
            printf("[LINE] IN  #%d err=%.2f\r\n",
                   (int)seg_idx, (double)Line_GetError());
        }
        else
        {
            Indicator_Beep(60);
            printf("[LINE] OUT #%d\r\n", (int)seg_idx);
        }
    }

    /* ============ 出弯主判据：角度积分 ============
     * 必须放在 if(!on_now) 之前。
     * 半圆黑线走到头时 on 会先掉 0；若这块放在丢线分支后面，
     * 它永远不会被执行，出弯只能等“连续 8 拍丢线”。
     * arc_seen 守卫：只有真正压过线之后才允许按角度出弯。 */
    if (arc_seen && s->exit_deg > 0)
    {
        if (fabsf(arc_accum) >= (float)s->exit_deg)
        {
            printf("[ARC] exit accum=%.1f  exit_deg=%d  target=%d\r\n",
                   (double)arc_accum, (int)s->exit_deg, (int)s->turn_deg);
            Seg_Next();
            return;
        }
    }

    /* ============ 弧道四个子阶段：搜索 → 停车 → 对准 → 循迹 ============ */

    /* ---- 阶段 0：搜索（还没压到线）---- */
    if (arc_sub == ARC_SUB_SEARCH)
    {
        if (!on_now)
        {
            if (HAL_GetTick() - seg_t0 > ARC_ACQUIRE_MS)
            {
                printf("[FAULT] ARC #%d no line within %d ms\r\n",
                       (int)seg_idx, (int)ARC_ACQUIRE_MS);
                st = ST_FAULT;
                return;
            }

            /* 沿直道航向直行（带 15° 死区），速度降到搜索速度 */
            {
                float yerr = seg_yaw - IMU_GetYaw();
                while (yerr >  180.0f) yerr -= 360.0f;
                while (yerr < -180.0f) yerr += 360.0f;
                if (yerr < ARC_SEARCH_DEADBAND && yerr > -ARC_SEARCH_DEADBAND)
                    yerr = 0.0f;

                float ycorr = KP_YAW * yerr;
                if (ycorr >  ARC_SEARCH_TURN) ycorr =  ARC_SEARCH_TURN;
                if (ycorr < -ARC_SEARCH_TURN) ycorr = -ARC_SEARCH_TURN;

                Motor_SetSpeed((int16_t)(ARC_SEARCH_SPEED + ycorr),
                               (int16_t)(ARC_SEARCH_SPEED - ycorr));
            }
            return;
        }

        /* 压上线了：先停车，让滤波收敛、读稳偏差 */
        arc_sub    = ARC_SUB_STOP;
        arc_sub_t0 = HAL_GetTick();
        arc_seen   = 1;
        Motor_Stop();
        printf("[ARC] stop & align, err=%.2f\r\n", (double)Line_GetError());
        return;
    }

    /* ---- 阶段 1：停车读稳 ---- */
    if (arc_sub == ARC_SUB_STOP)
    {
        Motor_Stop();
        if (HAL_GetTick() - arc_sub_t0 >= ARC_ALIGN_STOP_MS)
        {
            /* 停车后记录基准航向：此刻车是静止的，
             * 读到的 yaw 最干净，用它当 180° 的起点 */
            arc_entry_yaw = IMU_GetYaw();
            arc_accum     = 0.0f;          /* 基准建立的那一刻开始累加 */
            arc_last_yaw  = IMU_GetYaw();

            {
                float hdg = IMU_GetYaw() - seg_yaw;
                while (hdg >  180.0f) hdg -= 360.0f;
                while (hdg < -180.0f) hdg += 360.0f;
                printf("[ARC] base yaw=%.1f  entry-hdg=%.1f\r\n",
                       (double)arc_entry_yaw, (double)hdg);
            }

            arc_sub    = ARC_SUB_ROTATE_IN;
            arc_sub_t0 = HAL_GetTick();
            arc_hold_ms = 0;
            last_line  = LINE_TRACK_SIGN * Line_GetError();
            last_turn  = 0.0f;
        }
        return;
    }

    /* ---- 阶段 1.5：原地转向，把车头掰回直道航向 ----
     * 用陀螺仪闭环：差多少度就转到差不多少为止，不依赖"每度多少毫秒"的标定。
     * 方向沿用 Run_Straight 已验证的约定：
     *   需要增大 yaw（逆时针） → 左轮慢、右轮快
     *   需要减小 yaw（顺时针） → 左轮快、右轮慢
     * 原地转向时线可能离开探头视野，此阶段不判在线。 */
    if (arc_sub == ARC_SUB_ROTATE_IN)
    {
        float hdg = IMU_GetYaw() - seg_yaw;
        while (hdg >  180.0f) hdg -= 360.0f;
        while (hdg < -180.0f) hdg += 360.0f;

        if (fabsf(hdg) > ARC_ROT_SKIP_DEG)
        {
            /* 偏差过大：多半是斜线进弧的几何夹角，交给循迹去掰 */
            printf("[ARC] skip rotate, hdg=%.1f (geo)\r\n", (double)hdg);
            arc_sub    = ARC_SUB_ALIGN;
            arc_sub_t0 = HAL_GetTick();
            arc_hold_ms = 0;
            last_line  = LINE_TRACK_SIGN * Line_GetError();
            last_turn  = 0.0f;
            Motor_Stop();
            return;
        }

        if (fabsf(hdg) < ARC_ENTRY_TOL_DEG ||
            HAL_GetTick() - arc_sub_t0 > ARC_ROT_MAX_MS)
        {
            printf("[ARC] entry-aligned hdg=%.1f\r\n", (double)hdg);
            arc_sub    = ARC_SUB_ALIGN;
            arc_sub_t0 = HAL_GetTick();
            arc_hold_ms = 0;
            last_line  = LINE_TRACK_SIGN * Line_GetError();
            last_turn  = 0.0f;
            Motor_Stop();
            return;
        }

        if (hdg > 0.0f)   /* 车头偏逆时针 → 顺时针转回来 */
            Motor_SetSpeed((int16_t)ARC_ROT_SPEED, -(int16_t)ARC_ROT_SPEED);
        else              /* 车头偏顺时针 → 逆时针转回来 */
            Motor_SetSpeed(-(int16_t)ARC_ROT_SPEED, (int16_t)ARC_ROT_SPEED);
        return;
    }

    /* ---- 阶段 2：低速对准（边走边把偏差拉回 0）---- */
    if (arc_sub == ARC_SUB_ALIGN)
    {
        if (!on_now)                       /* 对准途中丢线：退回搜索 */
        {
            arc_sub = ARC_SUB_SEARCH;
            seg_t0  = HAL_GetTick();       /* 重新计时，避免立刻判故障 */
            return;
        }

        {
            float e = LINE_TRACK_SIGN * Line_GetError();
            float t = ARC_ALIGN_KP * e;
            t = Clampf(t, -TURN_MAX, TURN_MAX);

            Motor_SetSpeed((int16_t)(ARC_ALIGN_SPEED + t),
                           (int16_t)(ARC_ALIGN_SPEED - t));

            if (e < ARC_ALIGN_TOL && e > -ARC_ALIGN_TOL)
                arc_hold_ms += 10;
            else
                arc_hold_ms = 0;

            last_line = e;
            last_turn = t;

            if (arc_hold_ms >= ARC_ALIGN_HOLD_MS ||
                HAL_GetTick() - arc_sub_t0 > ARC_ALIGN_MAX_MS)
            {
                arc_sub     = ARC_SUB_FOLLOW;
                arc_in_tick = 0;           /* 关掉软启动，直接全增益 */
                printf("[ARC] aligned, err=%.2f\r\n", (double)e);
            }
        }
        return;
    }

    /* ---- 阶段 3：正常循迹（下面就是原来的逻辑）---- */

    if (!on_now)
    {
        if (!arc_seen)
        {
            /* 还没压上线：保持直行，超时判故障
             * ARC_ACQUIRE_MS 取得小一点，车不会在找不到线时一路冲出去 */
            if (HAL_GetTick() - seg_t0 > ARC_ACQUIRE_MS)
            {
                printf("[FAULT] ARC #%d no line within %d ms\r\n",
                       (int)seg_idx, (int)ARC_ACQUIRE_MS);
                st = ST_FAULT;
                return;
            }
            /* 搜索阶段：沿直道锁定的航向继续走，并降到 ARC_SEARCH_SPEED，
             * 既不漂方向，也给探头留出看到黑线的时间 */
            {
                float yerr = seg_yaw - IMU_GetYaw();
                while (yerr >  180.0f) yerr -= 360.0f;
                while (yerr < -180.0f) yerr += 360.0f;

                /* 航向死区：直道的纯 P 控制会留下几度稳态误差，
                 * 如果直接拿它去修正，车在还没看到黑线时就开始慢慢画弧。
                 * 这里只有偏差超过 ARC_SEARCH_DEADBAND 才管，
                 * 小偏差一律当 0，保证搜索阶段真的走直线。 */
                if (yerr < ARC_SEARCH_DEADBAND && yerr > -ARC_SEARCH_DEADBAND)
                    yerr = 0.0f;

                float ycorr = KP_YAW * yerr;
                if (ycorr >  ARC_SEARCH_TURN) ycorr =  ARC_SEARCH_TURN;
                if (ycorr < -ARC_SEARCH_TURN) ycorr = -ARC_SEARCH_TURN;

                Motor_SetSpeed((int16_t)(ARC_SEARCH_SPEED + ycorr),
                               (int16_t)(ARC_SEARCH_SPEED - ycorr));
            }
            return;
        }

        /* ---- 入弧后的最短停留保护 ----
         * 从直道切入弧道时，车往往是以小夹角"擦"到线，
         * 探头扫过一两路就立刻又离线。若不加保护，3 拍（30ms）后
         * 就会被误判为"弧道走完了"，直接跳到下一段直道。
         * 这里要求入弧满 ARC_MIN_MS 之后，才允许开始数脱线拍数。 */
        if (HAL_GetTick() - seg_t0 < ARC_MIN_MS)
        {
            int16_t l2 = (int16_t)(ARC_SPEED + last_turn);
            int16_t r2 = (int16_t)(ARC_SPEED - last_turn);
            if (l2 < SPEED_MIN) l2 = SPEED_MIN;
            if (r2 < SPEED_MIN) r2 = SPEED_MIN;
            Motor_SetSpeed(l2, r2);
            return;
        }

        /* 压过线又丢了：连续 N 拍 + 角度守卫才认定弧线结束。
         * 角度守卫：没转到 exit_deg−30° 之前，丢线不算结束。
         * 斜线进弧时车会摆动， on 会短暂丢失，
         * 不加守卫就会在进弧不久就被误判为“弧道走完”。 */
        if (++lost_cnt >= s->param)
        {
            /* 用累积转角（不回绕）判，避免超过 180° 后符号翻转 */
            if (fabsf(arc_accum) >= (float)s->exit_deg - 30.0f)
            {
                printf("[ARC-CHK] #%d lost_cnt=%d accum=%.1f, jump\r\n",
                       (int)seg_idx, (int)lost_cnt, (double)arc_accum);
                Seg_Next();
                return;
            }
            lost_cnt = s->param;   /* 持住计数，下一拍继续判角度 */
            return;
        }

        /* 脱线期间保持上一拍转向量，别急停 */
        int16_t l = (int16_t)(ARC_SPEED + last_turn);
        int16_t r = (int16_t)(ARC_SPEED - last_turn);
        if (l < SPEED_MIN) l = SPEED_MIN;
        if (r < SPEED_MIN) r = SPEED_MIN;
        Motor_SetSpeed(l, r);
        return;
    }

    arc_seen = 1;
    lost_cnt = 0;

    float err  = LINE_TRACK_SIGN * Line_GetError();   /* 弧内 PD 用的偏差（可单独取反） */
    float turn = KP_LINE * err + KD_LINE * (err - last_line);

    last_line = err;
    last_turn = turn;

    turn = Clampf(turn, -TURN_MAX, TURN_MAX);

    /* ---- 入弧软启动 ----
     * 刚压上线时，线往往只扫到最边上一路，err 直接到 ±3.5，
     * 算出来的转向会被打满，车头一下甩出去。
     * 这里在压线后的前 ARC_SOFT_MS 内把差速限在 ARC_SOFT_TURN，
     * 等车头被拉正、线进入阵列中间后再恢复正常增益。 */
    if (arc_in_tick != 0 && HAL_GetTick() - arc_in_tick < ARC_SOFT_MS)
    {
        if (turn >  ARC_SOFT_TURN) turn =  ARC_SOFT_TURN;
        if (turn < -ARC_SOFT_TURN) turn = -ARC_SOFT_TURN;
    }

    int16_t l = (int16_t)(ARC_SPEED + turn);
    int16_t r = (int16_t)(ARC_SPEED - turn);

    if (l < SPEED_MIN) l = SPEED_MIN;
    if (r < SPEED_MIN) r = SPEED_MIN;

    Motor_SetSpeed(l, r);
}

/* =========================================================================
 *  对外接口
 * ========================================================================= */

/* 附加题用：拼装 L / X 路线
 * legs 内容为 'L' 或 'X'，n 为腿数；例如 "LXL" 表示 L→X→L */
void App_SetRouteLegs(const uint8_t *legs, uint8_t n)
{
    route_len = 0;

    for (uint8_t i = 0; i < n; i++)
    {
        const Segment_t *src = (legs[i] == 'X') ? ROUTE_X : ROUTE_L;

        if (route_len + SEGS_PER_LEG > ROUTE_MAX_SEGS) break;

        for (uint8_t k = 0; k < SEGS_PER_LEG; k++)
            route_buf[route_len++] = src[k];
    }

    if (route_len > 0) route = route_buf;
}

/* =========================================================================
 *  串口 / 蓝牙命令解析
 * ========================================================================= */

/* 把 "L" / "X" / "LXL" 解析成腿数组，返回腿数；非法字符返回 0 */
static uint8_t ParseLegs(const char *s, uint8_t *legs, uint8_t max)
{
    uint8_t n = 0;

    while (*s && n < max)
    {
        char c = *s++;

        if (c >= 'a' && c <= 'z') c = (char)(c - 32);   /* 转大写 */

        if (c != 'L' && c != 'X') return 0;

        legs[n++] = (uint8_t)c;
    }

    return n;
}

void App_Command(const char *cmd)
{
    char buf[64];                 /* 状态行约 40 字节，32 会截断 */

    if (cmd == 0 || cmd[0] == '\0') return;

    /* ---- ? 查询状态 ---- */
    if (cmd[0] == '?')
    {
        snprintf(buf, sizeof(buf), "ST=%d SEG=%d LAP=%d YAW=%.1f ERR=%.1f MAN=%d\r\n",
                 (int)st, (int)seg_idx, (int)lap_cnt,
                 IMU_GetYaw(), Line_GetError(), (int)manual_mode);
        Bt_SendString(buf);
        return;
    }

    /* ---- T 急停 ---- */
    if (cmd[0] == 'T' || cmd[0] == 't')
    {
        manual_mode = 0;
        Motor_Stop();
        st = ST_IDLE;
        Indicator_LedOff();
        Bt_SendString("STOP\r\n");
        return;
    }

    /* ---- M<左>,<右> 手动驱动，例如 M40,40 ----
     * 分隔符宽容：英文逗号、中文逗号（，）、空格都能识别。
     * 手机上很容易打出全角逗号，原来的 sscanf("%d,%d") 会直接失败。 */
    if (cmd[0] == 'M' || cmd[0] == 'm')
    {
        char *p   = (char *)cmd + 1;
        char *end = 0;
        long  l, r;

        l = strtol(p, &end, 10);
        if (end == p)
        {
            Bt_SendString("ERR: use M<l>,<r>\r\n");
            return;
        }

        p = end;
        while (*p != '\0' && !((*p >= '0' && *p <= '9') || *p == '-' || *p == '+'))
            p++;                       /* 跳过任意分隔符 */

        r = strtol(p, &end, 10);
        if (end == p)
        {
            Bt_SendString("ERR: use M<l>,<r>\r\n");
            return;
        }

        man_l = (int16_t)l;
        man_r = (int16_t)r;
        manual_mode = 1;

        {
            char ack[44];
            snprintf(ack, sizeof(ack), "MANUAL L=%d R=%d\r\n", (int)man_l, (int)man_r);
            Bt_SendString(ack);
        }
        return;
    }

    /* ---- S 启动 ---- */
    if (cmd[0] == 'S' || cmd[0] == 's')
    {
        if (st == ST_IDLE)
        {
            manual_mode = 0;
            seg_idx   = 0;
            lap_cnt   = 0;
            fault_rpt = 0;
            Indicator_LedOn();
            Indicator_Beep(100);
            Seg_Begin();
            Bt_SendString("START\r\n");
        }
        else
        {
            Bt_SendString("BUSY\r\n");
        }
        return;
    }

    /* ---- 其余当作路线：L / X / LXL / XLX ---- */
    {
        uint8_t legs[4];
        uint8_t n = ParseLegs(cmd, legs, 4);

        if (n > 0)
        {
            App_SetRouteLegs(legs, n);
            snprintf(buf, sizeof(buf), "ROUTE %s (%d leg)\r\n", cmd, (int)n);
            Bt_SendString(buf);
        }
        else
        {
            Bt_SendString("ERR: unknown cmd\r\n");
        }
    }
}

void App_Init(void)
{
    Line_Init();

    route     = ROUTE_L;
    route_len = SEGS_PER_LEG;

    st        = ST_IDLE;
    seg_idx   = 0;
    lost_cnt  = 0;
    arc_seen  = 0;
    arc_prev_on = 0;          /* 每段开始时复位进出线边沿标志 */
    arc_in_tick = 0;
    last_line = 0.0f;
    last_turn = 0.0f;
    last_yerr = 0.0f;
    fault_rpt = 0;
    lap_cnt   = 0;

    manual_mode = 0;
    man_l = 0;
    man_r = 0;

    Motor_Stop();
}

void App_Run(void)
{
    char line[24];

    /* ① 先处理串口/蓝牙命令（一次可以取多条） */
    while (Bt_GetLine(line, (uint8_t)sizeof(line)))
        App_Command(line);

    /* ② 手动模式优先级最高，直接输出速度 */
    if (manual_mode)
    {
        Motor_SetSpeed(man_l, man_r);
        return;
    }

    uint8_t btn = Btn_Scan();

    switch (st)
    {
    case ST_IDLE:
        Motor_Stop();

        /* ---- 白底标定是否成功 ----
         * 成功（Line_IsReady()==1）：完全不发声。
         * 失败（Line_IsReady()==0）：只在第一次发现失败时响一次（300 ms），
         *   之后不再重复，避免长时间嘀嘀嘀。
         * 需要彻底静音时把 LINE_FAIL_ALARM 改成 0。 */
#if LINE_FAIL_ALARM
        if (!Line_IsReady())
        {
            if (!calib_fail_reported)          /* 只响一次 */
            {
                calib_fail_reported = 1;
                Indicator_Beep(300);
                printf("[ALARM] line calibration failed, run open-loop\r\n");
            }
        }
        else if (calib_fail_reported)
        {
            calib_fail_reported = 0;           /* 恢复正常后复位标志 */
        }
#else
        (void)calib_fail_reported;
#endif

#if AUTO_START_ENABLE
        /* ---- 自动发车：每秒滴一声倒计时，滴完立刻走 ---- */
        if (auto_state == 0)
        {
            auto_state = 1;
            auto_t0    = HAL_GetTick();
            auto_beep  = 0xFF;
        }

        if (auto_state == 1)
        {
            uint32_t el  = HAL_GetTick() - auto_t0;
            uint8_t  sec = (uint8_t)(el / 1000);

            if (el < AUTO_START_DELAY_MS && sec != auto_beep)
            {
                auto_beep = sec;
                Indicator_Beep(80);
                printf("[COUNT] %d\r\n", (int)(AUTO_START_DELAY_MS / 1000 - sec));
            }

            if (el >= AUTO_START_DELAY_MS)
            {
                auto_state = 2;
                seg_idx    = 0;
                lap_cnt    = 0;
                fault_rpt  = 0;
                Indicator_LedOn();
                Indicator_Beep(300);
                printf("[GO] start running\r\n");
                Seg_Begin();
            }
            break;
        }
#endif

        if (btn)
        {
            seg_idx   = 0;
            lap_cnt   = 0;
            fault_rpt = 0;
            Indicator_LedOn();
            Indicator_Beep(100);
            Seg_Begin();
        }
        break;

    case ST_RUN:
        if (route[seg_idx].type == SEG_STRAIGHT) Run_Straight();
        else                                     Run_Arc();
        break;

    case ST_DONE:
        Motor_Stop();
        break;

    case ST_FAULT:
        Motor_Stop();
        if (!fault_rpt)
        {
            fault_rpt = 1;
            Indicator_LedOff();
            Indicator_Beep(1000);
        }
        break;

    default:
        st = ST_IDLE;
        break;
    }
}

/* 把状态转成一句话，供串口/蓝牙打印 */
const char *App_GetStateText(void)
{
    static char s[24];
    const char *stn = "?";
    const char *tp  = "-";

    switch (st)
    {
    case ST_IDLE:  stn = "IDLE";  break;
    case ST_RUN:   stn = "RUN";   break;
    case ST_DONE:  stn = "DONE";  break;
    case ST_FAULT: stn = "FAULT"; break;
    default:       stn = "?";     break;
    }

    if (route != 0 && seg_idx < route_len)
        tp = (route[seg_idx].type == SEG_STRAIGHT) ? "STR" : "ARC";

    snprintf(s, sizeof(s), "%s S%d %s", stn, (int)seg_idx, tp);
    return s;
}
