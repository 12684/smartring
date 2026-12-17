/* tick.c - 1ms 时基
 *
 * 整合 FreeRTOS 后：SysTick 由 FreeRTOS 内核接管（在 vTaskStartScheduler 中初始化），
 * 原来 SysTick_Handler 里的 RGB / 蜂鸣器节拍逻辑移到 vApplicationTickHook() 中，
 * 由 FreeRTOS 每 1ms 回调一次，行为与原来一致。
 */
#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include "tick.h"
#include "beep.h"
#include "rgb.h"

static volatile uint32_t s_tick_ms = 0;

void Tick_Init(void)
{
    /* SysTick 现在由 FreeRTOS 初始化，这里保留空函数以兼容原有 main.c 调用。
     * 若仍想裸机运行（不启动 RTOS），可在此恢复 SysTick_Config(SystemCoreClock/1000)
     * 并自行提供 SysTick_Handler，但与 FreeRTOS 不能同时存在。 */
}

uint32_t Tick_Get_ms(void)
{
    return s_tick_ms;
}

/* FreeRTOS 每 1ms 在 SysTick 中断中回调（configUSE_TICK_HOOK = 1） */
void vApplicationTickHook(void)
{
    s_tick_ms++;

    RGB_Tick();       /* 500ms per color while LED is on */
    BEEP_Tick();      /* 500ms on / 500ms off while buzzer is running */
}

/* 栈溢出钩子：configCHECK_FOR_STACK_OVERFLOW = 2 时必须提供 */
void vApplicationStackOverflowHook( TaskHandle_t xTask, char *pcTaskName )
{
    ( void ) xTask;
    ( void ) pcTaskName;
    taskDISABLE_INTERRUPTS();
    for( ;; );
}

/* 内存分配失败钩子：configUSE_MALLOC_FAILED_HOOK = 1 时必须提供 */
void vApplicationMallocFailedHook( void )
{
    taskDISABLE_INTERRUPTS();
    for( ;; );
}
