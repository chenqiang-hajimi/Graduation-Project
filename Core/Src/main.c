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
#include "dma.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "rs485_modbus.h"
#include "stdio.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
  GAS_STATE_IDLE = 0,       //空闲（阀关，泵停）
  GAS_STATE_VALVE_PRE_OPEN, //已开阀，延时等待阀门完全打开
  GAS_STATE_SAMPLING,       //开泵采用中（阀开，泵开）
  GAS_STATE_PUMP_POST_STOP  //已停泵，延时等待管路泄压后再关阀
}GasState_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define GAS_IDLE_TIME_MS 5000U          //两次采样之间的间隔时间
#define GAS_VAVLE_LEAD_TIME_MS 500U     //开阀后延时多久开泵
#define GAS_SAMPLE_TIME_MS 5000U        //开泵采样持续时间
#define GAS_VAVLE_LAG_TIME_MS 500U      //停泵后延时多久关阀泄压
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
/* 重定向 printf 到 USART1 (板载 CH340C)，适配 CLion / arm-none-eabi-gcc */
int _write(int file, char *ptr, int len)
{
  (void)file;
  HAL_UART_Transmit(&huart1, (uint8_t *)ptr, len, 100);
  return len;
}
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
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  /* USER CODE BEGIN 2 */
  RS485_Modbus_Init();
  uint32_t last_tick = HAL_GetTick();
  PressureData_t p_data = {0};
  printf("STM32F407 RS485 Pressure Sensor Ready.\r\n");

  //气路安全初始化，上电默认全关
  GasState_t gas_state = GAS_STATE_IDLE;
  uint32_t gas_state_tick= HAL_GetTick();
  HAL_GPIO_WritePin(VALVE1_GPIO_Port, VALVE1_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(PUMP1_GPIO_Port, PUMP1_Pin, GPIO_PIN_RESET);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    uint32_t now = HAL_GetTick();
    /* 1. 每 500ms 采集一次压力传感器 */
    if (now - last_tick >= 500)
    {
      last_tick = now;
      RS485_Modbus_Request();
    }
    if (RS485_Modbus_Parse(&p_data))
    {
      HAL_GPIO_TogglePin(LED0_GPIO_Port, LED0_Pin);
      printf("Pressure = %.*f %s (raw=%d, dec=%u)\r\n",
             (int)p_data.decimals, p_data.value, p_data.unit_str,
             p_data.raw_value, p_data.decimals);
    }
    /* 2. 气路非阻塞时序状态机：开阀-->开泵采样-->停泵-->关阀 */
    switch (gas_state) {
      case GAS_STATE_IDLE:     //开阀
        if (now - gas_state_tick >= GAS_SAMPLE_TIME_MS) {
          gas_state_tick = now;
          HAL_GPIO_WritePin(VALVE1_GPIO_Port, VALVE1_Pin, GPIO_PIN_SET);
          gas_state = GAS_STATE_VALVE_PRE_OPEN;
          printf("[Gas] 1. Valve OPEN\r\n");
        }
        break;

      case GAS_STATE_VALVE_PRE_OPEN:       //开泵
        if (now - gas_state_tick >= GAS_VAVLE_LEAD_TIME_MS) {
          gas_state_tick = now;
          HAL_GPIO_WritePin(PUMP1_GPIO_Port, PUMP1_Pin, GPIO_PIN_SET);
          gas_state = GAS_STATE_SAMPLING;
          printf("[Gas] 2. Pump ON (Sampling)\r\n)");
        }
        break;

      case GAS_STATE_SAMPLING:      //关泵
        if (now - gas_state_tick >= GAS_SAMPLE_TIME_MS) {
          gas_state_tick = now;
          HAL_GPIO_WritePin(PUMP1_GPIO_Port, PUMP1_Pin, GPIO_PIN_RESET);
          gas_state = GAS_STATE_PUMP_POST_STOP;
          printf("[Gas] 3. Pump OFF\r\n)");
        }
        break;

      case GAS_STATE_PUMP_POST_STOP:       //关阀
        if (now - gas_state_tick >= GAS_VAVLE_LAG_TIME_MS) {
          gas_state_tick = now;
          HAL_GPIO_WritePin(VALVE1_GPIO_Port, VALVE1_Pin, GPIO_PIN_RESET);
          gas_state = GAS_STATE_IDLE;
          printf("[Gas] 4. Valve CLOSE\r\n");
        }
        break;

      default:
        HAL_GPIO_WritePin(PUMP1_GPIO_Port, PUMP1_Pin, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(VALVE1_GPIO_Port, VALVE1_Pin, GPIO_PIN_RESET);
        gas_state = GAS_STATE_IDLE;
        gas_state_tick = now;
        break;
    }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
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
