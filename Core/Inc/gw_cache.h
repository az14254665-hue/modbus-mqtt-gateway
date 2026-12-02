#ifndef __GW_CACHE_H
#define __GW_CACHE_H

#include "main.h"

/* 200 条 × 20 字节 = 4KB（比手册的 200×32=6.4KB 更省） */
#define GW_CACHE_SIZE  200

typedef struct {
    uint8_t  slave_id;
    uint8_t  reg_count;
    uint8_t  is_exception;
    uint8_t  pad;
    uint16_t regs[4];
    uint32_t ts;
    uint32_t seq;          /* 全局递增序号 */
} gw_cache_entry_t;

void     gw_cache_init(void);

/* 入队。返回 1 = 正常入队；0 = 环满，丢了最老的一条 */
uint8_t  gw_cache_push(const gw_cache_entry_t *e);

/* 看队头，不出队。返回 1 = 有数据，0 = 空 */
uint8_t  gw_cache_peek(gw_cache_entry_t *e);

/* 出队（发送成功后调用） */
void     gw_cache_pop(void);

uint16_t gw_cache_count(void);
uint32_t gw_cache_drop_count(void);   /* 累计丢弃条数，不允许静默丢 */

#endif
