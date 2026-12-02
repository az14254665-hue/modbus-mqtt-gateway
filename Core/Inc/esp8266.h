#ifndef __ESP8266_H
#define __ESP8266_H

#include "main.h"

typedef enum {
    AT_OK       = 1,   /* 收到整行 OK */
    AT_FAIL     = 2,   /* 收到整行 FAIL（连接失败） */
    AT_ERROR    = 3,   /* 收到整行 ERROR（参数/语法错） */
    AT_TIMEOUT  = 4,   /* 超时，收到过字节；此时可用 esp_get_rx_buf() 看回什么了 */
    AT_NO_LINK  = 5,   /* 超时，一个字节都没收到；八成是没接线/波特率错/模块没上电 */
} at_result_t;

/* 发送一条 AT 指令并等待结论。
 * cmd 不含 \r\n，函数内部补。
 * 提前命中 OK/FAIL/ERROR 立即返回，不等满 timeout_ms。 */
at_result_t esp_at_cmd(const char *cmd, uint32_t timeout_ms);

/* 返回最近一次的原始响应。
 * 有效期：直到下一次 esp_at_cmd 调用之前。 */
const char *esp_get_rx_buf(void);

/* 从 buf 里抠 ""+CIFSR:STAIP,\"x.x.x.x\"" 的 IP 到 out。
 * 返回 1 成功，0 失败。out 至少 16 字节。 */
uint8_t esp_parse_staip(const char *buf, char *out);

/* 收固定字节数（原始二进制）。返回实际收到的字节数。 */
uint16_t at_recv_bytes(uint8_t *buf, uint16_t count, uint32_t timeout_ms);

/* 等单个字符出现。返回 1 = 收到，0 = 超时。 */
uint8_t at_wait_char(char c, uint32_t timeout_ms);

/* 等一段字符串出现（只收不发）。返回 1 = 收到，0 = 超时。 */
uint8_t at_wait_str(const char *s, uint32_t timeout_ms);

void at_ring_start(void);
void at_ring_push(const uint8_t *data, uint16_t size);
uint8_t at_ring_get(uint8_t *out);
void at_ring_on_idle(uint16_t size);
void  at_ring_flush(void);
uint32_t at_ring_total_bytes(void);

#endif
