/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdio.h"
#include "stdlib.h"
#include "main.h"
#include "task.h"
#include "tim.h"
#include "wifi_config.h"
#include "esp8266.h"
#include "string.h"
#include "mqtt.h"
#include "usart.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
extern uint32_t i;
extern uint32_t drop_count;
extern uint32_t	tim_tick_cnt;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
#define GW_SLAVE_NUM   4

typedef struct {
    uint16_t regs[4];
    uint8_t  reg_count;
    uint8_t  is_exception;
    uint8_t  valid;        /* 1 = 数据就绪。必须最后写 */
    uint32_t ts;
} gw_snapshot_t;

static gw_snapshot_t g_gw[GW_SLAVE_NUM];

#define DEVICE_ID   "stm32gw"

osThreadId_t TaskWifiHandle;
const osThreadAttr_t TaskWifi_attributes = {
  .name = "TaskWifi",
  .stack_size = 640 * 4,          /* 512 字 = 2048 字节  + json[96]*/
  .priority = (osPriority_t) osPriorityBelowNormal,   /* 7，比 Heartbeat(8) 还低 */
};
/* USER CODE END Variables */
/* Definitions for TaskPoll */
osThreadId_t TaskPollHandle;
const osThreadAttr_t TaskPoll_attributes = {
  .name = "TaskPoll",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal2,
};
/* Definitions for TaskHeartbeat */
osThreadId_t TaskHeartbeatHandle;
const osThreadAttr_t TaskHeartbeat_attributes = {
  .name = "TaskHeartbeat",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal1,
};
/* Definitions for TaskProcess */
osThreadId_t TaskProcessHandle;
const osThreadAttr_t TaskProcess_attributes = {
  .name = "TaskProcess",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal3,
};
/* Definitions for frameQueue */
osMessageQueueId_t frameQueueHandle;
const osMessageQueueAttr_t frameQueue_attributes = {
  .name = "frameQueue"
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartTaskPoll(void *argument);
void StartTaskHeartbeat(void *argument);
void StartTaskProcess(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/* Hook prototypes */
void configureTimerForRunTimeStats(void);
unsigned long getRunTimeCounterValue(void);

/* USER CODE BEGIN 1 */
/* Functions needed when configGENERATE_RUN_TIME_STATS is on */
void StartTaskWifi(void *argument);

void configureTimerForRunTimeStats(void)
{
    HAL_TIM_Base_Start(&htim5);
}

unsigned long getRunTimeCounterValue(void)
{
    return (unsigned long)__HAL_TIM_GET_COUNTER(&htim5);
}
/* USER CODE END 1 */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* Create the queue(s) */
  /* creation of frameQueue */
  frameQueueHandle = osMessageQueueNew (16, sizeof(ModbusFrame_t), &frameQueue_attributes);

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of TaskPoll */
  TaskPollHandle = osThreadNew(StartTaskPoll, NULL, &TaskPoll_attributes);

  /* creation of TaskHeartbeat */
  TaskHeartbeatHandle = osThreadNew(StartTaskHeartbeat, NULL, &TaskHeartbeat_attributes);

  /* creation of TaskProcess */
  TaskProcessHandle = osThreadNew(StartTaskProcess, NULL, &TaskProcess_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  TaskWifiHandle = osThreadNew(StartTaskWifi, NULL, &TaskWifi_attributes);
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartTaskPoll */
/**
  * @brief  Function implementing the TaskPoll thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartTaskPoll */
void StartTaskPoll(void *argument)
{
  /* USER CODE BEGIN StartTaskPoll */
  /* Infinite loop */
  for(;;)
  {
    mb_poll();
    osDelay(10);
  }
  /* USER CODE END StartTaskPoll */
}

/* USER CODE BEGIN Header_StartTaskHeartbeat */
/**
* @brief Function implementing the TaskHeartbeat thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskHeartbeat */
void StartTaskHeartbeat(void *argument)
{
  /* USER CODE BEGIN StartTaskHeartbeat */
  /* Infinite loop */
  for(;;)
  {		
		if((i % 4) == 0)
			printf("hello %lu\r\n", (unsigned long)i);
		
		if((i % 10) == 0)
		{
			printf("STACK: Poll=%u Process=%u HB=%u WIFI=%u\r\n",
				(unsigned)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskPollHandle),
				(unsigned)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskProcessHandle),
				(unsigned)uxTaskGetStackHighWaterMark(NULL),
				(unsigned)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskWifiHandle));
		}
		if((i % 60 ) == 0)
		{
			static char rt_buf[512];
			vTaskGetRunTimeStats(rt_buf);
			printf("\r\n=== CPU ===\r\n%s\r\n", rt_buf);
		}
		
		i++;
		
		HAL_GPIO_TogglePin(GPIOC, LED_Pin);
		osDelay(500);
  }
  /* USER CODE END StartTaskHeartbeat */
}

/* USER CODE BEGIN Header_StartTaskProcess */
/**
* @brief Function implementing the TaskProcess thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartTaskProcess */
void StartTaskProcess(void *argument)
{
  /* USER CODE BEGIN StartTaskProcess */
  ModbusFrame_t f;
//	uint32_t frame_cnt = 0;
	
	static uint32_t lat_min = 0xFFFFFFFF;
	static uint32_t lat_max = 0;
	static uint32_t lat_sum = 0;
	static uint32_t lat_cnt = 0;
  /* Infinite loop */
for(;;)
{
    if(osMessageQueueGet(frameQueueHandle, &f, NULL, osWaitForever) == osOK)
    {
		/* ===== M15: 更新快照 ===== */
		uint8_t sidx = (uint8_t)(f.slave_addr - 1);
		if (sidx < GW_SLAVE_NUM)
		{
			g_gw[sidx].regs[0] = f.regs[0];
			g_gw[sidx].regs[1] = f.regs[1];
			g_gw[sidx].regs[2] = f.regs[2];
			g_gw[sidx].regs[3] = f.regs[3];
			g_gw[sidx].reg_count    = f.reg_count;
			g_gw[sidx].is_exception = f.is_exception;
			g_gw[sidx].ts           = f.timestamp;
			g_gw[sidx].valid        = 1;      /* ← 最后写，作为就绪标志 */
		}
		/* ===== 快照更新结束 ===== */

        // 计算延迟
        uint32_t now = HAL_GetTick();
        uint32_t lat = now - f.timestamp;

        lat_cnt++;
        lat_sum += lat;
        if (lat < lat_min) lat_min = lat;
        if (lat > lat_max) lat_max = lat;

        // 打印数据（原有逻辑）
	
				if (f.is_exception)
					{
							printf("S%u: EXCEPTION %02X\r\n", f.slave_addr, f.except_code);
					}
					else
					{
							printf("S%u:", f.slave_addr);
							for (uint8_t k = 0; k < f.reg_count && k < 4; k++)
							{
									printf(" r%d=%u", k, (unsigned)f.regs[k]);
							}
							printf("  [%lu]\r\n", (unsigned long)f.timestamp);
					}


        // 每 20 条打一次统计
        if ((lat_cnt % 20) == 0) {
            printf("LAT: min=%lu avg=%lu max=%lu (n=%lu)\r\n",
                   (unsigned long)lat_min,
                   (unsigned long)(lat_sum / lat_cnt),
                   (unsigned long)lat_max,
                   (unsigned long)lat_cnt);
        }
    }
}
  /* USER CODE END StartTaskProcess */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
void StartTaskWifi(void *argument)
{
  /* USER CODE BEGIN StartTaskWifi */
	at_result_t	 r;
	char ip[16] = {0};
	uint8_t retry;
	uint8_t ip_retry;
	uint8_t mqtt_ready = 0;
	uint8_t flush[64];
	
	at_ring_start(); 
	
	memset(flush, '\r', sizeof(flush));
	HAL_UART_Transmit(&huart1, flush, sizeof(flush), 1000);
	osDelay(500); /* 让它消化掉，回 SEND OK 或超时 */
	
	HAL_UART_Transmit(&huart1, (uint8_t *)"AT+RST\r\n", 8, 1000);
	osDelay(3000);    /* 等 ESP8266 启动（重要！） */
	
	for(retry = 0; retry < 3; retry++)
	{
		r = esp_at_cmd("AT", 2000);
		if(r == AT_OK)
			break;
		osDelay(1000);
	}
	if(r != AT_OK)
	{
		printf("ESP8266 NO RESPONSE, r=%d\r\n", r);
	}
	else
	{
		printf("ESP8266 OK\r\n");
		
		if(esp_at_cmd("AT+CWMODE=1", 2000) != AT_OK)
		{
			printf("CWMODE FAIL\r\n");
		}
		else
		{
			char cmd[128];
			snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"", WIFI_SSID, WIFI_PASS);
			if(esp_at_cmd(cmd, 15000) != AT_OK)
			{
				printf("CWJAP FAIL\r\n");
				const char *p = strstr(esp_get_rx_buf(), "+CWJAP:");
				if (p) {
					int code = atoi(p + 7);    /* 跳过 "+CWJAP:" 7 个字符 */
					printf("CWJAP failed, reason=%d\r\n", code);
				}
			}
			else
			{
				for(ip_retry = 0; ip_retry < 10; ip_retry++)
				{
					if(esp_at_cmd("AT+CIFSR", 3000) == AT_OK &&
						esp_parse_staip(esp_get_rx_buf(), ip) &&
						strcmp(ip, "0.0.0.0") != 0)
					{
						printf("WIFI READY IP=%s\r\n", ip);
						/* ===== 连 broker（只连一次）===== */
						/* 遗嘱：异常断线时 broker 代发 {"online":false} 到 gw/stm32gw/status
						 * 注意：broker 要等 keepalive×1.5 = 90 秒才发现断线 */
						if (mqtt_connect("134.175.137.69", 1883,
										 "stm32gw", "stm32gw", "12345678",
										 "gw/stm32gw/status", "{\"online\":false}") == MQTT_OK)
						{
							printf("MQTT CONNECTED\r\n");
							mqtt_ready = 1;
						}
						else
						{
							printf("MQTT CONNECT FAILED\r\n");
						}
						break;
					}
				}
			}
		}
	}
	
	for(;;)
	{
		if(!mqtt_ready)
		{
			osDelay(5000);
			continue;
		}
				
		uint8_t sent = 0;

		for (uint8_t i = 0; i < GW_SLAVE_NUM; i++)
		{
			if (!g_gw[i].valid)
				continue;
	
			if (g_gw[i].is_exception)
			{
				printf("S%u exception, skip\r\n", i + 1);
				continue;
			}
	
			char topic[48];
			char json[96];
			int n;
	
			snprintf(topic, sizeof(topic), "gw/%s/slave/%u/data", DEVICE_ID, i + 1);
	
			n = snprintf(json, sizeof(json),
						"{\"id\":%u,\"regs\":[%u,%u,%u,%u],\"ts\":%lu}",
						(unsigned)(i + 1),
						(unsigned)g_gw[i].regs[0],
						(unsigned)g_gw[i].regs[1],
						(unsigned)g_gw[i].regs[2],
						(unsigned)g_gw[i].regs[3],
						(unsigned long)g_gw[i].ts);
	
			if (n <= 0 || n >= (int)sizeof(json))
			{
				printf("json build fail n=%d\r\n", n);
				continue;
			}
	
			mqtt_result_t pr = mqtt_publish(topic, json);
			if (pr == MQTT_OK)
				sent++;
			else
				printf("pub S%u fail=%d\r\n", i + 1, pr);
		}
	
		printf("MQTT round done, sent=%u\r\n", sent);
		osDelay(4000);
	}
	/* USER CODE END StartTaskWifi */
}
/* USER CODE END Application */

