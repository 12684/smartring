#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"

/* DHT11 DATA pin: PE6 (confirmed on the actual board).
 * Connect a 4.7kohm pull-up from DATA to VCC (3.3V/5V) if available;
 * the driver also turns on the MCU internal pull-up as a fallback.
 */
#define DHT11_PORT   GPIOE
#define DHT11_CLK    RCC_APB2Periph_GPIOE
#define DHT11_PIN    6        /* pin NUMBER (PE6), 0..15 */

/* Read one 40-bit frame, returns 1 on success (checksum OK), 0 on failure.
 * data[0]=humidity integer, [1]=humidity decimal,
 * data[2]=temperature integer, [3]=temperature decimal, [4]=checksum.
 */
uint8_t DHT11_Read(uint8_t data[5]);

/* Diagnostic code of the last DHT11_Read() call (useful for debugging):
 *   0 = OK
 *   1 = no response low level  (sensor not answering / bad wiring)
 *   2 = no response high level
 *   3 = bit low-phase timeout
 *   4 = bit high-phase timeout
 *   5 = bit high phase too long
 *   6 = checksum mismatch
 *   7 = all-zero data (sensor not really sending / bad timing)
 */
extern volatile uint8_t DHT11_Diag;

/* Diagnostic helper: capture the DATA line level transitions during the
 * first ~2.5ms after the start signal. Fills buf with a compact list like
 * "80:L 163:H 214:L ..." (t in approx. us, L=low, H=high).
 * Call this only when DHT11_Read() fails, then print buf on the UART. */
void DHT11_CaptureWave(char *buf, uint16_t bufSize);

#endif
