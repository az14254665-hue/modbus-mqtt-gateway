#include "mqtt.h"
#include "usart.h"
#include "esp8266.h"
#include "stdio.h"
#include "string.h"
#include "cmsis_os.h"

#define MQTT_RX_BUF_SIZE 512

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
                            const char *user, const char *pass,
                            const char *will_topic, const char *will_payload)
{
    uint16_t p = 0;
	uint8_t  flags = 0x02;
	uint8_t  has_will = 0;
	
	if(buf == NULL || client_id == NULL)
		return 0;
	
	if(pass && pass[0] && (!user || !user[0]))
		return 0;
	
	/* Will 只有 topic 非空才生效（MQTT 规范：Will Flag=0 时 QoS/Retain 必须为 0） */
	if (will_topic && will_topic[0])
	{
		has_will = 1;
		flags |= 0x04;              /* bit2: Will Flag = 1 */
		flags |= 0x20;              /* bit5: Will Retain = 1（新订阅者立刻收到状态） */
		/* bit3-4: Will QoS = 00（QoS 0） */
	}
	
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
	/* 顺序固定：Client ID → Will Topic → Will Message → Username → Password */
	p += mqtt_write_str(buf + p, client_id);

	if (has_will)
	{
		p += mqtt_write_str(buf + p, will_topic);
		p += mqtt_write_str(buf + p, (will_payload && will_payload[0]) ? will_payload : "");
	}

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
						  const char *user, const char *pass,
						  const char *will_topic, const char *will_payload)
{
	/* === ⓪ 清掉上一次可能残留的 TCP（关键！）=== */
	esp_at_cmd("AT+CIPCLOSE", 1000);
	at_ring_flush();

	char cmd[128];
	uint8_t pkt[256];
	uint16_t len;

	/* === ① TCP 连接 === */
	snprintf(cmd, sizeof(cmd),  "AT+CIPSTART=\"TCP\",\"%s\",%u", host, port);
	if (esp_at_cmd(cmd, 10000) != AT_OK)
	{
		esp_at_cmd("AT+CIPCLOSE", 1000);      /* ← 失败也清 */
		at_ring_flush();
		return MQTT_ERR_TCP;
	}

	/* === ② 拼 CONNECT === */
	len = mqtt_build_connect(pkt, client_id, user, pass, will_topic, will_payload);
	if (len == 0)
	{
		esp_at_cmd("AT+CIPCLOSE", 1000);      /* ← 失败也清 */
		at_ring_flush();
		return MQTT_ERR_SEND;
	}

	/* === ③ CIPSEND，等 '>' === */
	at_ring_flush();
	snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u\r\n", len);
	HAL_UART_Transmit(&huart1, (uint8_t *)cmd, strlen(cmd), 1000);
	if (!at_wait_char('>', 3000))
	{
		esp_at_cmd("AT+CIPCLOSE", 1000);      /* ← 关键：清掉孤儿连接 */
		at_ring_flush();
		return MQTT_ERR_SEND;
	}
	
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
		if(at_ring_get(&ch))
		{
			rxbuf[rx_idx++] = (char)ch;
			rxbuf[rx_idx] = '\0';

			/* +IPD,4: 之后 4 字节 CONNACK 到齐 → 立刻退出，不等满 5 秒 */
			if (rx_idx >= 11)
			{
				uint8_t ready = 0;
				for (uint16_t k = 0; k + 11 <= rx_idx; k++)
				{
					if (memcmp(&rxbuf[k], "+IPD,4:", 7) == 0) { ready = 1; break; }
				}
				if (ready) break;
			}
		}
		else
		{
			osDelay(1);
		}
    }

#if MQTT_DEBUG
    printf("CONN RX(%u): ", rx_idx);
    for (uint16_t k = 0; k < rx_idx; k++)
        printf("%02X ", (uint8_t)rxbuf[k]);
    printf("\r\n");
#endif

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
	at_ring_flush();

	snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%u\r\n", len);
	HAL_UART_Transmit(&huart1, (uint8_t *)cmd, strlen(cmd), 1000);
	if(!at_wait_char('>', 3000))
	{
		printf("PUB: no '>' (len=%u)\r\n", (unsigned)len);
		esp_at_cmd("AT+CIPCLOSE", 1000);      /* ← 关掉，别留孤儿 */
		at_ring_flush();
		return MQTT_ERR_SEND;
	}
	
	/* ③ 发报文 */
	HAL_UART_Transmit(&huart1, pkt, len, 1000);
	
	/* ④ 收回应（QoS0 没有 PUBACK，只有 SEND OK） */
	memset(rxbuf, 0, sizeof(rxbuf));
	rx_start = HAL_GetTick();
	
	while((HAL_GetTick() - rx_start) < 3000 && rx_idx < sizeof(rxbuf) - 1)
	{
        if (at_ring_get(&ch))
		{                               
            rxbuf[rx_idx++] = (char)ch;
            rxbuf[rx_idx]   = '\0';

            /* 收到 SEND OK 立刻退出，不等满 3 秒 */
            if (rx_idx >= 7)
            {
                uint8_t hit = 0;
                for (uint16_t k = 0; k + 7 <= rx_idx; k++)
                {
                    if (memcmp(&rxbuf[k], "SEND OK", 7) == 0) { hit = 1; break; }
                }
                if (hit) break;
            }
        } 
		else 
		{
            osDelay(1);
        }
	}
	
	/* ⑤ 检查 SEND OK */
	for(uint16_t k = 0; k + 7 <= rx_idx; k++)
	{
		if(memcmp(&rxbuf[k], "SEND OK", 7) == 0)
			return MQTT_OK;
	}

	printf("PUB: no SEND OK, rx=%u\r\n", (unsigned)rx_idx);
	esp_at_cmd("AT+CIPCLOSE", 1000);          /* ← 同样关掉 */
	at_ring_flush();
	return MQTT_ERR_SEND;
}
