#include "esp8266.h"
#include "stdio.h"
#include "string.h"

extern UART_HandleTypeDef huart1;

at_result_t esp_at_cmd(const char *cmd, uint32_t timeout_ms)
{
    static char buf[256];        /* static，别放栈上 */
    static char tmp[8];
    /* 1. 清 buf */
		memset(buf, 0 , sizeof(buf));
    /* 2. 发 cmd */
		HAL_UART_Transmit(&huart1, (uint8_t *)cmd, strlen(cmd), HAL_MAX_DELAY);
    /* 3. 发 "\r\n" */
		HAL_UART_Transmit(&huart1, (uint8_t *)"\r\n", 2, HAL_MAX_DELAY);
    /* 4. 循环：收字节 → 追加 → strstr 查 expect */
		
    /* 5. 总超时用 HAL_GetTick() 算 */
	
    /* 6. 收到返回 1，超时返回 0 */
}
