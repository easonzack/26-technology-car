#include <STC32G.H>

#define SYSCLK_HZ       35000000UL
#define UART_BAUD       115200UL
#define UART_DIVISOR    (4UL * UART_BAUD)
#define UART_RELOAD     (65536UL - (SYSCLK_HZ + UART_DIVISOR / 2UL) / UART_DIVISOR)
static void Board_Init(void)
{
    EA = 0;
    EAXFR = 1;
    /* AT8236 两侧 IN1/IN2 全部推挽输出低，手转轮子时关闭驱动。 */
    P2 &= 0xF0U;
    P2M1 &= 0xF0U;
    P2M0 |= 0x0FU;
    /* P3.0 接串口 RX，P3.2/3 接 DIR，P3.4/5 接两路 STEP。 */
    P3M0 &= 0xC2U;
    P3M1 |= 0x3DU;
    TR0 = 0;
    TR1 = 0;
    TM0PS = 0;
    TM1PS = 0;
    TMOD = 0x55U; /* T0、T1 均为外部下降沿计数，16 位模式。 */
    TH0 = TL0 = TH1 = TL1 = 0;
    TR0 = 1;
    TR1 = 1;
    /* UART1 默认引脚，P3.1 发送，T2 提供 8N1 波特率。 */
    P_SW1 &= 0x3FU;
    P3 |= 0x02U;
    P3M1 &= 0xFDU;
    P3M0 |= 0x02U;
    SCON = 0x50U;
    T2R = 0;
    T2_CT = 0;
    T2x12 = 1;
    TM2PS = 0;
    T2L = (unsigned char)UART_RELOAD;
    T2H = (unsigned char)(UART_RELOAD >> 8);
    S1BRT = 1;
    T2R = 1;
}

static void Uart_Send(unsigned char character)
{
    TI = 0;               /* 清除上一次发送完成标志。 */
    SBUF = character;     /* 启动发送这一字节。 */
    while (!TI) {         /* 等待硬件发送完成。 */
    }
}

static void PrintNumber(unsigned long value)
{
    char digits[10];
    unsigned char n = 0;
    do {
        digits[n++] = '0' + (unsigned char)(value % 10UL);
        value /= 10UL;
    } while (value);
    while (n) Uart_Send(digits[--n]); /* 先取出的个位最后发送。 */
}

static unsigned int ReadCounter(unsigned char right)
{
    unsigned char high, low;
    /* 高字节前后读数一致，说明读取低字节期间没有进位。 */
    do {
        high = right ? TH1 : TH0;
        low = right ? TL1 : TL0;
    } while (high != (right ? TH1 : TH0));
    return ((unsigned int)high << 8) | low;
}

void main(void)
{
    unsigned long left = 0, right = 0;
    unsigned int last_l, last_r, now_l, now_r;
    unsigned char cmd, dirs;
    Board_Init();
    last_l = ReadCounter(0);
    last_r = ReadCounter(1);
    Uart_Send('O'); Uart_Send('K'); Uart_Send('\r'); Uart_Send('\n');
    for (;;) {
        /* 取两次采样的 16 位差值，累计到 32 位。反转同样增加计数。 */
        now_l = ReadCounter(0);
        now_r = ReadCounter(1);
        left += (unsigned int)(now_l - last_l);
        right += (unsigned int)(now_r - last_r);
        last_l = now_l;
        last_r = now_r;
        if (!RI) continue;
        cmd = SBUF;
        RI = 0;
        if (cmd == 't') {
            /* 单字符回显直接走 UART，便于单独检查串口。 */
            Uart_Send('T');
            Uart_Send('\r');
            Uart_Send('\n');
        } else if (cmd == 'z') {
            left = right = 0;
            Uart_Send('Z'); Uart_Send('E'); Uart_Send('R'); Uart_Send('O'); Uart_Send('\r'); Uart_Send('\n');
        } else if (cmd == 'r') {
            dirs = P3; /* DIR 显示读数时的瞬时电平。 */
            Uart_Send('L'); Uart_Send('='); PrintNumber(left);
            Uart_Send(' '); Uart_Send('R'); Uart_Send('='); PrintNumber(right);
            Uart_Send(' '); Uart_Send('L'); Uart_Send('D'); Uart_Send('='); Uart_Send((dirs & 4U) ? '1' : '0');
            Uart_Send(' '); Uart_Send('R'); Uart_Send('D'); Uart_Send('='); Uart_Send((dirs & 8U) ? '1' : '0');
            Uart_Send('\r'); Uart_Send('\n');
        }
    }
}
