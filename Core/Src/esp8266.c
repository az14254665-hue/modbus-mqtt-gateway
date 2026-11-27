#include "esp8266.h"
#include "stdio.h"
#include "string.h"
#include "usart.h"

static char esp_buf[256]; 

at_result_t esp_at_cmd(const char *cmd, uint32_t timeout_ms)
{
		uint8_t 	ch;
		uint32_t 	rx_count	= 0;
		uint32_t	start_tick;
		uint32_t	idx	= 0;
		uint32_t 	line_start	=	0;
		
	memset(esp_buf, 0 , sizeof(esp_buf));
    /* 2. 发 cmd */
	HAL_UART_Transmit(&huart1, (uint8_t *)cmd, strlen(cmd), HAL_MAX_DELAY);
    /* 3. 发 "\r\n" */
	HAL_UART_Transmit(&huart1, (uint8_t *)"\r\n", 2, HAL_MAX_DELAY);
	
    start_tick = HAL_GetTick();
    
    while((HAL_GetTick() - start_tick) < timeout_ms)
    {
		/* 4a. 收一个字节，超时给 10ms（短，让外层总超时说话） */
        if(HAL_UART_Receive(&huart1, &ch, 1, 10) != HAL_OK)
            continue;	/* 这 10ms 没收到，回外层继续等 */
		
		rx_count ++;
		
		/* 4b. 追加到 esp_buf，防止越界 */
		if(idx < sizeof(esp_buf) - 1)
		{
			esp_buf[idx++] = ch;
			esp_buf[idx]   = '\0';
		}
		
		
		/* 4c. 收到 '\n' 说明一行结束 → 判断这一行 */
		if(ch == '\n')
		{
			while (line_start < idx && (esp_buf[line_start] == '\r' || esp_buf[line_start] == '\n'))
				line_start++;
			int32_t len = (int32_t)idx - (int32_t)line_start - 1;
			if(len > 0 && esp_buf[line_start + len - 1] == '\r')
				len --;
			if(len == 2 && memcmp(&esp_buf[line_start], "OK", 2) == 0)
				return AT_OK;
			if(len == 4 && memcmp(&esp_buf[line_start], "FAIL", 4) == 0)
				return AT_FAIL;
			if(len == 5 && memcmp(&esp_buf[line_start], "ERROR", 5) == 0)
				return AT_ERROR;
			line_start = idx;
		}
    }
	if(rx_count == 0)
		return AT_NO_LINK;
	return AT_TIMEOUT;
}

const char *esp_get_rx_buf(void)
{
    return esp_buf;
}

/* 从 buf 里抠 "+CIFSR:STAIP,\"x.x.x.x\"" 的 IP 到 out
 * 返回 1 成功，0 失败。out 至少 16 字节。 */
uint8_t esp_parse_staip(const char *buf, char *out)
{
    const char *p;
    uint8_t n = 0;

    /* 1. 找 "STAIP," 这个标志 */
    p = strstr(buf, "STAIP,");
    if (p == NULL)
        return 0;

    /* 2. 跳过 "STAIP," 本身 */
    p += 6; 

    /* 3. 跳过开头的引号 */
    if(*p == '"')
		p ++;

    /* 4. 拷贝到 out，遇 '"' 或结束就停 */
	while(*p != '\0' && *p != '"' && n < 15)
		out[n++] = *p++;

    /* 5. 收尾 */
	out[n] = '\0';

    return (n > 0) ? 1 : 0;
}

uint16_t at_recv_bytes(uint8_t *buf, uint16_t count, uint32_t timeout_ms)
{
    uint32_t start_tick = HAL_GetTick();
    uint16_t i = 0;

    if (buf == NULL || count == 0)
        return 0;

    while (i < count && (HAL_GetTick() - start_tick) < timeout_ms)
    {
        uint32_t elapsed = HAL_GetTick() - start_tick;
		uint32_t remain = timeout_ms - elapsed;

        if (HAL_UART_Receive(&huart1, &buf[i], 1, remain) != HAL_OK)
            continue;

        i++;
    }
    return i;
}

uint8_t at_wait_char(char c, uint32_t timeout_ms)
{
	uint32_t start_tick = HAL_GetTick();
	uint8_t	 ch;
	
	while( HAL_GetTick() - start_tick < timeout_ms)
	{
		uint32_t elapsed = HAL_GetTick() - start_tick;
		uint32_t remain = timeout_ms - elapsed;
		
		if(HAL_UART_Receive(&huart1, &ch, 1, remain) != HAL_OK)
			continue;
		
		if(ch == (uint8_t)c)
			return 1;
	}
	return 0;
}

uint8_t at_wait_str(const char *s, uint32_t timeout_ms)
{
	static char buf[256];
	uint32_t start_tick = HAL_GetTick();
	uint32_t idx = 0;
	uint8_t ch;
	uint32_t elapsed = HAL_GetTick() - start_tick;
	uint32_t remain = timeout_ms - elapsed;
	
	if(s == NULL || s[0] == '\0')
		return 0;
	
	memset(buf, 0, sizeof(buf));
	
	while( HAL_GetTick() - start_tick < timeout_ms)
	{
		uint32_t elapsed = HAL_GetTick() - start_tick;
		uint32_t remain = timeout_ms - elapsed;
		
		if(HAL_UART_Receive(&huart1, &ch, 1, remain) != HAL_OK)
			continue;
		
		if(idx < sizeof(buf) - 1)
		{
			buf[idx++] 	= ch;
			buf[idx] 	= '\0';
		}
		
		if(strstr(buf, s) != NULL)
			return 1;
	}
	return 0;
}
