#include "imu.h"
#include "i2c.h"
#include "bsp_timer.h"
#include "stdio.h"

//MPU6050设备的地址
#define MPU6050_ADDR 0xD0
#define FILTER_SIZE 5//滤波器的大小，用于对陀螺仪数据进行滤波，减小噪声影响

static float yaw = 0.0f; //静态变量保存当前的航向角
static uint32_t last_time = 0; //静态变量保存上一次更新时间
static float bias_z = 0.0f; //静态变量保存陀螺仪z轴的零点偏移
static float FILTER_buf[FILTER_SIZE] = {0}; //静态数组保存滤波器的缓存数据
static uint8_t FILTER_index = 0; //静态变量保存滤波器的索引

//简介: 对陀螺仪数据进行简单的滑动平均滤波，减小噪声影响
float My_Filter(float new_data)
{
    FILTER_buf[FILTER_index] = new_data;
    FILTER_index = (FILTER_index + 1) % FILTER_SIZE;//更新索引，循环使用缓存数组,环形索引
    float sum = 0;
    for (int i = 0; i < FILTER_SIZE; i++)
    {
        sum += FILTER_buf[i];//计算缓存数组的和
    }
    return sum / FILTER_SIZE;//返回平均值
}


//简介：向MPU6050的寄存器中写入数据
//参数：reg表示指定的寄存器的地址，data表示写入的数据
static void MPU6050_WriteReg(uint8_t reg,uint8_t data)
{
    HAL_I2C_Mem_Write(&hi2c1,MPU6050_ADDR,reg,I2C_MEMADD_SIZE_8BIT,&data,1,100);
}

//简介：读取MPU6050的指定寄存器中的多个字节
//参数：reg表示指定寄存器的地址，buf表示存放读出数据的数组指针，len表示要读几个字节
static HAL_StatusTypeDef MPU6050_ReadRegs(uint8_t reg,uint8_t * buf,uint8_t len)
{
    return HAL_I2C_Mem_Read(&hi2c1,MPU6050_ADDR,reg,I2C_MEMADD_SIZE_8BIT,buf,len,100);
}


//初始化MPU6050,并且通过1秒钟的静止取样，计算陀螺仪z轴的零点偏移bias_z,该函数只需要在程序开始时调用一次即可
void IMU_Init(void)
{
    uint8_t check_id = 0;
    MPU6050_ReadRegs(0x75, &check_id, 1); //读取MPU6050的WHO_AM_I寄存器，检查设备ID是否正确
    if (check_id != 0x68) //如果设备ID不正确，则返回
    {
        printf("MPU6050 ID error: 0x%02X, skip init\r\n", check_id); //打印错误信息
        //设备ID不正确，可能是I2C通信失败或者设备损坏
        //直接返回而不是死循环：IMU 不在时整车降级运行（yaw 恒为 0），
        //避免一个传感器故障导致整车卡死、连串口都不再输出
        return;
    }
    else
    {
        printf("MPU6050 correct! ID :0x%02x\r\n", check_id); //打印设备ID
    }


    MPU6050_WriteReg(0x6B, 0x00); //解除休眠模式
    HAL_Delay(50);
    MPU6050_WriteReg(0x1A, 0x03); //设置数字低通滤波器,过滤毛刺
    MPU6050_WriteReg(0x1B, 0x08); //设置陀螺仪量程为+-500度/秒
    MPU6050_WriteReg(0x1C, 0x00); //设置加速度计量程为+-2g

    uint8_t buf[2];
    for(int i = 0; i < 1000; i++) //读取1000次陀螺仪z轴的原始数据，求平均值作为零点偏移
    {
        MPU6050_ReadRegs(0x47, buf, 2); //读取陀螺仪数据寄存器
        bias_z += ((int16_t)((uint16_t)buf[0] << 8) | buf[1]) ; //读取z轴原始数据，高8位在前，累加
        HAL_Delay(1); //延时1ms
    }
    bias_z = bias_z / 1000.0f / 65.5f; //计算平均值,转换单位:度/秒，作为零点偏移
}

//简介：获取陀螺仪的原始数据,得到z轴的角速度,并通过积分得到航向角yaw,注意：该函数需要在循环中不断调用(比如，在主循环中每隔10ms调用)，才能得到正确的航向角yaw
//
void MPU6050_Update_Yaw(void)
{
    uint8_t buf[2];//存放读取的陀螺仪数据
    if(MPU6050_ReadRegs(0x47, buf, 2) != HAL_OK) //读取MPU6050的陀螺仪数据寄存器，如果读取失败，则返回错误码
    {
        printf("MPU6050 read error\r\n"); //打印错误信息
        return; //如果读取失败，则返回
    }
    int16_t gyro_z = ((int16_t)((uint16_t)buf[0] << 8) | buf[1]);//读取z轴原始数据，高8位在前，低8位在后
    float gyro_z_dps = gyro_z / 65.5f - bias_z; //将原始数据转换为角速度,再减去零点偏移，单位为度/秒（dps）

    //如果角速度小于0.5度/秒，则认为是噪声，直接将角速度置为0
    if (gyro_z_dps > -0.5f && gyro_z_dps < 0.5f) //如果角速度小于0.5度/秒，则认为是噪声，直接返回
    {
        gyro_z_dps = 0.0f; //将角速度置为0
    }
    
    float smooth_gyro_z = My_Filter(gyro_z_dps); //对角速度进行滤波，减小噪声影响
    
    //计算时间差，单位为秒，并通过积分得到航向角yaw
    uint32_t current_time = Bsp_Timer_GetTick(); //获取当前时间
    if (last_time != 0) 
    {
        float dt = (current_time - last_time) / 1000.0f; //计算时间差，单位为秒
        yaw += smooth_gyro_z * dt; //积分得到航向角
    }
    last_time = current_time; //更新上一次更新时间
    
    //角度回绕处理，将yaw限制在+-180度之间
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
    return yaw; //返回当前的航向角
}

//简介：判断小车是否已经转到了目标角度(误差在+-2度以内),返回值为uint8_t类型，1表示已经到达目标角度，0表示还没有到达目标角度
uint8_t IMU_IsAtTargetYaw(float target_yaw)
{
    float current_yaw = IMU_GetYaw(); //获取当前的航向角
    float diff = current_yaw - target_yaw; //计算当前航向角与目标航向角的差值

    //将差值限制在-180到180度之间
    if (diff > 180.0f)
    {
        diff -= 360.0f;
    }
    else if (diff < -180.0f)
    {
        diff += 360.0f;
    }

    //如果差值在-2到2度之间，则认为已经到达目标航向角，返回1，否则返回0
    if (diff > -2.0f && diff < 2.0f)
    {
        return 1; //已经到达目标航向角
    }
    else
    {
        return 0; //还没有到达目标航向角
    }
}


