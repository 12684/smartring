/* usart.c - USART1 command receiver (PA9 TX / PA10 RX, 115200-8-N-1)
 *
 * Same approach as the existing echo module: the ISR only receives, the main
 * loop calls USART_GetCmd() to fetch one command. A command ends on CR/LF or
 * after 25ms idle (based on the SysTick 1ms counter). RX error flags are
 * cleared explicitly so an overrun can never lock the RX interrupt.
 *
 * USART registers are accessed directly, because stm32f10x_usart.c is NOT in
 * the Keil project's FWLB group.
 */
#include "stm32f10x.h"
#include "usart.h"
#include "tick.h"

#ifndef CMD_TIMEOUT_MS
#define CMD_TIMEOUT_MS  25
#endif

/* USART_SR bits */
#define USART_SR_PE_MASK       ((uint16_t)0x0001)
#define USART_SR_FE_MASK       ((uint16_t)0x0002)
#define USART_SR_NE_MASK       ((uint16_t)0x0004)
#define USART_SR_ORE_MASK      ((uint16_t)0x0008)
#define USART_SR_RXNE_MASK     ((uint16_t)0x0020)
#define USART_SR_TXE_MASK      ((uint16_t)0x0080)
#define USART_SR_ERR_MASK      ((uint16_t)0x000F)

/* USART_CR1 bits */
#define USART_CR1_UE_MASK      ((uint16_t)0x2000)
#define USART_CR1_RE_MASK      ((uint16_t)0x0004)
#define USART_CR1_TE_MASK      ((uint16_t)0x0008)
#define USART_CR1_RXNEIE_MASK  ((uint16_t)0x0020)

#define USART_DR_MASK          ((uint16_t)0x00FF)

static char     s_last_char   = 0;
static uint8_t  s_cmd_active  = 0;    /* 1 = bytes received, waiting for end */
static uint8_t  s_newline     = 0;    /* 1 = CR/LF received */
static uint32_t s_last_time   = 0;

void USART_Cmd_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;
    uint32_t pclk2;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    /* PA9: TX, alternate function push-pull */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* PA10: RX, floating input */
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* PCLK2 = SystemCoreClock (72MHz) in this template */
    pclk2 = SystemCoreClock;
    USART1->BRR = (uint16_t)((pclk2 + USART_CMD_BAUDRATE / 2) / USART_CMD_BAUDRATE);

    /* 8N1, TX + RX enabled, no flow control */
    USART1->CR1 = (uint16_t)(USART_CR1_UE_MASK | USART_CR1_TE_MASK | USART_CR1_RE_MASK);
    USART1->CR2 = 0;
    USART1->CR3 = 0;
    USART1->CR1 |= USART_CR1_RXNEIE_MASK;

    NVIC_InitStructure.NVIC_IRQChannel                   = USART1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

/* Called from the main loop. Returns one command char when the burst ends. */
uint8_t USART_GetCmd(void)
{
    if (!s_cmd_active)
    {
        s_newline = 0;
        return 0;
    }

    if (s_newline || (uint32_t)(Tick_Get_ms() - s_last_time) >= CMD_TIMEOUT_MS)
    {
        s_cmd_active = 0;
        s_newline = 0;
        return (uint8_t)s_last_char;
    }

    return 0;
}

void USART_SendString(const char *s)
{
    while (*s)
    {
        while (!(USART1->SR & USART_SR_TXE_MASK));
        USART1->DR = (uint16_t)*s++;
    }
}

void USART1_IRQHandler(void)
{
    uint16_t sr;
    char ch;

    sr = USART1->SR;                       /* read SR first */

    /* SR read + DR read clears PE/FE/NE/ORE. An uncleared ORE blocks RXNE. */
    if (sr & USART_SR_ERR_MASK)
    {
        ch = (char)(USART1->DR & USART_DR_MASK);
        if ((ch != '\r') && (ch != '\n'))
        {
            s_last_char = ch;
            s_cmd_active = 1;
        }
        else
        {
            s_newline = 1;
        }
        s_last_time = Tick_Get_ms();
        return;
    }

    if (sr & USART_SR_RXNE_MASK)
    {
        ch = (char)(USART1->DR & USART_DR_MASK);   /* read DR clears RXNE */
        if ((ch == '\r') || (ch == '\n'))
        {
            s_newline = 1;
        }
        else
        {
            s_last_char = ch;
            s_cmd_active = 1;
        }
        s_last_time = Tick_Get_ms();
    }
}
