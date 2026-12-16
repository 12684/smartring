/* main.c - SysTick precise 500ms + USART1 commands + DHT11 display
 *
 * Hardware (same as the existing demo):
 *   BEEP  -> PA8
 *   LED_R -> PB5, LED_G -> PB0, LED_B -> PB1 (common anode)
 *   USART1 TX -> PA9, RX -> PA10, 115200-8-N-1
 *   DHT11 DATA -> PE6, with a 4.7kohm pull-up to VCC (3.3V or 5V)
 *
 * Commands from PC serial terminal (send one digit, Enter optional):
 *   1 = LED on, cycle red/green/blue/yellow/cyan/magenta/white every 500ms
 *   2 = LED off
 *   3 = buzzer on, 500ms beep / 500ms silence
 *   4 = buzzer off
 *   0 = everything off
 *
 * Temperature and humidity are printed to the serial terminal every 2 seconds
 * (DHT11 datasheet requires a sampling period >= 2s).
 * All 500ms / 2s timing comes from SysTick (tick.c), no software delay loops.
 *
 * NOTE: module headers live in the project group folder (not on the include
 * path), so all module APIs are declared with extern here, matching the
 * original engineering style. No Include Path change is needed.
 */
#include "stm32f10x.h"
#include <stdio.h>

/* ---- module APIs (extern style, no header include needed) ---- */
/* tick.c */
extern void     Tick_Init(void);
extern uint32_t Tick_Get_ms(void);
/* beep.c */
extern void BEEP_Init(void);
extern void BEEP_Start(void);
extern void BEEP_Stop(void);
/* rgb.c */
extern void RGB_Init(void);
extern void RGB_On(void);
extern void RGB_Off(void);
/* usart.c */
extern void    USART_Cmd_Init(void);
extern uint8_t USART_GetCmd(void);
extern void    USART_SendString(const char *s);
/* dht11.c */
extern uint8_t DHT11_Read(uint8_t data[5]);
extern uint8_t DHT11_Diag;   /* 0=OK 1/2=no response 3/4/5=bit timing 6=checksum */
extern void    DHT11_CaptureWave(char *buf, uint16_t bufSize);

/* ---- One-shot self test: is PE6 physically stuck LOW? ----
 * Drives PE6 high/low in push-pull and reads the pin back, then reads the
 * idle level in pull-up-input mode. This separates a hardware problem
 * (line shorted to GND) from a software/timing problem in one power-on. */
static void PE6_SelfTest(void)
{
    uint8_t outHigh, outLow, pullUpIdle;
    volatile uint16_t d;
    char b[128];
    const uint32_t shift = 6UL * 4UL;   /* PE6 -> CRL bit offset 24 */
    const uint32_t bit   = (1UL << 6);  /* PE6 -> bit 6 in BSRR/BRR/IDR */

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOE, ENABLE);

    /* 1) push-pull output HIGH, read back */
    GPIOE->CRL &= ~(0xFUL << shift);
    GPIOE->CRL |=  (0x3UL << shift);      /* CNF=00 MODE=11 push-pull 50MHz */
    GPIOE->BSRR = bit;
    for (d = 0; d < 2000; d++) { }
    outHigh = (uint8_t)((GPIOE->IDR & bit) ? 1 : 0);

    /* 2) push-pull output LOW, read back */
    GPIOE->BRR = bit;
    for (d = 0; d < 2000; d++) { }
    outLow = (uint8_t)((GPIOE->IDR & bit) ? 1 : 0);

    /* 3) pull-up input idle level */
    GPIOE->CRL &= ~(0xFUL << 24);
    GPIOE->CRL |=  (0x8UL << 24);         /* CNF=10 MODE=00 pull-up/down input */
    GPIOE->BSRR = bit;                    /* ODR=1 -> pull-up */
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
        USART_SendString("VERDICT: PE6 STUCK LOW even when driven HIGH -> HARDWARE\r\n");
        USART_SendString("  short to GND / board circuit on PE6 / sensor damaged\r\n");
    }
    else if (pullUpIdle == 0)
    {
        USART_SendString("VERDICT: PE6 pulled LOW only in input mode\r\n");
        USART_SendString("  external device driving DATA low (sensor/wiring)\r\n");
    }
    else
    {
        USART_SendString("VERDICT: PE6 line OK -> DHT11 timing issue\r\n");
    }
    USART_SendString("=============================\r\n");
}

int main(void)
{
    uint8_t  cmd;
    uint8_t  dht[5];
    uint8_t  negative;
    uint8_t  tempDec;
    uint32_t nextDhtMs;
    char     line[64];
    char     wave[256];

    /* Must be configured before NVIC_Init() in usart.c */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    BEEP_Init();        /* PA8, buzzer off */
    RGB_Init();         /* PB5/PB0/PB1, LED off */
    Tick_Init();        /* SysTick 1ms, drives the 500ms schedules */
    USART_Cmd_Init();   /* USART1 115200, RX interrupt */

    PE6_SelfTest();     /* one-shot: check if PE6 is stuck low (hardware) */

    nextDhtMs = Tick_Get_ms() + 2000;

    sprintf(line, "Ready SYSCLK=%lu. 1=LED 2=OFF 3=BEEP 4=OFF 0=ALL OFF\r\n",
            (unsigned long)SystemCoreClock);
    USART_SendString(line);

    while (1)
    {
        /* Print temperature and humidity every 2 seconds */
        if ((int32_t)(Tick_Get_ms() - nextDhtMs) >= 0)
        {
            nextDhtMs += 2000;

            if (DHT11_Read(dht))
            {
                /* raw bytes for diagnosis: RH.int RH.dec T.int T.dec checksum */
                sprintf(line, "RAW: %d %d %d %d %d\r\n",
                        (int)dht[0], (int)dht[1], (int)dht[2], (int)dht[3], (int)dht[4]);
                USART_SendString(line);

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
                sprintf(line, "DHT11 read error [diag=%d]\r\n", (int)DHT11_Diag);
                USART_SendString(line);
                DHT11_CaptureWave(wave, sizeof(wave));
                USART_SendString("WAVE: ");
                USART_SendString(wave);
                USART_SendString("\r\n");
                continue;   /* skip command poll, let next 2s tick come */
            }
            USART_SendString(line);
        }

        cmd = USART_GetCmd();
        if (cmd == 0)
        {
            continue;
        }

        switch (cmd)
        {
            case '1':
                RGB_On();
                USART_SendString("CMD 1: LED ON\r\n");
                break;

            case '2':
                RGB_Off();
                USART_SendString("CMD 2: LED OFF\r\n");
                break;

            case '3':
                BEEP_Start();
                USART_SendString("CMD 3: BEEP ON\r\n");
                break;

            case '4':
                BEEP_Stop();
                USART_SendString("CMD 4: BEEP OFF\r\n");
                break;

            case '0':
                RGB_Off();
                BEEP_Stop();
                USART_SendString("CMD 0: ALL OFF\r\n");
                break;

            default:
                USART_SendString("Unknown command\r\n");
                break;
        }
    }
}
