FreeRTOS 整合说明（整合日期：2026-12-17）
================================================

一、版本
  FreeRTOS Kernel V11.3.0（对应 202604 LTS，维护到 2028-04-30）
  来源：https://github.com/FreeRTOS/FreeRTOS-Kernel  tag V11.3.0
  许可证：MIT（见官方仓库 LICENSE.md）

二、目录结构
  FreeRTOS/
    ├── include/                  FreeRTOS 头文件
    ├── src/                      内核源码（tasks/queue/list/timers/event_groups/stream_buffer/croutine）
    ├── port/RVDS/ARM_CM3/        Cortex-M3 的 Keil(ARMCC) 移植层 port.c + portmacro.h
    ├── port/MemMang/heap_4.c     内存管理方案 heap_4（支持内存合并，最常用）
    ├── FreeRTOSConfig.h          本工程定制配置（STM32F103 / 72MHz / 1ms 节拍）
    └── README_整合说明.txt        本文件

三、工程改动
  1. Project/RVMDK（uv4）/iSO-STM32.uvprojx：
     - IncludePath 增加了 FreeRTOS\include 和 FreeRTOS\port\RVDS\ARM_CM3
     - 新增 "FreeRTOS" 分组，加入 7 个内核 .c + port.c + heap_4.c
  2. Project/RVMDK（uv4）/tick.c：
     - 移除原 SysTick_Handler（与 FreeRTOS 冲突）
     - 1ms 节拍逻辑移到 vApplicationTickHook()，RGB/BEEP 行为保持不变
     - 补充 vApplicationStackOverflowHook / vApplicationMallocFailedHook
  3. 原工程已完整备份到：
     D:\工程模板\工程模板\Demo_Code_bak_freertos_20261217

四、中断向量说明
  FreeRTOSConfig.h 中做了如下重映射：
    vPortSVCHandler     -> SVC_Handler
    xPortPendSVHandler  -> PendSV_Handler
    xPortSysTickHandler -> SysTick_Handler
  即 SVC / PendSV / SysTick 三个中断交给 FreeRTOS 内核。
  注意：User/stm32f10x_it.c 里也有这三个函数的空实现，但它没有加入工程，
  所以不会冲突。若以后把它加入工程，必须注释掉这三个函数。

五、如何在代码中使用
  在 main.c 里：
    #include "FreeRTOS.h"
    #include "task.h"

    int main(void)
    {
        /* 你的硬件初始化（RGB_Init / BEEP_Init / USART 等）*/
        xTaskCreate(MyTask, "MyTask", 128, NULL, 2, NULL);
        vTaskStartScheduler();   /* 启动后不会返回 */
        while(1);
    }
  SysTick 由 vTaskStartScheduler() 自动初始化，不要再调用 SysTick_Config。
  Tick_Get_ms() 仍可用（在 tick hook 中继续递增）。

六、注意事项
  - configTOTAL_HEAP_SIZE 设为 12KB，若任务/队列较多不够用可调大（STM32F103 典型有 20~64KB RAM）。
  - 若遇到 HardFault，多为栈溢出：调大任务栈或 configTOTAL_HEAP_SIZE。
  - MDK 编译器需为 ARMCC v5（AC5）：RVDS/ARM_CM3 移植层使用 ARMCC 汇编语法，
    若用 AC6 需换成 GCC/ARM_CM3 移植层或开启兼容。
