#include "imu.h"
#include "i2c.h"

//MPU6050设备的地址
#define MPU6050_ADDR 0xD0

//简介：向MPU6050的寄存器中写入数据
//参数：reg表示指定的寄存器的地址，data表示写入的数据
void MPU6050_WriteReg(uint8_t reg,uint8_t data)
{
    HAL_I2C_Mem_Write(&hi2c1,MPU6050_ADDR,reg,I2C_MEMADD_SIZE_8BIT,&data,1,100);
}

//简介：读取MPU6050的指定寄存器中的多个字节
//参数：reg表示指定寄存器的地址，buf表示存放读出数据的数组指针，len表示要读几个字节
void MPU6050_ReadRegs(uint8_t reg,uint8_t * buf,uint8_t len)
{
    HAL_I2C_Mem_Read(&hi2c1,MPU6050_ADDR,reg,I2C_MEMADD_SIZE_8BIT,buf,len,100);
}


//初始化MPU6050
void IMU_Init(void)
{
     
}
