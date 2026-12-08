# 智能小车项目 · 软件工程说明

> 大一项目面考核「自动行驶小车（基础题）」
> 主控：STM32F103VET6（LQFP100）　工具链：STM32CubeMX 6.15.0 + Keil MDK V5（AC5）

---

## 一、工程简介

本工程实现一台能按指定路线自动行驶的小车。赛道为 220 × 120 cm 矩形场地，
**只有两段半径 40 cm 的圆弧铺有黑线**，四条直边没有任何引导线，A/B/C/D 四个拐点也无标记。
因此控制上采用「直道靠航向、弧道靠循迹」的混合方案：

| 段类型 | 反馈量 | 控制方式 | 结束条件 |
|---|---|---|---|
| 直道 | 陀螺仪航向角 | 航向 PD，差速转向 | 计时到达 |
| 弧道 | 8 路红外偏差 | 循迹 PD，差速转向 | 连续 N 拍脱线 |

路线被抽象成一张「段」的数据表，更换路线（L / X / 附加题组合）只需改数据，不动控制逻辑。

---

## 二、快速上手

### 2.1 编译

```
用 Keil MDK V5 打开：
    MDK-ARM\SmartCar_Project.uvprojx
按 F7 编译（预期 0 Error / 0 Warning）
```

若提示缺少器件包，请安装 **Keil.STM32F1xx_DFP**。
编译器使用 **ARM Compiler 5（AC5）**；使用 AC6 需另行调整编译选项。

### 2.2 烧录

```
ST-Link 的 SWDIO → PA13
ST-Link 的 SWCLK → PA14
ST-Link 的 GND   → 板子 GND
（目标板需自行供电）
```

Keil 中 `Options for Target → Debug` 选 ST-Link Debugger，
`Utilities → Settings` 中确认已添加 Flash 算法并勾选 *Reset and Run*。

### 2.3 上电顺序

```
① 车平放在白底上、8 个探头都不压黑线
② 上电 / 复位
③ 等待约 3 秒（1.5 s 循迹白底标定 + 1.35 s 姿态零偏标定）
④ 串口出现 ========== READY ========== 后方可操作
```

**标定期间移动车体会导致标定失败**，此时串口会打印 `LINE INIT FAIL min/max/span`。

---

## 三、目录结构

```
SmartCar_Project/
├── SmartCar_Project.ioc        CubeMX 工程配置（引脚、时钟、外设）
├── README.md                   本说明
├── MDK-ARM/
│   ├── SmartCar_Project.uvprojx   Keil 工程（双击打开）
│   └── startup_stm32f103xe.s      启动文件
├── Core/                       CubeMX 生成的初始化代码
│   ├── Inc/
│   └── Src/                    其中 main.c 的 USER CODE 区含本项目主循环
├── Drivers/                    STM32F1 HAL 库与 CMSIS
├── UserCode/                   ★ 全部业务代码
│   ├── App/                    状态机、路线表、命令解析、声光指示
│   ├── Motor/                  TB6612 驱动、PWM、差速、刹车
│   ├── Line_Sensor/            8 路红外：标定、归一化、加权重心
│   ├── IMU/                    MPU6050 姿态解算
│   └── Bsp/                    串口收发、printf 重定向、毫秒心跳
├── tools/
│   └── make_release.ps1        打包脚本
└── ProPrj_xiaopin_*.epro2      三块板（主控板/分电板/拓展板）原理图与 PCB
```

**代码分层**：`Core`/`Drivers` 为底层生成代码，业务逻辑一律放在 `UserCode` 下的独立模块中，
以 `/* USER CODE BEGIN */` 与 `/* USER CODE END */` 为边界隔离，重新生成代码不会覆盖手写逻辑。

---

## 四、引脚分配

### 4.1 电机（TB6612）

| 功能 | 引脚 | 说明 |
|---|---|---|
| PWMA / PWMB | PA6 / PA7 | TIM3_CH1 / CH2，**10 kHz** |
| AIN1 / AIN2 | PA4 / PA5 | 左轮方向 |
| BIN1 / BIN2 | PB8 / PB9 | 右轮方向 |
| STBY | PC6 | 使能，高有效 |

### 4.2 8 路循迹（ADC1 + DMA）

| 通道 | D1 | D2 | D3 | D4 | D5 | D6 | D7 | D8 |
|---|---|---|---|---|---|---|---|---|
| 引脚 | PC0 | PC1 | PC2 | PC3 | PC4 | PC5 | PA2 | PA3 |

供电 3.3 V（VCC 与 IR 均接 3.3 V）。**不可接 5 V**：ADC 引脚非 5 V 耐受，会饱和在 4095。

### 4.3 其它

| 功能 | 引脚 | 说明 |
|---|---|---|
| MPU6050 | PB6 / PB7 | I2C1 SCL / SDA，7 位地址 0x68 |
| 串口 | PA9 / PA10 | USART1，**9600 8N1**（适配 HC-05） |
| 按键 | PA1 | 内部上拉，按下为低 |
| LED | PB1 | 低电平点亮 |
| 蜂鸣器 | PE0 | 高电平响（经 S8050） |

---

## 五、串口命令

波特率 9600，8 位数据、无校验、1 位停止。命令以回车或换行结束；
若发送端不带换行符，程序会在字节静默 80 ms 后自动认为一行结束。

| 命令 | 作用 | 回复 |
|---|---|---|
| `?` | 查询状态 | `ST=0 SEG=0 LAP=0 YAW=0.0 ERR=99.0 MAN=0` |
| `M<左>,<右>` | 手动驱动，如 `M30,30` | `MANUAL L=30 R=30` |
| `T` | 急停 | `STOP` |
| `S` | 启动当前路线 | `START` |
| `L` / `X` | 选择 L / X 路线 | `ROUTE L (1 leg)` |
| `LXL` / `XLX` | 附加题组合路线 | `ROUTE LXL (3 leg)` |

分隔符兼容半角逗号、全角逗号与空格。

运行中每秒输出一行状态：

```
ADC:3105 3090 ... | on=0 err=  99 | RUN S0 STR
     │                │      │       └ 状态 段号 段类型
     │                │      └ 偏差 ×100（-350~+350，99 表示脱线）
     │                └ 是否检出黑线
     └ 8 路原始 ADC
```

---

## 六、模块与接口

| 模块 | 文件 | 对外接口 |
|---|---|---|
| 状态机 | `app_task.c` (495 行) | `App_Init` / `App_Run` / `App_Command` / `App_SetRouteLegs` |
| 电机 | `motor.c` (82 行) | `Motor_Init` / `Motor_SetSpeed` / `Motor_Stop` |
| 循迹 | `line_sensor.c` (152 行) | `Line_Init` / `Line_Update` / `Line_GetError` / `Line_IsOnLine` |
| 姿态 | `imu.c` (203 行) | `IMU_Init` / `MPU6050_Update_Yaw` / `IMU_GetYaw` / `IMU_IsAtTargetYaw` |
| 声光 | `app_indicator.c` (43 行) | `Indicator_Init` / `Indicator_Beep` / `Indicator_Task` |
| 串口 | `bsp_bt.c` (115 行) | `Bt_Init` / `Bt_GetLine` / `Bt_SendString` |
| 心跳 | `bsp_timer.c` (15 行) | `Bsp_Timer_GetTick`（返回 `HAL_GetTick`） |

业务代码合计约 **1366 行**（不含 `main.c` 与底层驱动）。

**主循环节拍**：每 10 ms 执行一次「刷新循迹 → 刷新姿态 → 运行状态机」，
其余时间运行非阻塞的声光任务。固定节拍保证 PID 的差分间隔恒定。

---

## 七、实测结果

### 已验证

| 项目 | 结果 |
|---|---|
| 编译 | 10 个业务文件 0 Error / 0 Warning |
| 8 路循迹 | 白底约 3500（赛道）、黑线约 3950；标定通过 |
| 姿态 | 静态漂移 < 0.5°；手动平转 90° 输出稳定在 90° 附近 |
| 串口/蓝牙 | 9600 双向通信正常，命令解析与回显正常 |
| 电机 | 死区 15%、短路刹车、左右极性补偿均验证 |
| **L 路线** | **完整跑通一圈**（直道 → 半圆 → 直道 → 半圆 → 停车） |
| 参数整定 | 直道时长按实测折算（140cm / 8s ≈ 17.5cm/s），循迹增益实车二分整定 |
| 弧道状态机 | 五阶段（搜索 / 停车 / 原地转向 / 低速对准 / 正常循迹）实车验证 |

### 未完成

| 项目 | 说明 |
|---|---|
| X 路线（8 字） | 直线与入弧已验证；弧道中后段出弯姿态仍有偏差，出弯判据已迭代到 215°，待进一步整定 |
| 附加题组合 | `LXL` / `XLX` 代码支持已实现，未实车验证（腿与腿之间需人工摆正，赛制限制） |

### 技术要点

- **出弯判据用累积转角，不用回绕角度**：航向是 ±180° 的环形量，X 路线总转角约 210°。
  用「回绕后的绝对值」会在超过 180° 后翻符号，导致在弧道 3/4 处误判出弯。
  本实现改为每拍累加航向增量、不做回绕，判据单调可靠。
- **路线是数据表**：`{类型, 参数, 应转角度, 出弯角度}`，换路线只改数据，控制代码不动。
- **入弧「先停稳、再对准、最后提速」**：从直道切入弧线时车头与切线存在夹角，
  直接冲进去会让偏差瞬间满量程、转向打满而甩出线外。

---

## 八、版本与协作

```
仓库：GitHub 私有仓库（github.com/Wang-AI-del/SmartCar_Project）
分支：main 单分支，全员共用同一远端
流程：早 Pull → 编译 0 Error 后开发；晚 Commit → Pull → Push
约定：.ioc 与 .uvprojx 由队长单点维护；新增 .c 文件先在群内报备；
      构建产物（Objects/、Listings/、*.axf）不入库
```

本工程提交版本共跟踪 **125 个文件**，不含任何编译产物，克隆后可直接打开工程编译。
