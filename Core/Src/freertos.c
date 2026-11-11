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
#include "main.h"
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
    printf("hello %lu  tim=%lu\r\n,drop=%lu\r\n", (unsigned long)i++, (unsigned long)drop_count, (unsigned long)tim_tick_cnt);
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
	uint32_t frame_cnt = 0;
  /* Infinite loop */
  for(;;)
  {
		if(osMessageQueueGet(frameQueueHandle, &f, NULL, osWaitForever) == osOK)
		{
			frame_cnt++;
			
			if(f.is_exception)
			{
				printf("S%u: EXCEPTION %02X\r\n", f.slave_addr, f.except_code);
			}
			else
			{
				printf("S%u:", f.slave_addr);
				for(uint8_t k = 0; k < f.reg_count; k++)
				{
					printf(" r%d=%u", k, f.regs[k]);
				}
				printf("  [%lu]\r\n", (unsigned long)f.timestamp);
			}
		}
  }
  /* USER CODE END StartTaskProcess */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

