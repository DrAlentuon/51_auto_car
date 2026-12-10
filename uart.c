#include "uart.h"
#include "config.h"

static u8 idata rx_buf[BT_RX_BUF_SIZE];
static volatile u8 rx_head;
static volatile u8 rx_tail;

void uart_init(void)
{
    SCON = 0x50;                       /* 方式1，8位，允许接收 */
    TMOD = (TMOD & 0x0F) | 0x20;       /* Timer1 方式2，做波特率发生器 */

    TH1 = UART_TH1;
    TL1 = UART_TH1;

#if UART_SMOD
    PCON |= 0x80;                      /* SMOD = 1 */
#else
    PCON &= 0x7F;
#endif

    TR1 = 1;
    TI = 0;
    RI = 0;
    ES = 1;

    rx_head = 0;
    rx_tail = 0;
}

/* 接收中断：只负责把字节塞进环形缓冲区 */
void uart_isr(void) interrupt 4
{
    u8 c;

    if (RI)
    {
        RI = 0;
        c = SBUF;

        if (((rx_head + 1) & (BT_RX_BUF_SIZE - 1)) != rx_tail)
        {
            rx_buf[rx_head] = c;
            rx_head = (rx_head + 1) & (BT_RX_BUF_SIZE - 1);
        }
    }

    if (TI)
    {
        TI = 0;
    }
}

/* 阻塞发送一个字节。发送期间关串口中断，避免 TI 被中断清掉。 */
void uart_putc(u8 c)
{
    ES = 0;
    TI = 0;
    SBUF = c;
    while (!TI);
    TI = 0;
    ES = 1;
}

void uart_puts(char code *s)
{
    while (*s)
    {
        uart_putc((u8)(*s));
        s++;
    }
}

/* 返回 -1 表示缓冲区为空 */
s16 uart_getc(void)
{
    s16 c;

    c = -1;

    if (rx_head != rx_tail)
    {
        c = (s16)rx_buf[rx_tail];
        rx_tail = (rx_tail + 1) & (BT_RX_BUF_SIZE - 1);
    }

    return c;
}

void uart_clear_rx(void)
{
    rx_tail = rx_head;
}
