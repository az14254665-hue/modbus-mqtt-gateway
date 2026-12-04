#ifndef __FLASH_SEQ_H
#define __FLASH_SEQ_H

#include "main.h"

#define FLASH_SEQ_ADDR    0x0800C000UL
#define FLASH_SEQ_SECTOR  FLASH_SECTOR_3
#define FLASH_SEQ_SLOTS   (16 * 1024 / 4)   /* 4096 */

void     flash_seq_init(void);
uint32_t flash_seq_get_last(void);
uint8_t  flash_seq_append(uint32_t seq);
uint8_t  flash_seq_erase(void);

#endif
