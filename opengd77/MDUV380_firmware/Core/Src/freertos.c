/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
  ******************************************************************************
  * @attention
  *
  * <h2><center>&copy; Copyright (c) 2020 STMicroelectronics.
  * All rights reserved.</center></h2>
  *
  * This software component is licensed by ST under Ultimate Liberty license
  * SLA0044, the "License"; You may not use this file except in compliance with
  * the License. You may obtain a copy of the License at:
  *                             www.st.com/SLA0044
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stddef.h>
#include <string.h>
#include <sys/types.h>
#include "functions/memGuard.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
   
/* USER CODE END FunctionPrototypes */

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
// TA8BMO: the memory guard (application/include/functions/memGuard.h)
#define MEM_GUARD_MAGIC       0x4D47A5C3u
#define MEM_GUARD_PAINT       0xA5A5A5A5u
#define MEM_GUARD_SP_MARGIN   256u          // bytes below the main stack pointer left unpainted

typedef struct
{
	uint32_t magic;
	uint32_t kind;
	uint32_t count;
	char     name[MEM_GUARD_NAME_LEN];
	uint32_t check;
} memGuardRecord_t;

// CCM, not cleared at start-up (.ccmnoload): a restart keeps it. At power on the CCM holds anything, and magic and
// check don't agree
__attribute__((section(".ccmnoload"))) static memGuardRecord_t memGuardRecord;

extern uint32_t _estack;
extern char end;// the linker's end of .bss, where the newlib heap starts
extern caddr_t _sbrk(int incr);

static uint32_t memGuardCheckOf(const memGuardRecord_t *r)
{
	const uint32_t *w = (const uint32_t *)r;
	uint32_t c = 0x811C9DC5u;

	for (size_t i = 0; i < (offsetof(memGuardRecord_t, check) / sizeof(uint32_t)); i++)
	{
		c = (c ^ w[i]) * 16777619u;
	}
	return c;
}

static bool memGuardIsValid(void)
{
	return ((memGuardRecord.magic == MEM_GUARD_MAGIC) && (memGuardRecord.kind <= MEM_GUARD_FAULT_HEAP) &&
			(memGuardRecord.check == memGuardCheckOf(&memGuardRecord)));
}

static void memGuardRecordFault(memGuardFaultKind_t kind, const char *name)
{
	if (memGuardIsValid() == false)
	{
		memset(&memGuardRecord, 0, sizeof(memGuardRecord));
	}
	memGuardRecord.magic = MEM_GUARD_MAGIC;
	memGuardRecord.kind = kind;
	memGuardRecord.count++;
	memset(memGuardRecord.name, 0, sizeof(memGuardRecord.name));
	if (name != NULL)
	{
		strncpy(memGuardRecord.name, name, (sizeof(memGuardRecord.name) - 1));
	}
	memGuardRecord.check = memGuardCheckOf(&memGuardRecord);
}

// A task's stack ran past its end: what lies below it (another task's stack, or the heap's own records) is already
// overwritten. Recorded, then a clean restart, rather than running on with that
void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
	(void)xTask;
	taskDISABLE_INTERRUPTS();
	memGuardRecordFault(MEM_GUARD_FAULT_STACK, pcTaskName);
	NVIC_SystemReset();
}

// pvPortMalloc() returns NULL to its caller as before; this only records it
void vApplicationMallocFailedHook(void)
{
	memGuardRecordFault(MEM_GUARD_FAULT_HEAP,
			((xTaskGetSchedulerState() == taskSCHEDULER_NOT_STARTED) ? "start-up" : pcTaskGetName(NULL)));
}

// From the newlib heap's end (sbrk) to just below the stack pointer, before anything runs on the main stack but
// main() itself. After the scheduler starts, the main stack is the interrupts' stack
// Where the gap starts, kept from memGuardPaintMsp(): _sbrk() can't be asked from a task. It compares the heap's end
// with the stack pointer of whoever calls it, and a task's stack lies below .bss: it then answers -1, and a scan from
// there went from address 0 through the reserved areas (a bus fault: the radio froze on the RAM page)
static uint32_t *memGuardGapStart = NULL;

void memGuardPaintMsp(void)
{
	uint32_t start = (((uint32_t)_sbrk(0)) + 3u) & ~3u;
	uint32_t *top = (uint32_t *)((__get_MSP() - MEM_GUARD_SP_MARGIN) & ~3u);
	uint32_t *p;

	if ((start < (uint32_t)&end) || (start >= (uint32_t)top))
	{
		return;// no gap to paint, or sbrk failed: nothing is measured
	}

	memGuardGapStart = (uint32_t *)start;
	for (p = memGuardGapStart; p < top; p++)
	{
		*p = MEM_GUARD_PAINT;
	}
}

uint32_t memGuardGapFreeBytes(void)
{
	const uint32_t *p = memGuardGapStart;
	const uint32_t *top = (const uint32_t *)&_estack;

	if (p == NULL)
	{
		return 0;
	}
	uint32_t run = 0, best = 0;

	while (p < top)
	{
		if (*p++ == MEM_GUARD_PAINT)
		{
			run++;
			if (run > best)
			{
				best = run;
			}
		}
		else
		{
			run = 0;
		}
	}
	return (best * sizeof(uint32_t));
}

memGuardFaultKind_t memGuardGetFault(char name[MEM_GUARD_NAME_LEN], uint32_t *count)
{
	if (memGuardIsValid() == false)
	{
		name[0] = 0;
		*count = 0;
		return MEM_GUARD_FAULT_NONE;
	}
	memcpy(name, memGuardRecord.name, MEM_GUARD_NAME_LEN);
	name[MEM_GUARD_NAME_LEN - 1] = 0;
	*count = memGuardRecord.count;
	return (memGuardFaultKind_t)memGuardRecord.kind;
}

void memGuardClearFault(void)
{
	memset(&memGuardRecord, 0, sizeof(memGuardRecord));
}
     
/* USER CODE END Application */

