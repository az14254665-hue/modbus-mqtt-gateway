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
#include "cmsis_os.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "FreeRTOS.h"
#include "queue.h"
#include "string.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
    MB_IDLE = 0,
    MB_TX,
    MB_WAIT,
    MB_DONE,
    MB_ERROR
} mb_state_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
extern osMessageQueueId_t frameQueueHandle;

uint32_t i = 0;
static uint8_t tx_buf[8];
static uint8_t 	rx_buf[32];
static uint8_t  dma_buf[32];
static uint32_t last_send 	= 0;
uint32_t drop_count = 0;

uint8_t  rx_byte;                 // ← 重新启用（逐字节中断用）
volatile uint32_t frame_gap_ms = 0;   // ← 距最后一个字节的毫秒数
uint32_t tim_tick_cnt = 0;     // ← 调试用：验证 TIM2 是 1ms

typedef struct
{
	mb_state_t 	state;
	uint8_t			slave_addr;
	uint16_t		reg;
	uint16_t		cnt;
	uint8_t			retry;
	uint32_t		wait_start;
	uint8_t 		rx_len;
}mb_ctx_t;

static mb_ctx_t mb[4];
static uint8_t cur_slave = 0;
static uint16_t crc16_table[256];
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_FREERTOS_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
int fputc(int ch, FILE *f) { HAL_UART_Transmit(&huart6, (uint8_t*)&ch, 1, 10); return ch; }

HAL_StatusTypeDef mb_send(const uint8_t *buf, uint16_t len)
{
		return HAL_UART_Transmit(&huart2, (uint8_t*)buf, len, 200);
}

uint16_t crc16_modbus(const uint8_t *buf, uint16_t len)
{
	uint16_t crc = 0xFFFF;
	for(uint16_t i = 0; i < len ; i++)
	{
		crc ^= (uint16_t)buf[i];
		for(uint8_t b = 0; b < 8; b++)
		{
			if(crc & 0x0001)
				crc = (crc >> 1) ^ 0xA001;
			else 
				crc >>= 1;
		}
	}
	return crc;
}

void crc16_init_table(void)
{
    for (uint16_t i = 0; i < 256; i++) {
        uint16_t crc = i;
        for (uint8_t b = 0; b < 8; b++) {
					if (crc & 1) 
						crc = (crc >> 1) ^ 0xA001; 
					else 
						crc >>= 1;
        }
        crc16_table[i] = crc;
    }
}

uint16_t crc16_modbus_table(const uint8_t *buf, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++) {
			uint8_t index = (crc ^ buf[i]) & 0xFF;
			crc = (crc >> 8) ^ crc16_table[index];
    }
    return crc;
}

void build_read_req(uint8_t addr, uint16_t reg, uint16_t cnt, uint8_t *out)
{
	out[0] = addr;
	out[1] = 0x03;
	out[2] = (uint8_t)(reg >> 8) & 0xFF;
	out[3] = (uint8_t)reg & 0xFF;
	out[4] = (uint8_t)(cnt >> 8) & 0xFF;
	out[5] = (uint8_t)cnt & 0xFF;
	
	uint16_t crc = crc16_modbus(out, 6);
	
	out[6] = (uint8_t)crc & 0xFF;
	out[7] = (uint8_t)(crc >> 8) & 0xFF;
}

HAL_StatusTypeDef mb_recv(uint8_t *buf, uint16_t len, uint32_t timeout)
{
	if(buf == NULL || len == 0U){
		return HAL_ERROR;
	}
	return HAL_UART_Receive(&huart2, buf, len, timeout);
}

uint8_t mb_byte_available(void)
{
    return (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_RXNE) != RESET) ? 1U : 0U;
}

void mb_poll(void)
{
    switch (mb[cur_slave].state)
    {
    case MB_IDLE:
				if((HAL_GetTick() - last_send) >= 1000U)
				{
					mb[cur_slave].retry 	= 0;
					mb[cur_slave].rx_len	= 0;
					build_read_req(mb[cur_slave].slave_addr, mb[cur_slave].reg, mb[cur_slave].cnt, tx_buf);
					mb[cur_slave].state = MB_TX;
				}
				break;
    case MB_TX:
				if(mb_send(tx_buf, sizeof(tx_buf)) == HAL_OK)
				{
					mb[cur_slave].rx_len = 0;
					
					for(uint16_t k = 0; k < sizeof(rx_buf); k++)
					{	
						rx_buf[k] =0;
					}
					HAL_UART_AbortReceive_IT(&huart2);
					frame_gap_ms = 0;
					HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
					mb_send(tx_buf, sizeof(tx_buf)); 
					mb[cur_slave].wait_start = HAL_GetTick();
					mb[cur_slave].state = MB_WAIT;
				}
				else
				{
					mb[cur_slave].retry ++;
					printf("TIMEOUT_TX, retry %u\r\n", mb[cur_slave].retry);
					if(mb[cur_slave].retry >= 3)
						mb[cur_slave].state = MB_ERROR;
				}
        break;

    case MB_WAIT:
			if(mb[cur_slave].rx_len > 0 && frame_gap_ms >= 4U)
			{
				uint8_t len = mb[cur_slave].rx_len;
				
					if(len >= 3)
					{
						uint16_t expected;
						if(rx_buf[1] & 0x80)
							expected = 5;
						else
							expected = (uint16_t)(5 + rx_buf[2]);
						
						if(len >= expected)
						{
							uint16_t calc = crc16_modbus_table(rx_buf, len-2);
							uint16_t recv = ((uint16_t)rx_buf[len-2]) | ((uint16_t)rx_buf[len-1] << 8);
							if(calc == recv)
								mb[cur_slave].state = MB_DONE;
							else
							{
								printf("CRC ERR\r\n");
								mb[cur_slave].state = MB_ERROR;
							}
						}
						else
						{
							printf("SHORT FRAME len=%u\r\n", len);
							mb[cur_slave].state = MB_ERROR;
						}
					}
					break;
				}
				
				if((HAL_GetTick () - mb[cur_slave].wait_start) >= 200U)
					{
						mb[cur_slave].retry ++;
						printf("TIMEOUT_WAIT, retry %u\r\n", mb[cur_slave].retry);
						if(mb[cur_slave].retry >= 3)
								mb[cur_slave].state = MB_ERROR;
						else
							{
								mb[cur_slave].rx_len = 0;
								mb[cur_slave].state  = MB_TX;
							}
					}
        break;

    case MB_DONE:
			{
				ModbusFrame_t f;
				f.slave_addr		= mb[cur_slave].slave_addr;
				f.timestamp			= HAL_GetTick();
				f.is_exception	= (rx_buf[1] & 0x80) ? 1: 0;
				
				if(f.is_exception)
				{
					f.except_code	= rx_buf[2];
					f.reg_count 	= 0;
				}
				else
				{
					f.except_code		= 0;
					f.reg_count 		= rx_buf[2]/2;
					for(uint8_t k = 0; k < f.reg_count && k < 4; k++)
					{
						f.regs[k] = ((uint16_t)rx_buf[3+k*2] << 8) | rx_buf[4+k*2];
					}
				}
				
				if(osMessageQueuePut(frameQueueHandle, &f, 0, 0) != osOK)
				{
					drop_count++;
				}
				
				last_send = HAL_GetTick();
				cur_slave ++;
				if(cur_slave >= 4) cur_slave = 0;
				mb[cur_slave].state = MB_IDLE;
        break;
			}
			
    case MB_ERROR:
			printf("SLAVE %u ERROR\r\n", mb[cur_slave].slave_addr);
				last_send = HAL_GetTick();
				if(cur_slave >= 4) cur_slave = 0;
				mb[cur_slave].state = MB_IDLE;
        break;

    default:
        mb[cur_slave].state = MB_IDLE;
        break;
    }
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
  MX_USART6_UART_Init();
  MX_USART2_UART_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
	crc16_init_table();

for (uint8_t k = 0; k < 4; k++) {
    mb[k].slave_addr = k + 1;    // 从机 1~4
    mb[k].reg        = 0;
    mb[k].cnt        = 4;
    mb[k].retry      = 0;
    mb[k].rx_len     = 0;
    mb[k].state      = MB_IDLE;
}
	HAL_TIM_Base_Start_IT(&htim2);                  
	HAL_UART_Receive_IT(&huart2, &rx_byte, 1);   
  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();  /* Call init function for freertos objects (in cmsis_os2.c) */
  MX_FREERTOS_Init();

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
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
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 200;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        //   1. 存字节
			if(mb[cur_slave].rx_len < sizeof(rx_buf))
			{
				rx_buf[mb[cur_slave].rx_len++] = rx_byte;
			}
        //   2. 清零 frame_gap_ms（最后一个字节时间）
			frame_gap_ms = 0;
        //   3. 重启 HAL_UART_Receive_IT
			HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
    }
}
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2)
    {
				tim_tick_cnt++;
        if (frame_gap_ms < 100) frame_gap_ms++;     // 防止溢出
    }
}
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
