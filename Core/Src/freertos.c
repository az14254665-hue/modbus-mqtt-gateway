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

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartTaskPoll(void *argument);
void StartTaskHeartbeat(void *argument);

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

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of TaskPoll */
  TaskPollHandle = osThreadNew(StartTaskPoll, NULL, &TaskPoll_attributes);

  /* creation of TaskHeartbeat */
  TaskHeartbeatHandle = osThreadNew(StartTaskHeartbeat, NULL, &TaskHeartbeat_attributes);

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
    printf("hello %lu\r\n", (unsigned long)i++);
    HAL_GPIO_TogglePin(GPIOC, LED_Pin);
    osDelay(500);
  }
  /* USER CODE END StartTaskHeartbeat */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */

