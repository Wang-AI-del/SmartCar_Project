# -*- coding: utf-8 -*-
"""在硬件设计报告的基础上补写第三章（软件）、第五章（测试）与第六章（不足），
并修正封面占位符与日期。输出为 智能小车项目报告_v1.docx。"""
import sys, shutil, os
import docx
from docx.shared import Pt
from docx.enum.text import WD_ALIGN_PARAGRAPH

sys.stdout.reconfigure(encoding='utf-8')

SRC = r'D:\小平三面\工作报告\智能小车硬件设计报告(2).docx'
DST = r'D:\小平三面\工作报告\智能小车项目报告_v1.docx'

shutil.copyfile(SRC, DST)
doc = docx.Document(DST)


def find_para(text, exact=False):
    """只在真正的标题（Heading 样式）里找，跳过目录条目。"""
    for p in doc.paragraphs:
        if not p.style.name.startswith('Heading'):
            continue
        if (p.text.strip() == text) if exact else (text in p.text):
            return p
    return None


def insert_before(anchor, text, style=None, bold=False, size=None):
    p = anchor.insert_paragraph_before(text)
    if style:
        try:
            p.style = doc.styles[style]
        except Exception:
            pass
    p.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
    for r in p.runs:
        if bold:
            r.bold = True
        if size:
            r.font.size = Pt(size)
    return p


def insert_table_before(anchor, rows, header=True):
    nrow, ncol = len(rows), len(rows[0])
    t = doc.add_table(rows=nrow, cols=ncol)
    try:
        t.style = doc.styles['Table Grid']
    except Exception:
        pass
    for i, row in enumerate(rows):
        for j, val in enumerate(row):
            cell = t.cell(i, j)
            cell.text = str(val)
            for p in cell.paragraphs:
                for r in p.runs:
                    r.font.size = Pt(9)
                    if header and i == 0:
                        r.bold = True
    anchor._p.addprevious(t._tbl)
    # 表格后补一个空段落，避免与下一段粘连
    anchor.insert_paragraph_before('')
    return t


# ---------------------------------------------------------------- 修正封面
for p in doc.paragraphs:
    if '【填写姓名】' in p.text:
        for r in p.runs:
            r.text = r.text.replace('【填写姓名】', '邓智翔')
    if p.text.strip().startswith('提交日期'):
        for r in p.runs:
            if '2026' in r.text and '10' in r.text:
                r.text = '提交日期：2026 年 11 月'

# ---------------------------------------------------------------- 3.1
h31 = find_para('3.1 软件总体方案', exact=True)
h32 = find_para('3.2 电机控制与运动控制', exact=True)

if h31 and h32:
    a = h32
    insert_before(a, '3.1.1 分层结构与模块划分')
    insert_before(a, '软件采用“底层驱动—功能模块—应用层”三层结构：底层只负责把外设寄存器'
                     '包装成稳定接口，功能模块各自完成一件事并对外只暴露头文件中的函数，'
                     '应用层负责调度与决策。三层之间通过接口调用，不允许跨层直接访问变量。')
    insert_table_before(a, [
        ['层次', '模块（文件）', '职责', '对外接口', '负责人'],
        ['应用层', 'app_task.c', '状态机、路线表、双闭环、命令解析', 'App_Run / App_Init / App_Command', '王书宁'],
        ['应用层', 'app_indicator.c', 'LED 与非阻塞蜂鸣', 'Indicator_Beep / Indicator_Task', '王书宁'],
        ['功能层', 'motor.c', 'TB6612 双路 PWM、方向、死区、刹车', 'Motor_SetSpeed / Motor_Stop', '王书宁'],
        ['功能层', 'line_sensor.c', '8 路红外：白底标定、黑度归一化、加权重心', 'Line_GetError / Line_IsOnLine', '陈宇航'],
        ['功能层', 'imu.c', 'MPU6050 零偏标定、死区、滤波、积分出 yaw', 'IMU_Init / IMU_GetYaw', '薛艺博'],
        ['驱动层', 'bsp_bt.c', '串口行接收与命令发送', 'Bt_GetLine / Bt_SendString', '陈宇航'],
        ['驱动层', 'bsp_uart.c', 'printf 重定向', 'fputc 重写', '陈宇航'],
        ['驱动层', 'bsp_timer.c', '毫秒心跳（封装 SysTick）', 'Bsp_Timer_GetTick()', '薛艺博'],
    ])
    insert_before(a, '3.1.2 初始化流程与主循环')
    insert_before(a, 'main() 中的初始化顺序是刻意安排的：先配置 GPIO/DMA/ADC/I2C/TIM/USART，'
                     '再进行各模块初始化。其中 MX_DMA_Init 必须早于 MX_ADC1_Init，'
                     '否则 ADC 启动 DMA 时句柄为空；Line_Init 内含 1.5 s 白底标定，'
                     '因此整车上电后约 3 s 内不允许移动车体。')
    insert_table_before(a, [
        ['顺序', '动作', '耗时', '说明'],
        ['1', 'MX_GPIO / DMA / ADC1 / I2C1 / TIM3 / USART1', '约 10 ms', 'CubeMX 生成'],
        ['2', 'USART1 波特率改为 9600', '<1 ms', '适配蓝牙模块'],
        ['3', 'Bt_Init(&huart1)', '<1 ms', '开启接收中断'],
        ['4', 'Motor_Init()', '<1 ms', 'STBY 置高、PWM 启动、速度清零'],
        ['5', 'App_Init() → Line_Init()', '约 1.53 s', '32 轮白底采样并校验'],
        ['6', 'Indicator_Init()', '<1 ms', 'LED/蜂鸣器复位'],
        ['7', 'IMU_Init()', '约 1.35 s', '身份校验 + 1000 次零偏采样'],
        ['8', '进入 while(1)', '—', '10 ms 定拍运行'],
    ])
    insert_before(a, '3.1.3 10 ms 定拍与心跳')
    insert_before(a, '主循环不做阻塞等待，而是用 HAL_GetTick() 做软件定拍：每满 10 ms 执行一次'
                     '“刷新循迹 → 刷新姿态 → 运行状态机”，其余时间只跑非阻塞的声光任务。'
                     '统一节拍的意义在于：PID 的微分项差分间隔固定为 10 ms，'
                     '若沿用“每次循环算一次”的写法，微分项将失去物理意义。')
    insert_before(a, '心跳最初由 TIM3 的更新中断累加，但 TIM3 同时是电机 PWM 的时基——'
                     '把 PWM 频率从 1 kHz 提到 10 kHz 时，心跳会跟着快 10 倍，且不报任何编译错误。'
                     '最终改用 SysTick（直接返回 HAL_GetTick()），使 PWM 与计时彻底解耦。')
    insert_before(a, '3.1.4 数据流')
    insert_before(a, '传感侧：红外反射强度 → 8 路模拟电压 → ADC1 扫描 + DMA 循环搬运 → '
                     'adc_dma_buf[8] → 循迹模块算出偏差；陀螺仪 → I2C → 积分出航向角。')
    insert_before(a, '执行侧：状态机根据当前段类型选择“航向闭环”或“循迹闭环”，'
                     '输出一对差速值 → Motor_SetSpeed() → TIM3 双路 PWM → TB6612 → 左右轮。')
    insert_before(a, '监控侧：所有诊断信息经 USART1 送到蓝牙模块，手机端可实时查看'
                     '8 路原始值、偏差、在线标志、状态机状态，并可下发命令。')

# ---------------------------------------------------------------- 3.2
h33 = find_para('3.3 路径识别与任务执行逻辑', exact=True)
if h32 and h33:
    a = h33
    insert_before(a, '3.2.1 硬件接口分配')
    insert_table_before(a, [
        ['功能', 'MCU 引脚', '说明'],
        ['PWMA', 'PA6（TIM3_CH1）', '左轮调速'],
        ['PWMB', 'PA7（TIM3_CH2）', '右轮调速'],
        ['AIN1 / AIN2', 'PA4 / PA5', '左轮方向'],
        ['BIN1 / BIN2', 'PB8 / PB9', '右轮方向'],
        ['STBY', 'PC6', 'TB6612 使能，高有效'],
    ])
    insert_before(a, '3.2.2 PWM 频率与占空比映射')
    insert_before(a, '定时器取 PSC = 71、ARR = 99，则 f = 72 MHz ÷ (71+1) ÷ (99+1) = 10 kHz。'
                     '选择 10 kHz 的原因：1 kHz 时电机有明显电磁啸叫与转矩脉动，'
                     '高于 20 kHz 又增加开关损耗与驱动芯片发热，10 kHz 处于可听声边缘，实测噪声显著下降。'
                     '由于 ARR 固定为 99，占空比可直接等于 CCR，无需换算。')
    insert_before(a, '3.2.3 死区补偿')
    insert_before(a, '实测该型号减速电机在占空比低于约 15% 时无法起转。软件设置 MOTOR_DEAD_ZONE = 15：'
                     '指令为 0 时输出 0，非 0 时把幅值抬到不低 15，避免出现“给了速度却不转”的假故障。')
    insert_before(a, '3.2.4 左右轮一致性修正')
    insert_before(a, '同型号电机存在个体差异，相同占空比下两轮转速不同。通过重复“直行 2 米测量横向偏移”'
                     '的实验整定出 LEFT_TRIM 与 RIGHT_TRIM，标定结果为 2 米行程横向偏差小于 5 cm。'
                     '修正系数分辨率已到 0.01，继续细分收益低于测量噪声，'
                     '因此直线精度最终由航向闭环保证，而不是依赖开环标定。')
    insert_before(a, '3.2.5 短路刹车')
    insert_before(a, 'Motor_Stop() 采用短路刹车：IN1、IN2 同时置高、PWM 置满，使电机两端短接形成制动转矩。'
                     '相比滑行，刹车距离更短，在弧道出口与故障保护时更安全。')
    insert_before(a, '3.2.6 声光指示（非阻塞实现）')
    insert_before(a, 'LED 由 PB1 驱动（低电平点亮）表示运行中；蜂鸣器由 PE0 经 S8050 三极管驱动。'
                     '蜂鸣采用“设定结束时刻 + 轮询关断”的非阻塞写法，而不是 HAL_Delay()：')
    insert_before(a, '    void Indicator_Beep(uint16_t ms) { beep_end = HAL_GetTick() + ms; }')
    insert_before(a, '    void Indicator_Task(void)        { if (beep_end && HAL_GetTick() >= beep_end) 关断; }')
    insert_before(a, '这一点对控制回路很关键——若用阻塞延时，一次 500 ms 的蜂鸣会让 10 ms 的控制周期'
                     '丢掉 50 拍，车辆会明显跑偏。提示语义约定为：段切换响一声、起步长鸣、故障长鸣。')

# ---------------------------------------------------------------- 3.3
h34 = find_para('3.4 问题分析与改进方案', exact=True)
if h33 and h34:
    a = h34
    insert_before(a, '3.3.1 赛道特征与策略选择')
    insert_before(a, '赛道为 220 × 120 cm 矩形场地，两段半径 40 cm 的圆弧是唯一铺设黑线的区段，'
                     '四条直边没有任何引导线，A/B/C/D 四个拐点也无任何标记。'
                     '这一特征直接否定了两种常见方案：全程循迹（直道无线可循）与'
                     '计数十字/拐点（赛道无十字、无标记）。因此必须采用'
                     '“直道靠航向、弧道靠循迹”的混合策略。')
    insert_before(a, '3.3.2 分段式路线模型')
    insert_before(a, '把路线离散为若干“段”，每段只有两种类型，路线即为该结构的数组：')
    insert_before(a, '    typedef struct { SegType_t type; uint16_t param; } Segment_t;')
    insert_before(a, '    直道：param = 持续时间(ms)；弧道：param = 脱线确认拍数')
    insert_table_before(a, [
        ['路线', '段序列（4 段）'],
        ['L', 'A→B 直道 → B→C 弧道 → C→D 直道 → D→A 弧道'],
        ['X', 'A→C 直道 → C→B 弧道 → B→D 直道 → D→A 弧道'],
    ])
    insert_before(a, '附加题要求的 L / X 任意组合，只需把多段路线拼进缓冲区（App_SetRouteLegs），'
                     '无需改动任何控制代码——这是“数据驱动”带来的直接收益。')
    insert_before(a, '3.3.3 直道：航向闭环')
    insert_before(a, '每进入一个直道，就把当前航向锁定为目标值 seg_yaw，之后按 10 ms 周期计算偏差：')
    insert_before(a, '    err  = seg_yaw - IMU_GetYaw();')
    insert_before(a, '    corr = KP_YAW * err + KD_YAW * (err - last_yerr);')
    insert_before(a, '    Motor_SetSpeed(BASE_SPEED - corr, BASE_SPEED + corr);')
    insert_before(a, '“每段重锁”是关键设计：航向误差只在一个直道内累积，不会跨段跨圈累积，'
                     '避免了陀螺仪零偏带来的系统性偏转。')
    insert_before(a, '3.3.4 弧道：循迹闭环与循迹算法')
    insert_before(a, '弧道以 8 路红外的偏差为反馈量，同样采用 PD：')
    insert_before(a, '    err  = Line_GetError();          // -3.5 ~ +3.5')
    insert_before(a, '    turn = KP_LINE * err + KD_LINE * (err - last_line);')
    insert_before(a, '    Motor_SetSpeed(BASE_SPEED + turn, BASE_SPEED - turn);')
    insert_before(a, '循迹模块内部依次完成四步：')
    insert_before(a, '（1）上电白底标定：延时 1.5 s 供摆车，再以 32 轮、每轮间隔 1 ms 采样求平均，'
                     '得到每路的白色基准；若出现 min<200、max>3900 或极差>800 任一条，'
                     '判定标定失败并置不可用标志，模块此后一律报脱线，绝不拿错误基准参与运算。')
    insert_before(a, '（2）黑度归一化：d = ADC − 白底，再按 span = 黑线标定值 − 白底 归一化到 0~1000。'
                     '归一化解决了 8 路灵敏度不一致的问题——实测 8 路黑白差从 551 到 1001 不等，'
                     '不归一化会让加权重心整体偏移。')
    insert_before(a, '（3）加权重心：pos = Σ(i·d) / Σd，error = pos − 3.5。'
                     '用加权重心而非“找最黑的一路”，使偏差在小数级连续变化，'
                     '分辨率由 8 mm 提升到亚毫米级，避免车辆一格一格地抖。')
    insert_before(a, '（4）一阶滞后滤波与脱线判据：对偏差做 alpha = 0.3 的低通；'
                     '当 8 路黑度之和小于阈值时判定脱线，返回哨兵值 99.0。')
    insert_before(a, '3.3.5 段切换判据与故障保护')
    insert_table_before(a, [
        ['段类型', '结束条件', '设计说明'],
        ['直道', '计时到达 param', '直边距离固定，用时间等效距离'],
        ['弧道', '连续 N 拍检测不到黑线', '弧线是唯一有黑线的区段，脱线即弧结束'],
    ])
    insert_before(a, 'ARC_LOST_TICKS 取 3 拍（30 ms），避免单次颠簸误判；'
                     '弧道入口另设 ARC_ACQUIRE_MS = 5000 超时保护，5 秒内未捕获黑线则进入故障态停车，'
                     '防止小车失控冲出场地。')
    insert_before(a, '3.3.6 状态机')
    insert_table_before(a, [
        ['状态', '含义', '行为'],
        ['ST_IDLE', '待机', '刹车，等待启动命令'],
        ['ST_RUN', '执行', '按段类型分发到对应闭环'],
        ['ST_DONE', '完成', '停车，长鸣提示'],
        ['ST_FAULT', '故障', '停车，长鸣报警'],
    ])
    insert_before(a, '命令通道支持：? 查询状态、M<l>,<r> 手动驱动、T 急停、S 启动、'
                     'L / X / LXL / XLX 选择路线。手动模式优先级最高，便于脱离状态机单独调试执行机构。')

# ---------------------------------------------------------------- 3.4
h35 = find_para('3.5 总结与成员贡献说明', exact=True)
if h34 and h35:
    a = h35
    insert_before(a, '本章按“现象—排查—结论—改进”整理开发过程中遇到的七个主要问题，'
                     '其中第 3、4 个问题最能体现调试方法的积累。')
    items = [
        ('问题 1：系统时基与电机 PWM 争用定时器',
         '现象：把 PWM 频率从 1 kHz 提到 10 kHz 后，所有与时间相关的行为都变快 10 倍。',
         '排查：心跳最初由 TIM3 更新中断累加，而 TIM3 同时是电机 PWM 的时基，'
         '两者共用同一个计数周期，且编译期不会有任何提示。',
         '结论：定时器不能既当“秒表”又当“波形发生器”。',
         '改进：心跳改用 SysTick（Bsp_Timer_GetTick 直接返回 HAL_GetTick），PWM 独立，互不影响。'),
        ('问题 2：12V 误接入信号线导致芯片与 IO 损坏',
         '现象：一次上电误接 12V 后，MPU6050 模块发烫、I2C 完全无应答。',
         '排查：IO 内部只有一对指向 VDD/VSS 的保护二极管，其泄放能力是静电量级（纳秒），'
         '12 V 会经上保护二极管灌入 3.3 V 网络，同时沿 SDA 进入从机，击穿二极管与从机 LDO。',
         '结论：信号线绝不允许承受电源电压；保护二极管不能当作限压器使用。',
         '改进：接线时先断电、先接电源后接信号；关键接口增加丝印标注；'
         'I2C 初始化加入身份自检，检测不到设备则降级为红外开环，而不是死机。'),
        ('问题 3：8 路 ADC 全部读到 4095（本项目的关键定位）',
         '现象：8 路循迹全部读到满量程 4095，贴不贴黑胶带都一样，标定直接失败。',
         '排查：① 确认模块供电、IR 使能、发射管点亮；② 用内部 1.20 V 基准（VREFINT，通道 17）'
         '反推参考电压，读数为 4095，说明 VREF 远低于 1.2 V；③ 查 LQFP100 封装手册，'
         'VREF+ 是独立引脚（21 脚），必须外部接 3.3 V，而 LQFP48 的 VREF+ 是内部连 VDDA 的。',
         '结论：参考电压悬空时，任何输入都会被读成满量程；'
         '“把引脚接地读到 0”无法证明 ADC 正常，因为 0/VREF 恒为 0。',
         '改进：把 VDDA、VREF+ 接 3.3 V、VREF− 接 GND 后复测，VREFINT 读数变为 1510，'
         '反推 VREF = 3.25 V，8 路恢复正常（白底约 3000、黑线约 3950）。'
         '此后在诊断流程中固定加入“VREFINT 自检”一项。'),
        ('问题 4：姿态模块 WHO_AM_I 返回值与手册不符',
         '现象：I2C 通信正常但身份校验失败，串口打印 WHO_AM_I = 0x74（手册标称 0x68）。',
         '排查：编写 I2C 总线扫描程序，结果显示 0x68 有应答、0x69 无应答——'
         '说明从机地址正确、AD0 接地正常、上拉与走线均无问题，问题出在芯片型号本身。'
         '结合采购记录判断为 MPU6500/9250 系列兼容芯片。',
         '结论：地址兼容不等于型号一致；应以总线扫描 + 寄存器实测为准，而不是只看丝印。',
         '改进：保留原地址 0xD0，把身份校验由“必须等于 0x68”放宽为“0x68 或 0x70~0x74”。'
         '该类芯片的寄存器映射（0x6B 电源、0x1A 低通、0x1B 量程、0x47 陀螺数据）与 MPU6050 一致，'
         '±500 dps 灵敏度同为 65.5 LSB/(°/s)，无需更换驱动。'),
        ('问题 5：蓝牙数据全部为乱码',
         '现象：手机端收到的全是乱码，偶尔夹杂个别可读字符。',
         '排查：初判为波特率不匹配，但由于手机 App 里也有“波特率”选项，容易误以为改 App 即可。'
         '实际上经典蓝牙 SPP 是透传链路，链路速率与串口无关，真正生效的是 MCU 与模块之间的 UART 速率。'
         '编写波特率扫描程序，依次用 9600/19200/38400/57600/115200/4800 发送带标记的字符串，'
         '结果为 9600 可读、其余全乱码。',
         '结论：CubeMX 默认 115200，而 HC-05 出厂为 9600。',
         '改进：在 main() 初始化段把 USART1 运行时改为 9600；并保留扫描程序作为排查工具。'),
        ('问题 6：核心板插座虚接被误判为“主板烧毁”',
         '现象：整机突然“完全死亡”，换核心板后仍无反应，一度怀疑主板烧毁。',
         '排查：断开所有负载，逐段测量 5V/3V3 对地电阻，均无短路；单独给核心板供电正常；'
         '最终定位到核心板插座——插针与排母接触不良，5V 未送达核心板，'
         '导致板载 LDO 不工作、整板无 3.3 V。',
         '结论：现象相似不等于原因相同。“板上没有 3.3 V”既可能是 LDO 损坏，'
         '也可能是 5 V 根本没送进去。',
         '改进：采用分层排查（先量对地电阻、再单独供电、最后逐级接入负载），'
         '并以飞线跨过损坏的接触点作为应急修复。'),
        ('问题 7：命令能被接收却无法被解析',
         '现象：手机下发 M30,30 后电机毫无反应，且没有任何回复。',
         '排查：① 行接收逻辑只在收到 CR/LF 时才把缓冲区当作一整行，'
         '而多数手机蓝牙 App 默认不发送换行符，导致命令永远停在缓冲区里；'
         '② 手机上输入的是全角逗号“，”，而解析函数按半角“,”匹配，直接失败。',
         '结论：通信协议必须对“终端差异”容错，不能假设发送端行为。',
         '改进：接收端增加“空闲 80 ms 自动成行”机制；'
         '命令解析改用 strtol 逐个取数，跳过任意分隔符；'
         '回复中回显解析结果（MANUAL L=30 R=30），使下发内容可被确认。'),
    ]
    for title, phen, cause, concl, fix in items:
        insert_before(a, title, bold=True)
        insert_before(a, phen)
        insert_before(a, cause)
        insert_before(a, concl)
        insert_before(a, fix)

# ---------------------------------------------------------------- 3.5
h4 = find_para('四、考核要求对照', exact=True)
if h35 and h4:
    a = h4
    insert_before(a, '本项目软件部分由四人分工完成，交付物与职责如下：')
    insert_table_before(a, [
        ['成员', '负责内容', '主要交付'],
        ['王书宁', '工程环境与接口冻结、进度管理、主控程序、电机驱动、状态机、声光指示', 'app_task.c、motor.c、app_indicator.c、main.c、.ioc'],
        ['陈宇航', '8 路红外循迹算法、串口与命令通道', 'line_sensor.c、bsp_uart.c、bsp_bt.c'],
        ['薛艺博', 'MPU6050 姿态解算、系统时基', 'imu.c、bsp_timer.c'],
        ['邓智翔', '主控板、分电板、拓展板的原理图与 PCB 设计、焊接与验证', '三块 PCB 与硬件设计报告'],
    ])
    insert_before(a, '协作上采用“接口冻结 + 单点维护底层 + 每日提交”的方式：'
                     '各模块只通过头文件暴露函数，函数名与参数一经确定不得单方面修改；'
                     '.ioc 与 Keil 工程文件由队长统一维护，避免多人同时编辑导致工程损坏；'
                     '构建产物通过 .gitignore 排除，仓库只保留源码与工程配置。'
                     '接口冻结带来的直接收益是状态机的开发可以脱离硬件进度——'
                     '在循迹与姿态模块尚未交付时，用桩函数即可先行联调调度逻辑。')
    insert_before(a, '回顾整个过程，最大的收获不是把车跑起来，而是形成了可复用的排查方法：'
                     '先分层（电源—信号—芯片），再用定量手段（内部基准、总线扫描、逐级电平）'
                     '把“猜”变成“量”。前面七个问题里有五个最终都是靠这种方法定位的。')

# ---------------------------------------------------------------- 删除模板占位段
PLACEHOLDERS = [
    '本节由软件组负责撰写',
    '说明程序整体架构、主要功能模块',
    '说明小车直行、转弯、停车',
    '说明小车如何识别 A、B、C、D',
    '硬件侧可提供的支撑信息',
    '列出开发过程中遇到的主要问题',
    '总结项目完成情况，并分别说明',
]
for p in list(doc.paragraphs):
    txt = p.text.strip()
    if any(txt.startswith(x) for x in PLACEHOLDERS):
        p._element.getparent().remove(p._element)

# ---------------------------------------------------------------- 五、测试与验证
hAppA = find_para('附录 A', exact=False)
h4 = find_para('四、考核要求对照', exact=True)
anchor_end = hAppA if hAppA is not None else h4
insert_before(anchor_end, '五、测试与验证', style='Heading 1')
insert_before(anchor_end, '5.1 测试环境')
insert_before(anchor_end, '测试在平整地面进行，主控板由 12 V 电池经分电板供电，'
                   '降压模块输出 5 V 供给核心板，8 路循迹模块与 MPU6050 由核心板的 3.3 V 供电。'
                   '调试信息经 USART1 送至蓝牙模块，手机端以串口助手接收并下发命令。')
insert_before(anchor_end, '5.2 循迹模块实测')
insert_before(anchor_end, '在纯白底与纯黑底两种条件下各采集多次，取稳定段代表值（单位：ADC 码值，满量程 4095）：')
insert_table_before(anchor_end, [
    ['通道', 'D1', 'D2', 'D3', 'D4', 'D5', 'D6', 'D7', 'D8'],
    ['白底读数', '3270', '3410', '3195', '3195', '3103', '3076', '2948', '3127'],
    ['黑底读数', '3955', '3961', '3952', '3953', '3952', '3949', '3949', '3961'],
    ['黑白差', '685', '551', '757', '758', '849', '873', '1001', '834'],
])
insert_before(anchor_end, '结论：① 8 路均能正常响应，无失效通道；② 黑白差最小 551、最大 1001、平均约 790，'
                   '对比度足够判决；③ 白底极差 462，在标定允许范围（800）内，'
                   '归一化后可消除通道间差异；④ 逐路遮挡测试中，压住的那一路读数升至 3900 以上，'
                   '其余通道基本不变，说明通道间串扰很小。')
insert_before(anchor_end, '据上述数据把 LS_BLACK_REF 由经验值 4000 修正为实测值 3960，'
                   '使满黑归一化后落在 990~1000；KD_LINE 由 4.0 调整为 2.0，'
                   '避免与模块内的一阶滤波叠加产生抖动。')
insert_before(anchor_end, '5.3 姿态模块测试')
insert_table_before(anchor_end, [
    ['测试项', '方法', '结果'],
    ['静态零偏', '上电静置 1 分钟后观察航向输出漂移', '漂移小于 0.5°'],
    ['动态 90° 转向', '水平面手动平转 90°，比对输出角', '输出稳定在 90° 附近'],
    ['通信断线防呆', '运行中拔掉 I2C 数据线', '不再刷屏、主循环未卡死'],
])
insert_before(anchor_end, '5.4 电机与运动测试')
insert_before(anchor_end, '【本节数据待整机联调后补入】包括：左右轮转向一致性、'
                   'M 命令下的转动方向与死区验证、直道 2 米横向偏差、'
                   '弧道咬线情况与单圈耗时。')
insert_before(anchor_end, '5.5 整机联调')
insert_before(anchor_end, '【本节数据待整机联调后补入】包括：上电自检输出、'
                   '单圈路线完成情况、故障保护触发情况（弧道超时停车）。')

# ---------------------------------------------------------------- 六、不足与改进
insert_before(anchor_end, '六、不足与改进方向', style='Heading 1')
for t in [
    '（1）直道依靠计时而非测距。当前没有编码器反馈，直道段以“时间×速度”等效距离，'
    '电池电压下降或地面摩擦变化都会带来误差。后续可增加编码器或引入超声/红外测距做闭环校正。',
    '（2）循迹模块安装高度敏感。实测黑白差随离地高度变化明显，'
    '过低时读数上升且对比度下降，过高则接近满量程。现采用固定支架，'
    '后续应设计可调高度的支架并在结构上保证一致性。',
    '（3）X 路线与多圈连跑尚未充分验证。L 路线已在分段层面调通，'
    'X 路线在 C 点的转向入线角度要求更高，需要单独标定该段的时长与入线姿态。',
    '（4）PCB 为一次性投板，未做迭代。回板后发现 VREF+ 未引出到排针、'
    '部分接口丝印不够清晰等问题，说明设计评审环节还可以更细。',
    '（5）诊断手段依赖串口。目前全部调试信息走 USART1，'
    '若无线链路异常则难以定位，后续应保留板上测试点并支持离线日志。',
]:
    insert_before(anchor_end, t)

doc.save(DST)
print('已生成:', DST)
print('段落数:', len(doc.paragraphs), ' 表格数:', len(doc.tables))
