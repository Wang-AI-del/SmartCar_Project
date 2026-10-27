#include "imu.h"
#include "i2c.h"
#include "bsp_timer.h"

static float yaw = 0.0f; //静态变量保存当前的航向角
static uint32_t last_time = 0; //静态变量保存上一次更新时间
float bias_z = 0.0f; //静态变量保存陀螺仪z轴的零点偏移

//MPU6050设备的地址
#define MPU6050_ADDR 0xD0

//简介：向MPU6050的寄存器中写入数据
//参数：reg表示指定的寄存器的地址，data表示写入的数据
static void MPU6050_WriteReg(uint8_t reg,uint8_t data)
{
    HAL_I2C_Mem_Write(&hi2c1,MPU6050_ADDR,reg,I2C_MEMADD_SIZE_8BIT,&data,1,100);
}

//简介：读取MPU6050的指定寄存器中的多个字节
//参数：reg表示指定寄存器的地址，buf表示存放读出数据的数组指针，len表示要读几个字节
static void MPU6050_ReadRegs(uint8_t reg,uint8_t * buf,uint8_t len)
{
    HAL_I2C_Mem_Read(&hi2c1,MPU6050_ADDR,reg,I2C_MEMADD_SIZE_8BIT,buf,len,100);
}


//初始化MPU6050,并且使用bsp_timer_get_time()函数获取当前时间，初始化last_time为当前时间
void IMU_Init(void)
{
    MPU6050_WriteReg(0x6B, 0x00); //解除休眠模式
    HAL_Delay(50);
    MPU6050_WriteReg(0x1A, 0x03); //设置数字低通滤波器,过滤毛刺
    MPU6050_WriteReg(0x1B, 0x08); //设置陀螺仪量程为+-500度/秒
    MPU6050_WriteReg(0x1C, 0x00); //设置加速度计量程为+-2g
}

//简介：获取陀螺仪的原始数据,得到z轴的角速度,并通过积分得到航向角yaw,注意：该函数需要在循环中不断调用(比如，在主循环中每隔10ms调用)，才能得到正确的航向角yaw
void MPU6050_Update_Yaw(void)
{
    uint8_t buf[2];//存放读取的陀螺仪数据
    MPU6050_ReadRegs(0x47, buf, 2); //读取陀螺仪数据寄存器
    int16_t gyro_z = ((int16_t)(buf[0] << 8) | buf[1]);//读取z轴原始数据，高8位在前，低8位在后
    float gyro_z_dps = gyro_z / 65.5f; //将原始数据转换为角速度，单位为度/秒（dps）

    uint32_t current_time = Bsp_Timer_GetTick(); //获取当前时间
    if (last_time != 0) 
    {
        float dt = (current_time - last_time) / 1000.0f; //计算时间差，单位为秒
        yaw += gyro_z_dps * dt; //积分得到航向角
    }
    last_time = current_time; //更新上一次更新时间
}


//简介：获取当前的航向角yaw,返回值为float类型，单位为度
float IMU_GetYaw(void)
{
    return yaw; //返回当前的航向角
}
