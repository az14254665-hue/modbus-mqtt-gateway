#ifndef __MQTT_H
#define __MQTT_H

#include "main.h"

#define MQTT_DEBUG  0

/* 返回码 */
typedef enum {
    MQTT_OK        = 1,
    MQTT_ERR_TCP   = 2,   /* TCP 连接失败 */
    MQTT_ERR_SEND  = 3,   /* CIPSEND 失败 */
    MQTT_ERR_REFUSED = 4, /* CONNACK 返回非 0 */
} mqtt_result_t;



uint16_t mqtt_build_connect(uint8_t *buf, const char *client_id,
                            const char *user, const char *pass,
                            const char *will_topic, const char *will_payload);


mqtt_result_t mqtt_connect(const char *host, uint16_t port,
						  const char *client_id,
						  const char *user, const char *pass,
						  const char *will_topic, const char *will_payload);

uint16_t mqtt_build_publish(uint8_t *buf, const char *topic, const char *payload);
mqtt_result_t mqtt_publish(const char *topic, const char *payload);


#endif
