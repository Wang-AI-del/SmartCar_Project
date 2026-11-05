#include "imu.h"
#include "i2c.h"
#include "bsp_timer.h"
#include "stdio.h"

#define MPU6050_ADDR 0xD0//MPU6050设备的地址
#define FILTER_SIZE 5//滤波器的大小，用于对陀螺仪数据进行滤波，减小噪声影响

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
    if (check_id != 0x68) 
    {
        printf("MPU6050 ID error: 0x%02X, skip init\r\n", check_id); 
        return;
    }
    else
    {
        printf("MPU6050 correct! ID :0x%02x\r\n", check_id); 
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


