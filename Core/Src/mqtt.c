#include "mqtt.h"
#include "usart.h"
#include "esp8266.h"
#include "stdio.h"
#include "string.h"

#define MQTT_RX_BUF_SIZE 512

#if MQTT_DEBUG
    printf("PUB len=%u: ", len);
    for (uint16_t k = 0; k < len; k++)
        printf("%02X ", pkt[k]);
    printf("\r\n");
#endif

static uint16_t mqtt_write_str(uint8_t *buf, const char *s)
{
	uint16_t len = (uint16_t)strlen(s);
	buf[0] = (uint8_t)(len >> 8);
	buf[1] = (uint8_t)(len & 0xFF);
	memcpy(buf + 2, s, len);
	return(uint16_t)(2 + len);
}

static uint8_t mqtt_encode_remaining(uint32_t len, uint8_t *out)
{
    uint8_t i = 0;
	if(len == 0)
	{
		out[i++] = 0x00;
	}
	else
	{
		while (len > 0)
		{
			uint8_t byte = (uint8_t)(len % 128);
			len /= 128;
			if (len > 0) byte |= 0x80;
			out[i++] = byte;
		} 
	}
    return i;
}

uint16_t mqtt_build_connect(uint8_t *buf, const char *client_id,
                            const char *user, const char *pass)
{
    uint16_t p = 0;
	uint8_t  flags = 0x02;
	
	if(buf == NULL || client_id == NULL)
		return 0;
	
	if(pass && pass[0] && (!user || !user[0]))
		return 0;
	
	buf[p++] = 0x10;
	
	uint16_t rl_pos = p;
	p += 4;
	
	/* ③ Variable Header:协议名 "MQTT" */
	buf[p++] = 0x00;
	buf[p++] = 0x04;
	buf[p++] = 'M';
	buf[p++] = 'Q';
	buf[p++] = 'T';
	buf[p++] = 'T';
	
	/* ④ 协议版本 3.1.1 = 0x04 */
	buf[p++] = 0x04;
	
	/* ⑤ Connect Flags */
	if(user && user[0])
		flags |= 0x80;
	if(pass && pass[0])
		flags |= 0x40;
	buf[p++] = flags;
	
	/* ⑥ Keep Alive = 60 秒(0x003C) */
	buf[p++] = 0x00;
	buf[p++] = 0x3c;
	
	/*载荷：每个字符串先写 2 字节长度，再写内容*/
	p += mqtt_write_str(buf + p, client_id);
	if(user && user[0])
		p += mqtt_write_str(buf + p, user);
	if(pass && pass[0])
		p += mqtt_write_str(buf + p, pass);
    /*回到 buf[1] 填 Remaining Length*/
	uint32_t remaining = p - (rl_pos + 4);
	
	uint8_t rl_buf[4];
	uint8_t rl_len = mqtt_encode_remaining(remaining, rl_buf);
	
	if(rl_len < 4)
		memmove(&buf[rl_pos + rl_len], &buf[rl_pos + 4], remaining);
	
	memcpy(&buf[rl_pos], rl_buf, rl_len);
	
	p = (uint16_t)(rl_pos + rl_len + remaining);
	return p;
}

mqtt_result_t mqtt_connect(const char *host, uint16_t port,
						  const char *client_id,
						  const char *user, const char *pass)
{
	char cmd[128];
	uint8_t pkt[256];
	uint16_t len;
	uint8_t junk[32];
	
	/* === ① 清空残留 === */
	while(HAL_UART_Receive(&huart1, junk, sizeof(junk), 20) == HAL_OK)
	{
		/*丢弃*/
	}
	
	/* === ② TCP 连接 === */
	snprintf(cmd, sizeof(cmd),  "AT+CIPSTART=\"TCP\",\"%s\",%u", host, port);
	if(esp_at_cmd(cmd, 10000) != AT_OK)
		return MQTT_ERR_TCP;
	
	/* === ③ 拼 CONNECT === */
	len = mqtt_build_connect(pkt, client_id, user, pass);
	if(len == 0)
		return MQTT_ERR_SEND;
	
	/* === ④ CIPSEND， 等'>' === */
	snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u\r\n", len);
	HAL_UART_Transmit(&huart1, (uint8_t *)cmd, strlen(cmd), 1000);
	if(!at_wait_char('>', 3000))
		return MQTT_ERR_SEND;
	
	/* === ⑤ 发报文 === */
	HAL_UART_Transmit(&huart1, pkt, len, 1000);
	
    /* === ⑥ 发完后，一次性接收到静默 === */
    static char rxbuf[MQTT_RX_BUF_SIZE];
    uint32_t rx_start = HAL_GetTick();
    uint16_t rx_idx = 0;
    uint8_t  ch;

    memset(rxbuf, 0, sizeof(rxbuf));

    while ((HAL_GetTick() - rx_start) < 5000 && rx_idx < sizeof(rxbuf) - 1)
    {
        uint32_t elapsed = HAL_GetTick() - rx_start;
		uint32_t remain = 5000 - elapsed;
		
		uint32_t rd_to = (rx_idx > 0) ? 600 : 3000;
		if(rd_to > remain)
			rd_to = remain;

        if (HAL_UART_Receive(&huart1, &ch, 1, rd_to) != HAL_OK)
        {
            if (rx_idx > 0)
                break;             /* 收到过东西，现在安静了 → 结束 */
            continue;
        }

        rxbuf[rx_idx++] = (char)ch;
        rxbuf[rx_idx]   = '\0';
    }

    for (uint16_t k = 0; k < rx_idx; k++)
        printf("%02X ", (uint8_t)rxbuf[k]);
    printf("\r\n");

    /* === ⑦ 检查 SEND OK === */
    uint8_t has_sendok = 0;
    for (uint16_t k = 0; k + 7 <= rx_idx; k++)
    {
        if (memcmp(&rxbuf[k], "SEND OK", 7) == 0) { has_sendok = 1; break; }
    }
    if (!has_sendok)
        return MQTT_ERR_SEND;

    /* === ⑧ 找 +IPD,4: 并检查 CONNACK === */
    const char *marker = "+IPD,4:";
    uint16_t ipd_pos = 0;
    uint8_t  found = 0;

    for (uint16_t k = 0; k + 7 <= rx_idx; k++)
    {
        if (memcmp(&rxbuf[k], marker, 7) == 0)
        {
            ipd_pos = (uint16_t)(k + 7);
            found = 1;
            break;
        }
    }

    if (!found || (uint16_t)(ipd_pos + 4) > rx_idx)
        return MQTT_ERR_REFUSED;

    /* CONNACK: 20 02 00 00 */
    if ((uint8_t)rxbuf[ipd_pos + 0] != 0x20 ||
        (uint8_t)rxbuf[ipd_pos + 1] != 0x02 ||
        (uint8_t)rxbuf[ipd_pos + 3] != 0x00)
        return MQTT_ERR_REFUSED;

    return MQTT_OK;
}

uint16_t mqtt_build_publish(uint8_t *buf, const char *topic, const char *payload)
{
	uint16_t p = 0;
	
	
	if(buf == NULL || topic == NULL || payload == NULL)
		return 0;
	
	uint16_t topic_len = (uint16_t)strlen(topic);
	uint16_t payload_len = (uint16_t)strlen(payload);
	
	
	/* ① 固定头：PUBLISH, QoS 0, 不 retain */
	buf[p++] = 0x30;
	
	/* ② Remaining Length */
	uint32_t remaining = 2 + topic_len + payload_len;
	uint8_t rl_buf[4];
	uint8_t rl_len = mqtt_encode_remaining(remaining, rl_buf);
	memcpy(&buf[p], rl_buf, rl_len);
	p += rl_len;
	
	/* ③ 主题长度（2 字节大端） */
	buf[p++] = (uint8_t)(topic_len >> 8);
	buf[p++] = (uint8_t)(topic_len & 0xFF);
	
	/* ④ 主题内容 */
    memcpy(&buf[p], topic, topic_len);
    p += topic_len;
	
	/* ⑤ 载荷 */
	memcpy(&buf[p], payload, payload_len);
	p += payload_len;
	
	return p;
}

mqtt_result_t mqtt_publish(const char *topic, const char *payload)
{
	char cmd[128];
	uint8_t pkt[256];
	uint16_t len;
	static char rxbuf[MQTT_RX_BUF_SIZE];
	uint32_t rx_start;
	uint32_t rx_idx = 0;
	uint8_t ch;
	
	/* ① 拼报文 */
	len = mqtt_build_publish(pkt, topic, payload);
	if(len == 0)
		return MQTT_ERR_SEND;
	
	/* ② CIPSEND */
	snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u\r\n", len);
	HAL_UART_Transmit(&huart1, (uint8_t *)cmd, strlen(cmd), 1000);
	if(!at_wait_char('>', 3000))
		return MQTT_ERR_SEND;
	
	/* ③ 发报文 */
	HAL_UART_Transmit(&huart1, pkt, len, 1000);
	
	/* ④ 收回应（QoS0 没有 PUBACK，只有 SEND OK） */
	memset(rxbuf, 0, sizeof(rxbuf));
	rx_start = HAL_GetTick();
	
	while((HAL_GetTick() - rx_start) < 3000 && rx_idx < sizeof(rxbuf) - 1)
	{
		uint32_t elapsed = HAL_GetTick() - rx_start;
		uint32_t remain = 3000 - elapsed;
		uint32_t rd_to = (rx_idx > 0) ? 600 : 2000;
		if(rd_to > remain)
			rd_to = remain;
		if(HAL_UART_Receive(&huart1, &ch, 1, rd_to) != HAL_OK)
		{
			if(rx_idx > 0)
				break;
			continue;
		}
		
		rxbuf[rx_idx++] = (char)ch;
		rxbuf[rx_idx] = '\0';
	}
	
	/* ⑤ 检查 SEND OK */
	for(uint16_t k = 0; k + 7 <= rx_idx; k++)
	{
		if(memcmp(&rxbuf[k], "SEND OK", 7) == 0)
			return MQTT_OK;
	}
	
	return MQTT_ERR_SEND;
}
