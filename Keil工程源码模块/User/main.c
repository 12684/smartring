/* main.c - FreeRTOS 5-task demo for STM32F103
 *
 * Tasks:
 *   1) RGB task      : seven-color cycle, 500ms per color (when LED on)
 *   2) Buzzer task   : 500ms on / 500ms off (when buzzer on)
 *   3) Key task      : KEY1 toggles LED, KEY2 toggles buzzer (EXTI events)
 *   4) UART cmd task : commands 1=LED on 2=LED off 3=BEEP on 4=BEEP off 0=all off
 *   5) DHT11 task    : read temperature/humidity every 2s, print to UART
 *
 * Hardware (same as the existing demo):
 *   BEEP -> PA8 | LED_R/G/B -> PB5/PB0/PB1 (common anode)
 *   USART1 TX=PA9 RX=PA10 115200-8-N-1 | DHT11 DATA -> PE6 (4.7k pull-up)
 *   KEY1 -> PA0 (EXTI0) | KEY2 -> PC13 (EXTI13)
 *
 * FreeRTOS Kernel V11.3.0 (202604 LTS). SysTick is owned by the RTOS.
 */
#include "stm32f10x.h"
#include <stdio.h>
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

/* ---- module APIs (extern style, keep original engineering style) ---- */
extern void     BEEP_Init(void);
extern void     BEEP_On(void);
extern void     BEEP_Off(void);
extern void     RGB_Init(void);
extern void     RGB_SetColor(int color);
extern void     RGB_NextColor(void);
extern void     RGB_Off(void);
extern void     USART_Cmd_Init(void);
extern uint8_t  USART_GetCmd(void);
extern void     USART_SendString(const char *s);
extern uint8_t  DHT11_Read(uint8_t data[5]);
extern void     DHT11_CaptureWave(char *buf, uint16_t bufSize);
extern volatile uint8_t DHT11_Diag;   /* 0=OK 1/2=no response 3/4/5=bit timing 6=checksum 7=all-zero */
extern void     KEY_Init(void);
extern uint8_t  KEY_GetEvent(void);

/* ---- shared state ---- */
typedef struct
{
    uint8_t ledOn;
    uint8_t beepOn;
} AppState_t;

static AppState_t g_state = {0, 0};
static SemaphoreHandle_t g_stateMutex = NULL;
static SemaphoreHandle_t g_uartMutex  = NULL;

/* RGB color code: red (matches color_table[0] in rgb.h) */
#define COLOR_RED  0

/* Thread-safe UART print (USART_SendString is blocking) */
static void SafePrint(const char *s)
{
    xSemaphoreTake(g_uartMutex, portMAX_DELAY);
    USART_SendString(s);
    xSemaphoreGive(g_uartMutex);
}

/* ---------- Task 1: RGB seven-color LED ---------- */
static void Task_RGB(void *arg)
{
    uint8_t on = 0, lastOn = 0;
    uint8_t tick100 = 0;             /* 100ms slots, 5 -> 500ms */
    (void)arg;

    for (;;)
    {
        xSemaphoreTake(g_stateMutex, portMAX_DELAY);
        on = g_state.ledOn;
        xSemaphoreGive(g_stateMutex);

        if (on != lastOn)
        {
            lastOn = on;
            tick100 = 0;
            if (on) { RGB_SetColor(COLOR_RED); } else { RGB_Off(); }
        }

        if (on && (++tick100 >= 5))
        {
            tick100 = 0;
            RGB_NextColor();
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

/* ---------- Task 2: Buzzer 500ms on/off ---------- */
static void Task_BEEP(void *arg)
{
    uint8_t on = 0, lastOn = 0;
    uint8_t tick100 = 0;
    uint8_t beepHigh = 0;
    (void)arg;

    for (;;)
    {
        xSemaphoreTake(g_stateMutex, portMAX_DELAY);
        on = g_state.beepOn;
        xSemaphoreGive(g_stateMutex);

        if (on != lastOn)
        {
            lastOn = on;
            tick100 = 0;
            if (on) { beepHigh = 1; BEEP_On(); } else { BEEP_Off(); }
        }
        else if (on && (++tick100 >= 5))
        {
            tick100 = 0;
            beepHigh = (uint8_t)!beepHigh;
            if (beepHigh) { BEEP_On(); } else { BEEP_Off(); }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

/* ---------- Task 3: Keys (EXTI event flags) ---------- */
static void Task_KEY(void *arg)
{
    uint8_t ev;
    (void)arg;

    for (;;)
    {
        ev = KEY_GetEvent();
        if (ev == 1)               /* KEY1: toggle LED */
        {
            xSemaphoreTake(g_stateMutex, portMAX_DELAY);
            g_state.ledOn = (uint8_t)!g_state.ledOn;
            xSemaphoreGive(g_stateMutex);
            SafePrint("KEY1: LED toggle\r\n");
        }
        else if (ev == 2)          /* KEY2: toggle buzzer */
        {
            xSemaphoreTake(g_stateMutex, portMAX_DELAY);
            g_state.beepOn = (uint8_t)!g_state.beepOn;
            xSemaphoreGive(g_stateMutex);
            SafePrint("KEY2: BEEP toggle\r\n");
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/* ---------- Task 4: UART command parser ---------- */
static void Task_UART(void *arg)
{
    uint8_t cmd;
    char line[40];
    (void)arg;

    for (;;)
    {
        cmd = USART_GetCmd();
        if (cmd)
        {
            xSemaphoreTake(g_stateMutex, portMAX_DELAY);
            switch (cmd)
            {
                case '1': g_state.ledOn  = 1; break;
                case '2': g_state.ledOn  = 0; break;
                case '3': g_state.beepOn = 1; break;
                case '4': g_state.beepOn = 0; break;
                case '0': g_state.ledOn  = 0; g_state.beepOn = 0; break;
                default: break;
            }
            xSemaphoreGive(g_stateMutex);

            sprintf(line, "CMD %c applied\r\n", (int)cmd);
            SafePrint(line);
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

/* ---------- Task 5: DHT11 temperature/humidity ---------- */
static void Task_DHT11(void *arg)
{
    uint8_t dht[5];
    char line[80];
    uint8_t negative, tempDec;
    (void)arg;

    vTaskDelay(pdMS_TO_TICKS(2000));   /* first read after 2s */

    for (;;)
    {
        if (DHT11_Read(dht))
        {
            negative = (uint8_t)(dht[3] & 0x80u);
            tempDec  = (uint8_t)(dht[3] & 0x7Fu);
            if (negative)
            {
                sprintf(line, "Temp: -%d.%d C, Humi: %d.%d %%RH\r\n",
                        (int)dht[2], (int)tempDec, (int)dht[0], (int)dht[1]);
            }
            else
            {
                sprintf(line, "Temp: %d.%d C, Humi: %d.%d %%RH\r\n",
                        (int)dht[2], (int)tempDec, (int)dht[0], (int)dht[1]);
            }
        }
        else
        {
            char wave[256];
            sprintf(line, "DHT11 read error [diag=%d]\r\n", (int)DHT11_Diag);
            SafePrint(line);
            /* Capture and print the DATA-line waveform to pinpoint the cause */
            DHT11_CaptureWave(wave, sizeof(wave));
            sprintf(line, "WAVE: %s\r\n", wave);
            SafePrint(line);
            line[0] = '\0';   /* already printed; skip the trailing SafePrint below */
        }
        if (line[0])
        {
            SafePrint(line);
        }

        vTaskDelay(pdMS_TO_TICKS(2000));   /* DHT11 requires >=2s sampling */
    }
}

/* ---- one-shot PE6 hardware self test ---- */
static void PE6_SelfTest(void)
{
    uint8_t outHigh, outLow, pullUpIdle;
    volatile uint16_t d;
    char b[128];
    const uint32_t shift = 6UL * 4UL;
    const uint32_t bit   = (1UL << 6);

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOE, ENABLE);

    GPIOE->CRL &= ~(0xFUL << shift);
    GPIOE->CRL |=  (0x3UL << shift);
    GPIOE->BSRR = bit;
    for (d = 0; d < 2000; d++) { }
    outHigh = (uint8_t)((GPIOE->IDR & bit) ? 1 : 0);

    GPIOE->BRR = bit;
    for (d = 0; d < 2000; d++) { }
    outLow = (uint8_t)((GPIOE->IDR & bit) ? 1 : 0);

    GPIOE->CRL &= ~(0xFUL << 24);
    GPIOE->CRL |=  (0x8UL << 24);
    GPIOE->BSRR = bit;
    for (d = 0; d < 2000; d++) { }
    pullUpIdle = (uint8_t)((GPIOE->IDR & bit) ? 1 : 0);

    USART_SendString("=== PE6 GPIO SELF TEST ===\r\n");
    sprintf(b, "out=1 read=%c  (expect H)\r\n", outHigh ? 'H' : 'L');
    USART_SendString(b);
    sprintf(b, "out=0 read=%c  (expect L)\r\n", outLow ? 'H' : 'L');
    USART_SendString(b);
    sprintf(b, "pullup idle=%c  (expect H)\r\n", pullUpIdle ? 'H' : 'L');
    USART_SendString(b);

    if (outHigh == 0)
    {
        USART_SendString("VERDICT: PE6 STUCK LOW -> HARDWARE\r\n");
    }
    else if (pullUpIdle == 0)
    {
        USART_SendString("VERDICT: PE6 pulled LOW in input mode\r\n");
    }
    else
    {
        USART_SendString("VERDICT: PE6 line OK -> DHT11 timing issue\r\n");
    }
    USART_SendString("=============================\r\n");
}

int main(void)
{
    char line[72];

    /* FreeRTOS requires all NVIC priority bits as preemption priority */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

    BEEP_Init();          /* PA8, buzzer off */
    RGB_Init();           /* PB5/PB0/PB1, LED off */
    USART_Cmd_Init();     /* USART1 115200, RX interrupt */
    KEY_Init();           /* PA0 / PC13 EXTI keys */

    PE6_SelfTest();       /* one-shot hardware check on DHT11 data line */

    /* Create sync objects before starting the scheduler */
    g_stateMutex = xSemaphoreCreateMutex();
    g_uartMutex  = xSemaphoreCreateMutex();

    sprintf(line, "FreeRTOS V11.3.0 ready. SYSCLK=%lu\r\n",
            (unsigned long)SystemCoreClock);
    USART_SendString(line);
    USART_SendString("5 tasks: LED / BEEP / KEY / UART / DHT11\r\n");
    USART_SendString("CMD 1=LED on 2=off 3=BEEP on 4=off 0=all off\r\n");

    /* Create the 5 application tasks */
    xTaskCreate(Task_RGB,   "RGB",   128, NULL, 2, NULL);
    xTaskCreate(Task_BEEP,  "BEEP",  128, NULL, 2, NULL);
    xTaskCreate(Task_KEY,   "KEY",   128, NULL, 3, NULL);
    xTaskCreate(Task_UART,  "UART",  192, NULL, 3, NULL);
    xTaskCreate(Task_DHT11, "DHT11", 512, NULL, 2, NULL);   /* bigger stack: sprintf + 256B wave buffer */

    /* Start scheduler - never returns on success */
    vTaskStartScheduler();

    /* Should never reach here (heap exhausted) */
    for (;;)
    {
    }
}
