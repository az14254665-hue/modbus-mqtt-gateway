#include "gw_cache.h"
#include "string.h"
#include "FreeRTOS.h"
#include "task.h"

static	gw_cache_entry_t  s_buf[GW_CACHE_SIZE];
static volatile uint16_t  s_head = 0;
static volatile uint16_t  s_tail = 0;
static volatile uint32_t  s_drop = 0;

void gw_cache_init(void)
{
	memset(s_buf, 0, sizeof(s_buf));
	s_head = 0;
	s_tail = 0;
	s_drop = 0;
}

uint8_t gw_cache_push(const gw_cache_entry_t *e)
{	
	uint8_t ok = 1;
	uint16_t next = (s_head + 1) % GW_CACHE_SIZE;
	
	if(next == s_tail)
	{
		taskENTER_CRITICAL();
		s_tail = (s_tail + 1) % GW_CACHE_SIZE;
		s_drop ++;
		taskEXIT_CRITICAL();
		ok = 0;
	}
	
	s_buf[s_head] = *e;
	s_head = next;
	return ok;
}

uint8_t gw_cache_peek(gw_cache_entry_t *e)
{
	if(s_tail == s_head)
		return 0;
	*e = s_buf[s_tail];
	return 1;
}

void gw_cache_pop(void)
{
	if(s_tail != s_head)
		s_tail = (s_tail + 1) % GW_CACHE_SIZE;
}

uint16_t gw_cache_count(void)
{
	return (s_head - s_tail + GW_CACHE_SIZE) % GW_CACHE_SIZE;
}

uint32_t gw_cache_drop_count(void)
{
	return s_drop;
}
