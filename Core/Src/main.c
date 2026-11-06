/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "motor.h"
#include "app_task.h"
#include "app_indicator.h"
#include "bsp_uart.h"
#include "imu.h"
#include "bsp_timer.h"
#include "bsp_bt.h"
#include "line_sensor.h"
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();
  /* USER CODE BEGIN 2 */
	/* ---- 蜂鸣器第一时间静音 ----
	 * 必须放在任何阻塞操作（Line_Init 的 1.5 s）之前，
	 * 否则标定期间蜂鸣器会一直响，看起来像"初始化触发了报警"。 */
	Indicator_Init();

	/* ---- 蓝牙 HC-05 默认 9600，而 CubeMX 里 USART1 配的是 115200 ----
	 * 不改回来，蓝牙收到的全是乱码（就是现在这个现象）。
	 * 手机 App 里显示的波特率对透传没有意义，真正生效的是这一行。 */
	huart1.Init.BaudRate = 9600;
	HAL_UART_Init(&huart1);

	/* ---- 备用：如果 9600 还是乱码，把下面改成 1 重新烧录 ----
	 * 程序会依次用 6 种波特率重复发送带标记的文字，
	 * 手机上哪一段能正常读出 "BAUD=xxxxx OK"，就用那个值。 */
#define BT_BAUD_SCAN 0

	/* ---- IMU 开关：1=使用 MPU6050，0=完全不碰 I2C（板子 I2C 坏时用） ---- */
#define IMU_ENABLE   1

	/* ---- 蓝牙收发专项测试：1=只测串口（回显+每秒发送），0=正常 ---- */
#define BT_TEST_MODE 0

	/* ---- 循迹专项调试：1=每 400ms 打印 8 路黑度，0=打印运行状态 ---- */
#define LINE_TEST_MODE 0

#if BT_BAUD_SCAN
	{
		static const uint32_t bauds[6] = {9600, 19200, 38400, 57600, 115200, 4800};
		static volatile uint8_t run = 1;
		while (run)
		{
			for (int i = 0; i < 6; i++)
			{
				huart1.Init.BaudRate = bauds[i];
				HAL_UART_Init(&huart1);
				for (int k = 0; k < 4; k++)
				{
					printf("# BAUD=%lu OK #\r\n", (unsigned long)bauds[i]);
					HAL_Delay(250);
				}
				HAL_Delay(800);
			}
		}
	}
#endif

	Bt_Init(&huart1);          // 绑定串口（蓝牙），启动接收中断

  printf("\r\n========== BOOT ==========\r\n");

  printf("[1] Motor_Init ...\r\n");
  Motor_Init();

  printf("[2] Line_Init (1.5s white calib, keep car still) ...\r\n");
  App_Init();                /* 内部已调用 Line_Init()，这里不要再调一次 */

  printf("[2] line ready = %d  (1=ok 0=fail)\r\n", (int)Line_IsReady());

  printf("[3] IMU_Init ...\r\n");
#if IMU_ENABLE
	IMU_Init();
#endif
	Bsp_Timer_Init();

  printf("========== READY ==========\r\n");

	/* ============== 左右轮标定测试 ==============
	 * CALIB_MODE = 1：每次复位都跑一次标定（现在没有按键，先这样）
	 * CALIB_MODE = 0：正常运行，不跑标定（标定完务必改回 0）
	 *
	 * 步骤：车摆正 → 按复位 → 等 1 秒 → 直行 2 秒 → 刹车 → 量偏移
	 *       改 motor.c 的 LEFT_TRIM / RIGHT_TRIM → 重新编译 → 重复
	 * ============================================= */
#define CALIB_MODE   0        /* 测循迹时设为 0，车不会乱跑 */

#if CALIB_MODE
	{
		const int calib_speed = 40;      /* 测试速度 0~100 */
		const int calib_ms    = 2000;    /* 测试时长 ms（约走 50cm） */

		HAL_Delay(1000);                 /* 留时间把车摆正 */

		printf("CALIB run: speed=%d time=%dms\r\n", calib_speed, calib_ms);

		Motor_SetSpeed((int16_t)calib_speed, (int16_t)calib_speed);
		HAL_Delay(calib_ms);
		Motor_Stop();

		printf("CALIB done\r\n");
	}
#endif
	
  /* ------------------------------ */
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
		static uint32_t last_time = 0;
		uint32_t now = HAL_GetTick();
		if (now - last_time >= 10) {        // 10ms 定拍 = 100Hz
        last_time = now;
        Line_Update();             // 刷新循迹偏差（必须在 App_Run 之前）
#if IMU_ENABLE
        MPU6050_Update_Yaw();      // 姿态积分（每 10ms 一次）
#endif
        App_Run();                 // 状态机 + PD
    }
    Indicator_Task();              // 声光可以每圈都跑，非阻塞的

#if LINE_TEST_MODE
    /* ---- 循迹专项：打印 8 路原始 ADC（不依赖白底标定）----
     * 判读方法：
     *   白纸上       → 8 个都 ≈3000
     *   压黑线那一路 → 升到 ≈3900
     *   全部 4095    → 模块接了 5V（输出 4.7V 超过 3.3V 参考）或 输入悬空
     *   全部 0       → DMA/ADC 没启动 */
    static uint32_t lt = 0;
    if (HAL_GetTick() - lt >= 400)
    {
        lt = HAL_GetTick();
        printf("R:%4u %4u %4u %4u %4u %4u %4u %4u | on=%d err=%4d rdy=%d\r\n",
               adc_dma_buf[0], adc_dma_buf[1], adc_dma_buf[2], adc_dma_buf[3],
               adc_dma_buf[4], adc_dma_buf[5], adc_dma_buf[6], adc_dma_buf[7],
               (int)Line_IsOnLine(),
               (int)(Line_GetError() * 100.0f),
               (int)Line_IsReady());
    }
#else
    /* ---- 运行状态：每 1 秒一行 ---- */
    static uint32_t st_t = 0;
    if (HAL_GetTick() - st_t >= 1000)
    {
        st_t = HAL_GetTick();
        printf("ADC:%4u %4u %4u %4u %4u %4u %4u %4u | on=%d err=%4d | %s\r\n",
               adc_dma_buf[0], adc_dma_buf[1], adc_dma_buf[2], adc_dma_buf[3],
               adc_dma_buf[4], adc_dma_buf[5], adc_dma_buf[6], adc_dma_buf[7],
               (int)Line_IsOnLine(),
               (int)(Line_GetError() * 100.0f),
               App_GetStateText());
    }
#endif
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ADC;
  PeriphClkInit.AdcClockSelection = RCC_ADCPCLK2_DIV6;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
