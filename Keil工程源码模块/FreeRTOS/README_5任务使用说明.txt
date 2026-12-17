FreeRTOS 5 任务实现说明（2026-12-17）
========================================

一、实现的 5 个功能（每个功能一个独立任务）
  1. RGB 七色灯任务 (Task_RGB)   ：点亮时每 500ms 换一种颜色
  2. 蜂鸣器任务   (Task_BEEP)    ：开启时 500ms 响 / 500ms 停
  3. 按键任务     (Task_KEY)     ：KEY1 切换 LED，KEY2 切换蜂鸣器
  4. 串口命令任务 (Task_UART)    ：解析 0~4 命令
  5. DHT11 任务   (Task_DHT11)   ：每 2 秒采集温湿度并打印

二、操作方式
  串口（115200-8-N-1）发送单个数字：
    1 = LED 亮（七色循环）   2 = LED 灭
    3 = 蜂鸣器响（通断）     4 = 蜂鸣器停
    0 = 全部关闭
  按键：
    KEY1 (PA0)   = 开/关 LED
    KEY2 (PC13)  = 开/关蜂鸣器
  上电 2 秒后串口每 2 秒输出一次温湿度。

三、关键改动（相对原裸机程序）
  - main.c 完全重写：初始化后创建 5 个任务，调用 vTaskStartScheduler()。
  - 任务间共享状态用互斥量(g_stateMutex)保护；串口打印用 g_uartMutex 保护，
    避免多个任务同时发送导致字符串交错。
  - 500ms / 2s 定时改用 vTaskDelay()，不再依赖轮询 SysTick。
  - tick.c：SysTick 交给 FreeRTOS；原来的 RGB/BEEP 节拍移到 tick hook 之后
    进一步改为任务内软件计数实现（响应更快）。
  - dht11.c：重大修改。原驱动会"接管"SysTick 做微秒延时，在 FreeRTOS 下
    会破坏系统节拍。现改为基于循环计时的微秒延时 + taskENTER_CRITICAL()
    保护时序，不再碰 SysTick。这是能在 RTOS 下稳定读数的关键。
  - 中断优先级：main 中改为 NVIC_PriorityGroup_4（FreeRTOS 要求）。

四、任务优先级与栈
  RGB=2, BEEP=2, DHT11=2, KEY=3, UART=3
  栈：RGB/BEEP/KEY=128 字，UART=192 字，DHT11=256 字（含 sprintf 需较大栈）

五、验证
  已用 Keil ARMCC v5.05 逐一编译全部 22 个实际参与工程的文件，全部通过。
  （serial_display.c 不在工程内，且原文件有 Dht11Data 未定义的历史错误，未修改。）

六、备份
  整合前工程备份：D:\工程模板\工程模板\Demo_Code_bak_freertos_20261217
  桌面同步副本：桌面\Demo_Code\Keil工程源码模块\（含 main.c、各模块、FreeRTOS、工程文件）

七、常见问题
  - 若编译提示堆不足：调大 FreeRTOSConfig.h 的 configTOTAL_HEAP_SIZE（现 12KB）。
  - 若 HardFault：多为任务栈溢出，调大对应任务栈或堆。
  - 按键/串口中断优先级数值(1/2)小于 configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY(5)，
    这些 ISR 里没有调用任何 FreeRTOS API，是安全的；如需在 ISR 中发信号，
    须改用 xQueueSendFromISR 等 FromISR 版本并把优先级降到 >=5。
