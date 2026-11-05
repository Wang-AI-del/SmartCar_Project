#include "imu.h"
#include "i2c.h"
#include "bsp_timer.h"
#include "stdio.h"

#define MPU6050_ADDR 0xD0//MPU6050设备的地址（8位写地址，7位地址=0x68）
#define FILTER_SIZE 5//滤波器的大小，用于对陀螺仪数据进行滤波，减小噪声影响

/* ---------------- I2C 扫描 + 地址诊断 ----------------
 * 目的：把 I2C 总线上真实存在的设备地址打印到蓝牙，
 *       用来判断是"模块没接上"还是"AD0 接高导致地址变成 0x69"。
 */
static void IMU_ScanBus(void)
{
    uint8_t found = 0;

    printf("[IMU] I2C1 scan (7-bit addr):");

    for (uint8_t a = 0x08; a <= 0x77; a++)
    {
        if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(a << 1), 1, 5) == HAL_OK)
        {
            printf(" 0x%02X", (unsigned)a);   /* 同一行输出，避免被分包截断 */
            found++;
        }
    }

    if (!found) printf(" none (no power / no pull-up / SDA-SCL open)");
    printf("\r\n");
}

/* 读一个 7 位地址的 WHO_AM_I 并打印，成功返回该地址，失败返回 0 */
static uint8_t IMU_TryAddr(uint8_t addr7)
{
    uint8_t id = 0;

    if (HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(addr7 << 1), 0x75,
                         I2C_MEMADD_SIZE_8BIT, &id, 1, 20) == HAL_OK)
    {
        printf("[IMU] addr 0x%02X -> WHO_AM_I = 0x%02X\r\n", (unsigned)addr7, (unsigned)id);
        if (id == 0x68) return addr7;
    }
    else
    {
        printf("[IMU] addr 0x%02X -> no ACK\r\n", (unsigned)addr7);
    }
    return 0;
}

static float yaw = 0.0f; //静态变量保存当前的航向角
static uint32_t last_time = 0; //静态变量保存上一次更新时间
static float bias_z = 0.0f; //静态变量保存陀螺仪z轴的零点偏移
static float FILTER_buf[FILTER_SIZE] = {0}; //静态数组保存滤波器的缓存数据
static uint8_t index = 0; //静态变量保存滤波器的索引

//简介: 对陀螺仪数据进行简单的滑动平均滤波，减小噪声影响
float My_Filter(float new_data)
{
    FILTER_buf[index] = new_data;
    index = (index + 1) % FILTER_SIZE;
    float sum = 0;
    for (int i = 0; i < FILTER_SIZE; i++)
    {
        sum += FILTER_buf[i];
    }
    return sum / FILTER_SIZE;
}


//简介：向MPU6050的寄存器中写入数据
//参数：reg表示指定的寄存器的地址，data表示写入的数据
static void MPU6050_WriteReg(uint8_t reg,uint8_t data)
{
    HAL_I2C_Mem_Write(&hi2c1,MPU6050_ADDR,reg,I2C_MEMADD_SIZE_8BIT,&data,1,20);
}

//简介：读取MPU6050的指定寄存器中的多个字节
//参数：reg表示指定寄存器的地址，buf表示存放读出数据的数组指针，len表示要读几个字节
static HAL_StatusTypeDef MPU6050_ReadRegs(uint8_t reg,uint8_t * buf,uint8_t len)
{
    return HAL_I2C_Mem_Read(&hi2c1,MPU6050_ADDR,reg,I2C_MEMADD_SIZE_8BIT,buf,len,20);
}


//初始化MPU6050,并且通过1秒钟的静止取样，计算陀螺仪z轴的零点偏移bias_z,该函数只需要在程序开始时调用一次即可
void IMU_Init(void)
{
    uint8_t check_id = 0;
    MPU6050_ReadRegs(0x75, &check_id, 1); 

    /* ---- 兼容性判断 ----
     * 正宗 MPU6050 的 WHO_AM_I = 0x68。
     * 但市面上大量"GY-521"模块实际装的是 MPU6500 / MPU9250 系列，
     * ID 在 0x70~0x74 之间（实测这块是 0x74）。
     * 这批芯片的寄存器映射与 MPU6050 基本一致：
     *   0x6B 电源管理 / 0x1A 低通 / 0x1B 陀螺量程 / 0x47 陀螺数据
     *   ±500dps 对应 65.5 LSB/(°/s)，与本代码完全兼容。
     * 所以这里放宽判断，不再只认 0x68。 */
    if (check_id == 0x68)
    {
        printf("[IMU] MPU6050 detected, WHO_AM_I=0x68\r\n");
    }
    else if (check_id >= 0x70 && check_id <= 0x74)
    {
        printf("[IMU] compatible IMU (MPU6500/9250 class), WHO_AM_I=0x%02X\r\n",
               (unsigned)check_id);
    }
    else
    {
        printf("[IMU] unknown IMU, WHO_AM_I=0x%02X, skip init\r\n", (unsigned)check_id);

        /* ---- 诊断：把总线上真实存在的地址打印出来 ----
         * 用来区分三种情况：
         *   1) 扫到 0x68 但 WHO_AM_I 不对  -> 芯片型号不对/损坏
         *   2) 扫到 0x69                    -> AD0 被接了高电平
         *   3) 一个都没扫到                 -> 没供电/没接/PB6PB7 断/无上拉
         */
        printf("[IMU] --- diagnosing I2C bus ---\r\n");
        IMU_TryAddr(0x68);
        IMU_TryAddr(0x69);
        IMU_ScanBus();
        return;
    }


    MPU6050_WriteReg(0x6B, 0x00);
    HAL_Delay(50);
    MPU6050_WriteReg(0x1A, 0x03); 
    MPU6050_WriteReg(0x1B, 0x08); 
    MPU6050_WriteReg(0x1C, 0x00); 

    uint8_t buf[2];
    uint8_t fail = 0;      /* 连续读失败次数 */
    uint16_t ok  = 0;      /* 成功采样次数 */

    for(int i = 0; i < 1000; i++) 
    {
        if (MPU6050_ReadRegs(0x47, buf, 2) == HAL_OK)
        {
            bias_z += ((int16_t)((uint16_t)buf[0] << 8) | buf[1]);
            ok++;
            fail = 0;
        }
        else
        {
            /* 连续失败就放弃：I2C 总线异常时每次读要等满超时，
             * 1000 次会卡 100 秒。这里最多等 20 次超时（约 0.4 秒）。 */
            if (++fail >= 20)
            {
                printf("MPU6050 calibrate aborted\r\n");
                bias_z = 0.0f;
                return;
            }
        }
        HAL_Delay(1); 
    }

    if (ok < 500) { printf("MPU6050 too few samples\r\n"); bias_z = 0.0f; return; }

    bias_z = bias_z / (float)ok / 65.5f;
}

//简介：获取陀螺仪的原始数据,得到z轴的角速度,并通过积分得到航向角yaw,注意：该函数需要在循环中不断调用(比如，在主循环中每隔10ms调用)，才能得到正确的航向角yaw
//
void MPU6050_Update_Yaw(void)
{
    uint8_t buf[2];
    if(MPU6050_ReadRegs(0x47, buf, 2) != HAL_OK) 
    {
        return; 
    }
    int16_t gyro_z = ((int16_t)((uint16_t)buf[0] << 8) | buf[1]);
    float gyro_z_dps = gyro_z / 65.5f - bias_z; 

    
    if (gyro_z_dps > -0.5f && gyro_z_dps < 0.5f)
    {
        gyro_z_dps = 0.0f; 
    }
    
    float smooth_gyro_z = My_Filter(gyro_z_dps);
    
    uint32_t current_time = Bsp_Timer_GetTick();
    if (last_time != 0) 
    {
        float dt = (current_time - last_time) / 1000.0f; 
        yaw += smooth_gyro_z * dt; 
    }
    last_time = current_time; 


    if (yaw > 180.0f)
    {
        yaw -= 360.0f;
    }
    else if (yaw < -180.0f)
    {
        yaw += 360.0f;
    }
}


//简介：获取当前的航向角yaw,返回值为float类型，单位为度
float IMU_GetYaw(void)
{
    return yaw; 
}

//简介：判断小车是否已经转到了目标角度(误差在+-2度以内)
//返回值为uint8_t类型，1表示已经到达目标角度，0表示还没有到达目标角度
uint8_t IMU_IsAtTargetYaw(float target_yaw)
{
    float current_yaw = IMU_GetYaw(); 
    float diff = current_yaw - target_yaw; 

    if (diff > 180.0f)
    {
        diff -= 360.0f;
    }
    else if (diff < -180.0f)
    {
        diff += 360.0f;
    }

   
    if (diff > -2.0f && diff < 2.0f)
    {
        return 1; 
    }
    else
    {
        return 0; 
    }
}


