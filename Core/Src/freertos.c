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
#include "gw_cache.h"
#include "flash_seq.h"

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

#define DEVICE_ID   "stm32gw"

osThreadId_t TaskWifiHandle;
const osThreadAttr_t TaskWifi_attributes = {
  .name = "TaskWifi",
  .stack_size = 640 * 4,          /* 512 字 = 2048 字节  + json[96]*/
  .priority = (osPriority_t) osPriorityBelowNormal,   /* 7，比 Heartbeat(8) 还低 */
};

static uint32_t g_seq = 0;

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
	flash_seq_init();
	g_seq = flash_seq_get_last();
	
	gw_cache_init();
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
	 static uint32_t last_tick_print = 0;

    if (HAL_GetTick() - last_tick_print >= 60000)
    {
        last_tick_print = HAL_GetTick();
        printf("TICK60: %lu\r\n", (unsigned long)HAL_GetTick());
    }
	  
		if((i % 4) == 0)
			printf("hello %lu\r\n", (unsigned long)i);
		
		if((i % 10) == 0)
		{
			printf("STACK: Poll=%u Process=%u HB=%u WIFI=%u CACHE=%u DROP=%lu\r\n",
				(unsigned)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskPollHandle),
				(unsigned)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskProcessHandle),
				(unsigned)uxTaskGetStackHighWaterMark(NULL),
				(unsigned)uxTaskGetStackHighWaterMark((TaskHandle_t)TaskWifiHandle), 
					gw_cache_count(), (unsigned long)gw_cache_drop_count());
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
        /* ===== M16: 入队缓存 ===== */
        if (!f.is_exception && f.slave_addr >= 1 && f.slave_addr <= 4)
        {
            gw_cache_entry_t ce;
            memset(&ce, 0, sizeof(ce));
            ce.slave_id  = f.slave_addr;
            ce.reg_count = f.reg_count;
            ce.regs[0]   = f.regs[0];
            ce.regs[1]   = f.regs[1];
            ce.regs[2]   = f.regs[2];
            ce.regs[3]   = f.regs[3];
            ce.ts        = f.timestamp;
            ce.seq       = ++g_seq;

            if (gw_cache_push(&ce) == 0)
            {
                printf("CACHE FULL drop=%lu\r\n",
                       (unsigned long)gw_cache_drop_count());
            }
        }

        /*===== M16 END===== */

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
static mqtt_result_t send_one(const gw_cache_entry_t *ce)
{
	char topic[48];
	char json[112];
	int n;
	
	snprintf(topic, sizeof(topic), "gw/%s/slave/%u/data",
	         DEVICE_ID, (unsigned)ce->slave_id);

	n = snprintf(json, sizeof(json),
	             "{\"id\":%u,\"seq\":%lu,\"regs\":[%u,%u,%u,%u],\"ts\":%lu}",
	             (unsigned)ce->slave_id,
	             (unsigned long)ce->seq,
	             (unsigned)ce->regs[0], (unsigned)ce->regs[1],
	             (unsigned)ce->regs[2], (unsigned)ce->regs[3],
	             (unsigned long)ce->ts);

	if (n <= 0 || n >= (int)sizeof(json))
	{
		printf("json trunc n=%d\r\n", n);
		return MQTT_ERR_SEND;
	}

	return mqtt_publish(topic, json);
}

/* 硬复位 ESP8266：拉低 200ms 再拉高 */
static void esp_hard_reset(void)
{
	HAL_GPIO_WritePin(ESP_RST_GPIO_Port, ESP_RST_Pin, GPIO_PIN_RESET);
	osDelay(200);
	HAL_GPIO_WritePin(ESP_RST_GPIO_Port, ESP_RST_Pin, GPIO_PIN_SET);
	osDelay(5000);
	at_ring_flush();
}

static mqtt_result_t reconnect_all(void)
{
	static uint8_t fail_cnt = 0;
	uint8_t i;
	char cmd[128];
	mqtt_result_t rc;

	fail_cnt++;
	printf("reconnect try #%u\r\n", (unsigned)fail_cnt);

	/* 连续失败 ≥2 次 → GPIO 硬复位 */
	if (fail_cnt >= 2)
	{
		printf("ESP8266 hard reset (GPIO)\r\n");
		esp_hard_reset();

		fail_cnt = 0;

		/* AT 探活 */
		for (i = 0; i < 5; i++)
		{
			if (esp_at_cmd("AT", 2000) == AT_OK)
				break;
			osDelay(1500);
		}
		
		if (i == 5)
		{
			printf("AT dead after GPIO reset, rx_total=%lu (still try CWJAP)\r\n",
			       (unsigned long)at_ring_total_bytes());
			at_ring_flush();
		}
		else
		{
			printf("AT alive after reset (try %u)\r\n", (unsigned)(i + 1));
		}
		
		/* 显式重连 WiFi，重试 2 次 */
		esp_at_cmd("AT+CWMODE=1", 3000);
		snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"", WIFI_SSID, WIFI_PASS);

		for (i = 0; i < 2; i++)
		{
			printf("CWJAP try %u...\r\n", (unsigned)(i + 1));
			if (esp_at_cmd(cmd, 25000) == AT_OK)
			{
				printf("CWJAP OK\r\n");
				break;
			}
			printf("CWJAP fail\r\n");
			esp_at_cmd("AT+CWQAP", 2000);    /* ← 清掉旧配置再试 */
			at_ring_flush();
			osDelay(2000);
		}

		/* 打印实际 IP */
		if (esp_at_cmd("AT+CIFSR", 3000) == AT_OK)
			printf("CIFSR: %s\r\n", esp_get_rx_buf());

		osDelay(1000);
	}
	else
	{
		/* 第一次失败：只软重连 */
		esp_at_cmd("AT+CIPCLOSE", 1000);
		at_ring_flush();
	}

	/* 试重连 TCP + MQTT，失败时打印错误码 */
	rc = mqtt_connect("134.175.137.69", 1883,
	                  "stm32gw", "stm32gw", "12345678",
	                  "gw/stm32gw/status", "{\"online\":false}");
	if (rc == MQTT_OK)
	{
		fail_cnt = 0;
		return MQTT_OK;
	}

	printf("mqtt_connect fail=%d\r\n", (int)rc);
	return MQTT_ERR_TCP;
}

void StartTaskWifi(void *argument)
{
  /* USER CODE BEGIN StartTaskWifi */
	at_result_t	 r;
	char ip[16] = {0};
	uint8_t retry;
	uint8_t ip_retry;
	uint8_t mqtt_ready = 0;
	uint8_t sent_since_flash = 0; 
	uint32_t last_sent_seq = 0;
	
	at_ring_start(); 
	
	/* ① 喂更多垃圾字节，把可能卡在 CIPSEND 等待的 ESP8266 挤出来 */
	{
		uint8_t flush[256];                    /* 64 → 256 */
		memset(flush, '\r', sizeof(flush));
		HAL_UART_Transmit(&huart1, flush, sizeof(flush), 2000);
		osDelay(1500);                         /* 500 → 1500，给它时间消化 */
	}
	
	/* ② 复位 ESP8266 */
	HAL_UART_Transmit(&huart1, (uint8_t *)"AT+RST\r\n", 8, 1000);
	osDelay(5000);
	
	/* ③ 清掉启动日志（74880 波特率在 115200 下收到的乱码） */
	at_ring_flush();
	
	/* ④ 探活：5 次，间隔 1.5 秒 */
	for(retry = 0; retry < 3; retry++)
	{
		r = esp_at_cmd("AT", 2000);
		if(r == AT_OK)
			break;
		osDelay(1500);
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
		/* ===== 离线模式：每 10 秒重连 ===== */
		if (!mqtt_ready)
		{
			printf("offline cache=%u drop=%lu\r\n",
			       gw_cache_count(), (unsigned long)gw_cache_drop_count());

			if (reconnect_all() == MQTT_OK)
			{
				printf("MQTT reconnected\r\n");
				mqtt_ready = 1;
			}
			else
			{
				osDelay(10000);
			}
			continue;
		}

		/* ===== 在线模式：有缓存就补传 ===== */
		gw_cache_entry_t ce;
		if (gw_cache_peek(&ce))
		{
			mqtt_result_t rc = send_one(&ce);
			if (rc == MQTT_OK)
			{
				gw_cache_pop();
				
				last_sent_seq = ce.seq; 

				/* M17: 每 10 条存一次 Flash */
				if (++sent_since_flash >= 10)
				{
					sent_since_flash = 0;
					flash_seq_append(last_sent_seq);  
				}          /* ← 成功才出队 */
				
				continue;                /* 立刻发下一条，不 delay */
			}
			else
			{
				printf("send fail=%d cache=%u\r\n", (int)rc, gw_cache_count());
				if (esp_at_cmd("AT+CIPSTATUS", 2000) == AT_OK)
					printf("CIPSTATUS: %s\r\n", esp_get_rx_buf());
				
				mqtt_ready = 0;
				osDelay(1000);
				continue;
			}
		}
		
		if (sent_since_flash > 0 && last_sent_seq != 0)
		{
			printf("FLASH idle flush seq=%lu\r\n", (unsigned long)last_sent_seq);
			flash_seq_append(last_sent_seq);
			sent_since_flash = 0;
		}
		/* 缓存空，100ms 一查 */
		osDelay(100);
	}
	/* USER CODE END StartTaskWifi */
}
/* USER CODE END Application */

