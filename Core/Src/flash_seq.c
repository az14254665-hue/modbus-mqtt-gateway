#include "flash_seq.h"
#include "stdio.h"

static uint32_t s_write_idx = 0;
static uint32_t s_last_seq  = 0;

uint32_t flash_seq_get_last(void)
{
	return s_last_seq;
}

void flash_seq_init(void)
{
	uint32_t i, v;

	s_write_idx = 0;
	s_last_seq  = 0;

	for (i = 0; i < FLASH_SEQ_SLOTS; i++)
	{
		v = *(volatile uint32_t *)(FLASH_SEQ_ADDR + i * 4);
		if (v == 0xFFFFFFFF)
			break;
		if (v != 0)                    /* ★ 跳过脏数据 0 */
			s_last_seq = v;
	}
	s_write_idx = i;

	printf("FLASH_SEQ: last=%lu used=%lu/%u\r\n",
	       (unsigned long)s_last_seq,
	       (unsigned long)s_write_idx,
	       (unsigned)FLASH_SEQ_SLOTS);
		   
	CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
	DWT->CYCCNT = 0;
	DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

uint8_t flash_seq_append(uint32_t seq)
{
	HAL_StatusTypeDef st;
	uint32_t addr;
	uint32_t c0, cyc;

	/* 槽位用完 → 擦除扇区，从 0 重来 */
	if (s_write_idx >= FLASH_SEQ_SLOTS)
	{
		s_write_idx = 0;
		if (flash_seq_erase() == 0)
			return 0;
	}

	addr = FLASH_SEQ_ADDR + s_write_idx * 4;

	c0 = DWT->CYCCNT;

	HAL_FLASH_Unlock();
	__disable_irq();

	st = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint64_t)seq);

	__enable_irq();
	HAL_FLASH_Lock();

	cyc = DWT->CYCCNT - c0;

	/* 超过 200us 才打印，正常应该是 16-100us */
	if (cyc > 20000)
		printf("FLASH write %lu us\r\n", (unsigned long)(cyc / 100));

	if (st != HAL_OK)
	{
		printf("FLASH_SEQ: program fail %d\r\n", (int)st);
		return 0;
	}

	s_last_seq = seq;
	s_write_idx++;
	return 1;
}

uint8_t flash_seq_erase(void)
{
	FLASH_EraseInitTypeDef e;
	uint32_t err = 0;
	HAL_StatusTypeDef st;

	e.TypeErase    = FLASH_TYPEERASE_SECTORS;
	e.Banks        = FLASH_BANK_1;
	e.Sector       = FLASH_SECTOR_3;
	e.NbSectors    = 1;
	e.VoltageRange = FLASH_VOLTAGE_RANGE_3;

	HAL_FLASH_Unlock();
	__disable_irq();

	st = HAL_FLASHEx_Erase(&e, &err);

	__enable_irq();
	HAL_FLASH_Lock();

	if (st != HAL_OK)
	{
		printf("FLASH_SEQ: erase fail %d err=%lu\r\n",
		       (int)st, (unsigned long)err);
		return 0;
	}
	return 1;
}
