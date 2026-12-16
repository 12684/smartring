/* dht11.c - DHT11 single-bus driver
 *
 * Timing (Aosong DHT11 datasheet):
 *   start:    master pulls low >=18ms, releases 20~40us
 *   response: sensor low ~83us, high ~87us
 *   data bit: sensor low ~54us, then high ~24us('0') / ~71us('1')
 *   frame:    40 bits MSB first, last byte = checksum of first four
 *
 * tick.c uses SysTick as a 1ms INTERRUPT time base. That interrupt would
 * corrupt the microsecond-level DHT11 bit windows, so during a read we take
 * SysTick over as a free-running NO-INTERRUPT counter (saving CTRL/LOAD),
 * then restore it on exit. Microsecond delays use the 24-bit down counter.
 */
#include "stm32f10x.h"
#include "dht11.h"
#include <stdio.h>

#define DHT11_RESP_TIMEOUT_US   300     /* generous: response low/high ~83/87us */
#define DHT11_BIT_TIMEOUT_US    160     /* data-bit low/high <= ~80us */
#define DHT11_BIT_THRESHOLD     40      /* '0' ~24us, '1' ~70us; mid ~47, use 40 */

/* Convert microseconds to free-running SysTick ticks (72MHz -> 1us = 72 ticks) */
#define US_TO_TICKS(us)   ((uint32_t)(us) * (SystemCoreClock / 1000000UL))

volatile uint8_t DHT11_Diag = 0;

/* Microsecond delay using the free-running SysTick (24-bit down counter). */
static void DHT11_DelayUs(uint32_t us)
{
    uint32_t ticks = us * (SystemCoreClock / 1000000UL);
    uint32_t start = SysTick->VAL;
    while (((start - SysTick->VAL) & 0x00FFFFFFUL) < ticks)
    {
    }
}

/* PA0 -> push-pull output 50MHz (CNF=00, MODE=11) */
static void DHT11_Output(void)
{
    DHT11_PORT->CRL &= ~(0xFUL << (DHT11_PIN * 4));
    DHT11_PORT->CRL |=  (0x3UL << (DHT11_PIN * 4));
}

/* PA0 -> internal pull-up input (CNF=10, MODE=00), ODR=1 enables pull-up */
static void DHT11_Input(void)
{
    DHT11_PORT->CRL &= ~(0xFUL << (DHT11_PIN * 4));
    DHT11_PORT->CRL |=  (0x8UL << (DHT11_PIN * 4));
    DHT11_PORT->ODR |=  (1UL << DHT11_PIN);
}

static uint8_t DHT11_ReadPin(void)
{
    return (uint8_t)((DHT11_PORT->IDR >> DHT11_PIN) & 0x01UL);
}

/* Wait until the line equals 'state'; 1=ok, 0=timeout */
static uint8_t DHT11_WaitState(uint8_t state, uint16_t timeoutUs)
{
    uint16_t t = 0;
    while (DHT11_ReadPin() != state)
    {
        DHT11_DelayUs(1);
        if (++t >= timeoutUs)
        {
            return 0;
        }
    }
    return 1;
}

static uint8_t DHT11_ReadByte(uint8_t *value)
{
    uint8_t bitCnt;
    uint32_t tStart, highTicks;
    const uint32_t thresholdTicks = DHT11_BIT_THRESHOLD * (SystemCoreClock / 1000000UL);

    *value = 0;
    for (bitCnt = 0; bitCnt < 8; bitCnt++)
    {
        /* each bit: wait low, then high; measure the HIGH duration in ticks */
        if (!DHT11_WaitState(0, DHT11_BIT_TIMEOUT_US)) { DHT11_Diag = 3; return 0; }
        if (!DHT11_WaitState(1, DHT11_BIT_TIMEOUT_US)) { DHT11_Diag = 4; return 0; }

        /* SysTick counts DOWN; elapsed ticks = (start - now) masked to 24-bit */
        tStart = SysTick->VAL;
        while (DHT11_ReadPin() == 1)
        {
            highTicks = (tStart - SysTick->VAL) & 0x00FFFFFFUL;
            if (highTicks > DHT11_BIT_TIMEOUT_US * (SystemCoreClock / 1000000UL))
            {
                DHT11_Diag = 5;
                return 0;
            }
        }
        highTicks = (tStart - SysTick->VAL) & 0x00FFFFFFUL;

        *value <<= 1;
        if (highTicks >= thresholdTicks)   /* '1' ~70us, '0' ~26us */
        {
            *value |= 1;
        }
    }
    return 1;
}

uint8_t DHT11_Read(uint8_t data[5])
{
    uint8_t i;
    uint8_t raw[5] = {0};
    uint8_t sum;
    uint32_t ctrlBackup;
    uint32_t loadBackup;
    uint8_t ok = 0;

    DHT11_Diag = 0;
    RCC_APB2PeriphClockCmd(DHT11_CLK, ENABLE);

    ctrlBackup = SysTick->CTRL;
    loadBackup = SysTick->LOAD;
    SysTick->CTRL = 0;
    SysTick->LOAD = 0x00FFFFFFUL;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_ENABLE_Msk;              /* no TICKINT */

    /* ---- Start signal: low >=18ms, release ~30us ---- */
    DHT11_Output();
    DHT11_PORT->ODR &= ~(1UL << DHT11_PIN);
    for (i = 0; i < 18; i++)
    {
        DHT11_DelayUs(1000);
    }
    DHT11_PORT->ODR |= (1UL << DHT11_PIN);
    DHT11_DelayUs(30);

    /* ---- Switch to input, wait for sensor response ---- */
    DHT11_Input();
    DHT11_DelayUs(10);

    if (!DHT11_WaitState(0, DHT11_RESP_TIMEOUT_US)) { DHT11_Diag = 1; goto done; }
    if (!DHT11_WaitState(1, DHT11_RESP_TIMEOUT_US)) { DHT11_Diag = 2; goto done; }

    /* ---- Read 5 bytes ---- */
    for (i = 0; i < 5; i++)
    {
        if (!DHT11_ReadByte(&raw[i]))
        {
            goto done;
        }
    }

    sum = (uint8_t)(raw[0] + raw[1] + raw[2] + raw[3]);
    if (sum != raw[4])
    {
        DHT11_Diag = 6;
        goto done;
    }

    data[0] = raw[0];
    data[1] = raw[1];
    data[2] = raw[2];
    data[3] = raw[3];
    data[4] = raw[4];
    ok = 1;

done:
    SysTick->CTRL = 0;
    SysTick->LOAD = loadBackup;
    SysTick->VAL  = 0;
    SysTick->CTRL = ctrlBackup;
    return ok;
}

/* Diagnostic: sample the DATA line ~every 1us for 2.5ms after the start
 * signal and record level transitions into buf as "80:L 163:H 214:L ...".
 * Interrupts stay off during the whole capture. */
void DHT11_CaptureWave(char *buf, uint16_t bufSize)
{
    uint32_t ctrlBackup, loadBackup;
    uint32_t t;
    uint16_t pos = 0;
    uint8_t i;
    uint8_t prev, cur, idle;
    uint16_t hiCnt = 0, loCnt = 0;
    char tmp[24];
    uint16_t k;

    buf[0] = '\0';
    RCC_APB2PeriphClockCmd(DHT11_CLK, ENABLE);

    ctrlBackup = SysTick->CTRL;
    loadBackup = SysTick->LOAD;
    SysTick->CTRL = 0;
    SysTick->LOAD = 0x00FFFFFFUL;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_ENABLE_Msk;

    /* ---- idle level first: pull-up input, no start signal yet ---- */
    DHT11_Input();
    DHT11_DelayUs(5);
    idle = DHT11_ReadPin();
    sprintf(tmp, "IDLE:%c ", idle ? 'H' : 'L');
    for (k = 0; tmp[k] && (uint16_t)(pos + 1) < bufSize; k++) buf[pos++] = tmp[k];
    buf[pos] = '\0';

    /* ---- start signal ---- */
    DHT11_Output();
    DHT11_PORT->ODR &= ~(1UL << DHT11_PIN);
    for (i = 0; i < 18; i++)
    {
        DHT11_DelayUs(1000);
    }
    DHT11_PORT->ODR |= (1UL << DHT11_PIN);
    DHT11_DelayUs(30);
    DHT11_Input();

    prev = DHT11_ReadPin();
    for (t = 0; t < 2500; t++)
    {
        DHT11_DelayUs(1);
        cur = DHT11_ReadPin();
        if (cur) { hiCnt++; } else { loCnt++; }
        if (cur != prev)
        {
            sprintf(tmp, "%lu:%c ", (unsigned long)t, cur ? 'H' : 'L');
            for (k = 0; tmp[k] && (uint16_t)(pos + 1) < (uint16_t)(bufSize - 24); k++)
            {
                buf[pos++] = tmp[k];
            }
            buf[pos] = '\0';
            prev = cur;
        }
    }
    sprintf(tmp, "HI:%u LO:%u", (unsigned int)hiCnt, (unsigned int)loCnt);
    for (k = 0; tmp[k] && (uint16_t)(pos + 1) < bufSize; k++)
    {
        buf[pos++] = tmp[k];
    }
    buf[pos] = '\0';

    SysTick->CTRL = 0;
    SysTick->LOAD = loadBackup;
    SysTick->VAL  = 0;
    SysTick->CTRL = ctrlBackup;
}
