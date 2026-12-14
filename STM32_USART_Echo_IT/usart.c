/* USART1 command receiver - echo only the LAST character of each command
 * USART1_TX -> PA9, USART1_RX -> PA10, 115200 8N1
 *
 * One command = a burst of characters. It ends when no new byte arrives for
 * CMD_TIMEOUT_MS, or on CR/LF. Only the last character is echoed back,
 * followed by CRLF so each result is printed on its own line.
 *   PC sends "123456"  -> MCU replies "6" + CRLF
 *   PC sends "7894"    -> MCU replies "4" + CRLF   (old "6" not repeated)
 *
 * IMPORTANT: the ISR only receives, it never sends. All echoing is done in
 * USART_Echo_Process() called from the main loop. Receive error flags
 * (ORE/NE/FE/PE) are cleared explicitly - an uncleared ORE locks the RX
 * interrupt forever, which is why the previous version stopped responding
 * after a few commands.
 *
 * Timeout uses the 1ms SysTick counter from tick.c.
 * USART registers are accessed directly, so stm32f10x_usart.c
 * is NOT needed in the Keil project.
 */
#include "stm32f10x.h"

#ifndef USART_ECHO_BAUDRATE
#define USART_ECHO_BAUDRATE   115200
#endif
#ifndef CMD_TIMEOUT_MS
#define CMD_TIMEOUT_MS  25
#endif

/* USART_SR bit masks (STM32F10x) */
#define USART_SR_PE_MASK       ((uint16_t)0x0001)   /* bit0: parity error */
#define USART_SR_FE_MASK       ((uint16_t)0x0002)   /* bit1: frame error */
#define USART_SR_NE_MASK       ((uint16_t)0x0004)   /* bit2: noise flag */
#define USART_SR_ORE_MASK      ((uint16_t)0x0008)   /* bit3: overrun error */
#define USART_SR_RXNE_MASK     ((uint16_t)0x0020)   /* bit5: receive not empty */
#define USART_SR_TXE_MASK      ((uint16_t)0x0080)   /* bit7: transmit empty */
#define USART_SR_ERR_MASK      ((uint16_t)0x000F)   /* PE|FE|NE|ORE */

/* USART_CR1 bit masks */
#define USART_CR1_UE_MASK      ((uint16_t)0x2000)   /* bit13: USART enable */
#define USART_CR1_RE_MASK      ((uint16_t)0x0004)   /* bit2: receiver enable */
#define USART_CR1_TE_MASK      ((uint16_t)0x0008)   /* bit3: transmitter enable */
#define USART_CR1_RXNEIE_MASK  ((uint16_t)0x0020)   /* bit5: RXNE interrupt enable */

#define USART_DR_MASK          ((uint16_t)0x00FF)   /* 8-bit data mask */

/* Millisecond counter from tick.c (SysTick 1ms) */
extern uint32_t Tick_Get_ms(void);

static char s_last_char = 0;      /* last character of the current command */
static uint8_t s_cmd_active = 0;  /* 1 = characters received, waiting for end */
static uint8_t s_newline = 0;     /* 1 = CR/LF received, let main loop finish */
static uint32_t s_last_time = 0;  /* time of the last received byte */

void USART_Echo_Init(void);
void USART_Echo_SendChar(char ch);
void USART_Echo_Process(void);
void USART1_IRQHandler(void);

void USART_Echo_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;
    uint32_t pclk2;

    /* USART1 and GPIOA are both on APB2 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    /* PA9: USART1_TX, alternate function push-pull */
    GPIO_InitStructure.GPIO_Pin   = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* PA10: USART1_RX, floating input */
    GPIO_InitStructure.GPIO_Pin  = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* PCLK2 = HCLK = SystemCoreClock (72MHz) in the default template.
     * STM32F1 BRR = PCLK2 / baudrate, e.g. 72000000/115200 = 625 = 0x271
     */
    pclk2 = SystemCoreClock;
    USART1->BRR = (uint16_t)((pclk2 + (uint32_t)USART_ECHO_BAUDRATE / 2) /
                             (uint32_t)USART_ECHO_BAUDRATE);

    /* 8N1, enable TX/RX, no parity, no flow control */
    USART1->CR1 = (uint16_t)(USART_CR1_UE_MASK | USART_CR1_TE_MASK | USART_CR1_RE_MASK);
    USART1->CR2 = 0;
    USART1->CR3 = 0;

    /* Enable RXNE interrupt only (command end is detected by timeout) */
    USART1->CR1 |= USART_CR1_RXNEIE_MASK;

    NVIC_InitStructure.NVIC_IRQChannel                   = USART1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);
}

/* Send exactly one character (char type) - called from main loop only */
void USART_Echo_SendChar(char ch)
{
    while (!(USART1->SR & USART_SR_TXE_MASK));
    USART1->DR = (uint16_t)ch;
}

/* Called from the main loop: end the command on newline or idle timeout */
void USART_Echo_Process(void)
{
    if (!s_cmd_active)
    {
        s_newline = 0;                      /* discard stray CR/LF */
        return;
    }

    if (s_newline || (uint32_t)(Tick_Get_ms() - s_last_time) >= CMD_TIMEOUT_MS)
    {
        s_cmd_active = 0;
        s_newline = 0;
        USART_Echo_SendChar(s_last_char);   /* only the last character */
        USART_Echo_SendChar('\r');          /* newline -> one result per line */
        USART_Echo_SendChar('\n');
    }
}

void USART1_IRQHandler(void)
{
    uint16_t sr;
    char ch;

    sr = USART1->SR;                        /* read SR FIRST */

    /* Clear ORE/NE/FE/PE: a read of SR followed by a read of DR clears them.
     * An uncleared ORE prevents any further RXNE interrupt (RX stays dead). */
    if (sr & USART_SR_ERR_MASK)
    {
        ch = (char)(USART1->DR & USART_DR_MASK);   /* dummy read clears errors */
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
            s_newline = 1;                  /* main loop finishes this command */
        }
        else
        {
            s_last_char = ch;               /* keep only the newest character */
            s_cmd_active = 1;
        }
        s_last_time = Tick_Get_ms();        /* refresh timeout on every byte */
    }
}
