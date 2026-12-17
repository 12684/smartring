/*
 * FreeRTOSConfig.h - STM32F103 (Cortex-M3, 72MHz) + Keil MDK (ARMCC)
 * 针对本工程定制，FreeRTOS Kernel V11.3.0 (202604 LTS)
 */

#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include "stm32f10x.h"

/* 让 FreeRTOS 的中断优先级位数与 Cortex-M3 匹配 */
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY         0x0f
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY    5
#define configKERNEL_INTERRUPT_PRIORITY                 (configLIBRARY_LOWEST_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configMAX_SYSCALL_INTERRUPT_PRIORITY            (configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << (8 - configPRIO_BITS))
#define configPRIO_BITS                                 4

/* 硬件时钟 */
#define configCPU_CLOCK_HZ                              ( SystemCoreClock )
#define configTICK_RATE_HZ                              ( 1000 )            /* 1ms 节拍，与原 tick.c 一致 */

/* 内核行为 */
#define configUSE_PREEMPTION                            1
#define configUSE_TIME_SLICING                          1
#define configUSE_IDLE_HOOK                             0
#define configUSE_TICK_HOOK                             1                   /* 启用 tick hook，保留 RGB/BEEP 节拍 */
#define configUSE_16_BIT_TICKS                          0
#define configUSE_PORT_OPTIMISED_TASK_SELECTION         0

/* 内存 / 任务 */
#define configMINIMAL_STACK_SIZE                        ( ( uint16_t ) 128 )
#define configTOTAL_HEAP_SIZE                           ( ( size_t ) ( 12 * 1024 ) )
#define configMAX_TASK_NAME_LEN                         ( 16 )
#define configMAX_PRIORITIES                            ( 7 )
#define configIDLE_SHOULD_YIELD                         1

/* 可选内核对象 */
#define configUSE_MUTEXES                               1
#define configUSE_RECURSIVE_MUTEXES                     1
#define configUSE_COUNTING_SEMAPHORES                   1
#define configUSE_QUEUE_SETS                            0
#define configUSE_TASK_NOTIFICATIONS                    1
#define configTASK_NOTIFICATION_ARRAY_ENTRIES           1
#define configUSE_TRACE_FACILITY                        0
#define configUSE_STATS_FORMATTING_FUNCTIONS            0

/* API 裁剪开关：用到的函数必须在此显式置 1，否则 task.h 不会声明、
 * tasks.c 也不会编译对应函数，链接时报 L6218E Undefined symbol。
 * vTaskDelay 是本工程 5 个任务都要用的，必须打开。 */
#define INCLUDE_vTaskDelay                              1
#define INCLUDE_vTaskDelayUntil                         1
#define INCLUDE_vTaskDelete                             1
#define INCLUDE_vTaskSuspend                            1
#define INCLUDE_xTaskGetSchedulerState                  1
#define INCLUDE_uxTaskGetStackHighWaterMark             1

/* 软件定时器 */
#define configUSE_TIMERS                                1
#define configTIMER_TASK_PRIORITY                       ( configMAX_PRIORITIES - 1 )
#define configTIMER_QUEUE_LENGTH                        10
#define configTIMER_TASK_STACK_DEPTH                    128

/* 队列/信号量等依赖 */
#define configSUPPORT_DYNAMIC_ALLOCATION                1
#define configSUPPORT_STATIC_ALLOCATION                 0

/* 栈溢出检查：1=常量填充 2=末尾魔数（更严格） */
#define configCHECK_FOR_STACK_OVERFLOW                  2
#define configUSE_MALLOC_FAILED_HOOK                    1

/* 断言：出错时停在 HardFault 便于调试 */
#define configASSERT( x )                               if( ( x ) == 0 ) { taskDISABLE_INTERRUPTS(); for( ;; ); }

/* 与 CMSIS / ARMCC 的配合 */
#define configUSE_NEWLIB_REENTRANT                      0

/* 中断向量名重映射：让启动文件里的 SVC/PendSV/SysTick 指向 FreeRTOS 的移植层
 * 这样 stm32f10x_it.c / tick.c 里原来的同名函数必须移除（见说明文档）。 */
#define vPortSVCHandler        SVC_Handler
#define xPortPendSVHandler     PendSV_Handler
#define xPortSysTickHandler    SysTick_Handler

#endif /* FREERTOS_CONFIG_H */
