/* dht11.c - DHT11 single-bus driver (FreeRTOS safe, DWT cycle-counter timing)
 *
 * Timing (Aosong DHT11 datasheet):
 *   start:    master pulls low >=18ms, releases 20~40us
 *   response: sensor low ~83us, high ~87us
 *   data bit: sensor low ~54us, then high ~24us('0') / ~71us('1')
 *   frame:    40 bits MSB first, last byte = checksum of first four
 *
 * FreeRTOS note: SysTick belongs to the RTOS and is NEVER touched here.
 * Microsecond timing uses the Cortex-M3 DWT_CYCCNT cycle counter (72MHz,
 * 1 cycle = 13.9ns), which is independent of compiler optimization. Only the
 * response + 40-bit read (~4ms) runs in a critical section; the 18ms start
 * pulse runs outside it so the RTOS tick is not blocked that long.
 */
#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"
#include "dht11.h"
#include <stdio.h>

/* Cycle counts at SystemCoreClock Hz (CPU cycles, not loop iterations) */
#define CYC_PER_US       ( SystemCoreClock / 1000000UL )
#define DHT11_RESP_TIMEOUT_CYC   ( 400UL * CYC_PER_US )   /* 400us */
#define DHT11_BIT_TIMEOUT_CYC    ( 180UL * CYC_PER_US )   /* 180us */
#define DHT11_BIT_THRESHOLD_CYC  (  47UL * CYC_PER_US )   /* '0'~24us '1'~70us, split at 47us */

/* Cortex-M3 DWT / CoreDebug registers (this CMSIS 4.3 header does not define
 * the DWT struct, so access them directly by their fixed architectural addresses). */
#define DWT_CTRL        (*(volatile uint32_t *)(0xE0001000UL))  /* DWT control */
#define DWT_CYCCNT      (*(volatile uint32_t *)(0xE0001004UL))  /* cycle counter */
#define DEMCR           (*(volatile uint32_t *)(0xE000EDFCUL))  /* debug exception & monitor ctrl */
#define DEMCR_TRCENA    (1UL << 24)                             /* enable trace/DWT */
#define DWT_CTRL_ENCCNT (1UL << 0)                              /* enable CYCCNT */

volatile uint8_t DHT11_Diag = 0;

/* Enable and reset the DWT cycle counter. Call once per read. */
static void DHT11_CycInit(void)
{
    DEMCR      |= DEMCR_TRCENA;
    DWT_CYCCNT  = 0;
    DWT_CTRL   |= DWT_CTRL_ENCCNT;
}

/* Busy-loop delay measured in exact CPU cycles (does NOT touch SysTick). */
static void DHT11_DelayCycles(uint32_t cycles)
{
    uint32_t start = DWT_CYCCNT;
    while ((DWT_CYCCNT - start) < cycles)
    {
        __NOP();
    }
}

#define DHT11_DelayUs(us)   DHT11_DelayCycles((uint32_t)(us) * CYC_PER_US)

/* PAx -> push-pull output 50MHz (CNF=00, MODE=11) */
static void DHT11_Output(void)
{
    DHT11_PORT->CRL &= ~(0xFUL << (DHT11_PIN * 4));
    DHT11_PORT->CRL |=  (0x3UL << (DHT11_PIN * 4));
}

/* PAx -> internal pull-up input (CNF=10, MODE=00), ODR=1 enables pull-up */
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

/* Wait until the line equals 'state'; 1=ok, 0=timeout. Precise cycle timing. */
static uint8_t DHT11_WaitState(uint8_t state, uint32_t timeoutCycles)
{
    uint32_t start = DWT_CYCCNT;
    while (DHT11_ReadPin() != state)
    {
        if ((DWT_CYCCNT - start) >= timeoutCycles)
        {
            return 0;
        }
    }
    return 1;
}

/* Measure the HIGH pulse width in CPU cycles and decode one byte. */
static uint8_t DHT11_ReadByte(uint8_t *value)
{
    uint8_t bitCnt;
    uint32_t start, highCycles;

    *value = 0;
    for (bitCnt = 0; bitCnt < 8; bitCnt++)
    {
        /* each bit: wait low (54us), then high; measure the HIGH duration */
        if (!DHT11_WaitState(0, DHT11_BIT_TIMEOUT_CYC)) { DHT11_Diag = 3; return 0; }
        if (!DHT11_WaitState(1, DHT11_BIT_TIMEOUT_CYC)) { DHT11_Diag = 4; return 0; }

        start = DWT_CYCCNT;
        while (DHT11_ReadPin() == 1)
        {
            if ((DWT_CYCCNT - start) >= DHT11_BIT_TIMEOUT_CYC)
            {
                DHT11_Diag = 5;
                return 0;
            }
        }
        highCycles = DWT_CYCCNT - start;

        *value <<= 1;
        if (highCycles >= DHT11_BIT_THRESHOLD_CYC)   /* '1' ~70us, '0' ~26us */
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
    uint8_t ok = 0;

    DHT11_Diag = 0;
    RCC_APB2PeriphClockCmd(DHT11_CLK, ENABLE);
    DHT11_CycInit();

    /* ---- Start signal: low >=18ms. Done OUTSIDE the critical section so
     * the RTOS tick is not blocked for 18ms. Timing here is not critical. ---- */
    DHT11_Output();
    DHT11_PORT->ODR &= ~(1UL << DHT11_PIN);
    DHT11_DelayUs(18000);
    DHT11_PORT->ODR |= (1UL << DHT11_PIN);
    DHT11_DelayUs(30);

    /* ---- Response + 40 data bits: protect microsecond windows from RTOS
     * ticks and other IRQs. About 4ms total, acceptable for the scheduler. ---- */
    taskENTER_CRITICAL();

    DHT11_Input();
    DHT11_DelayUs(10);

    if (!DHT11_WaitState(0, DHT11_RESP_TIMEOUT_CYC)) { DHT11_Diag = 1; goto done; }
    if (!DHT11_WaitState(1, DHT11_RESP_TIMEOUT_CYC)) { DHT11_Diag = 2; goto done; }

    /* The response's trailing HIGH is consumed by ReadByte's first WaitState(0),
     * exactly as in the original working version. */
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

    /* A real sensor never returns five zero bytes. Treat as no-data. */
    if ((raw[0] | raw[1] | raw[2] | raw[3]) == 0)
    {
        DHT11_Diag = 7;
        goto done;
    }

    data[0] = raw[0];
    data[1] = raw[1];
    data[2] = raw[2];
    data[3] = raw[3];
    data[4] = raw[4];
    ok = 1;

done:
    taskEXIT_CRITICAL();
    return ok;
}

/* Diagnostic: sample the DATA line every ~1us for 2.5ms after the start
 * signal and record level transitions into buf. SysTick is untouched. */
void DHT11_CaptureWave(char *buf, uint16_t bufSize)
{
    uint16_t pos = 0;
    uint32_t i;
    uint8_t prev, cur, idle;
    uint32_t hiCnt = 0, loCnt = 0;
    char tmp[24];
    uint16_t k;

    buf[0] = '\0';
    RCC_APB2PeriphClockCmd(DHT11_CLK, ENABLE);
    DHT11_CycInit();

    taskENTER_CRITICAL();

    /* idle level first */
    DHT11_Input();
    DHT11_DelayUs(5);
    idle = DHT11_ReadPin();
    sprintf(tmp, "IDLE:%c ", idle ? 'H' : 'L');
    for (k = 0; tmp[k] && (uint16_t)(pos + 1) < bufSize; k++) buf[pos++] = tmp[k];
    buf[pos] = '\0';

    /* start signal */
    DHT11_Output();
    DHT11_PORT->ODR &= ~(1UL << DHT11_PIN);
    DHT11_DelayUs(18000);
    DHT11_PORT->ODR |= (1UL << DHT11_PIN);
    DHT11_DelayUs(30);
    DHT11_Input();

    prev = DHT11_ReadPin();
    for (i = 0; i < 2500; i++)
    {
        DHT11_DelayUs(1);
        cur = DHT11_ReadPin();
        if (cur) { hiCnt++; } else { loCnt++; }
        if (cur != prev)
        {
            sprintf(tmp, "%lu:%c ", (unsigned long)i, cur ? 'H' : 'L');
            for (k = 0; tmp[k] && (uint16_t)(pos + 1) < (uint16_t)(bufSize - 24); k++)
            {
                buf[pos++] = tmp[k];
            }
            buf[pos] = '\0';
            prev = cur;
        }
    }
    sprintf(tmp, "HI:%u LO:%u", (unsigned int)hiCnt, (unsigned int)loCnt);
    for (k = 0; tmp[k] && (uint16_t)(pos + 1) < bufSize; k++) buf[pos++] = tmp[k];
    buf[pos] = '\0';

    taskEXIT_CRITICAL();
}
