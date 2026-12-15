#include <STC32G.H>

#define SYSCLK_HZ       35000000UL
#define UART_BAUD       115200UL
#define UART_DIVISOR    (4UL * UART_BAUD)
#define UART_RELOAD     (65536UL - (SYSCLK_HZ + UART_DIVISOR / 2UL) / UART_DIVISOR)
#define SETTLE_US       200U
#define REPORT_MS       200U
#define TIMER_TICKS_US  (SYSCLK_HZ / 1000000UL)

sbit GrayS0 = P1^4;
sbit GrayS1 = P1^5;
sbit GrayS2 = P1^6;
sbit GrayOut = P1^7;

/* 给 Keil Watch 留一份原始电平，位 0～7 对应硬件地址 0～7。 */
volatile unsigned char gray_raw;

static void Board_Init(void)
{
    EA = 0;
    EAXFR = 1;

    /* 先写地址初值，再将 P1.4～P1.6 设为推挽，P1.7 设为高阻输入。 */
    GrayS0 = 0;
    GrayS1 = 0;
    GrayS2 = 0;
    P1M1 = (P1M1 & 0x0FU) | 0x80U;
    P1M0 = (P1M0 & 0x0FU) | 0x70U;

    /* T3 以 1T 自由运行，用于微秒等待，不使用中断。 */
    T4T3M &= 0xF0U;
    TM3PS = 0;
    T3L = 0;
    T3H = 0;
    T4T3M |= 0x0AU;

    /* UART1 默认引脚，P3.1 发送，T2 提供 8N1 波特率。 */
    P_SW1 &= 0x3FU;
    P3 |= 0x02U;
    P3M1 &= 0xFDU;
    P3M0 |= 0x02U;
    SCON = 0x40U;
    T2R = 0;
    T2_CT = 0;
    T2x12 = 1;
    TM2PS = 0;
    T2L = (unsigned char)UART_RELOAD;
    T2H = (unsigned char)(UART_RELOAD >> 8);
    S1BRT = 1;
    T2R = 1;
}

static unsigned int Timer3_Read(void)
{
    unsigned char high;
    unsigned char low;

    /* 读取期间若低字节进位，则重新获取一致的计数。 */
    do {
        high = T3H;
        low = T3L;
    } while (high != T3H);
    return ((unsigned int)high << 8) | low;
}

static void WaitUs(unsigned int duration_us)
{
    unsigned int start = Timer3_Read();  /* 记下当前计数。 */
    unsigned int ticks = duration_us * (unsigned int)TIMER_TICKS_US;  /* 微秒换成计数。 */
    while ((unsigned int)(Timer3_Read() - start) < ticks) {  /* 以 16 位差值处理回绕。 */
    }
}

static unsigned char Gray_Scan(void)
{
    unsigned char address;
    unsigned char frame = 0;

    /* 按硬件地址扫描，保留传感器原始高低电平。 */
    for (address = 0; address < 8U; ++address) {
        GrayS0 = (address & 1U) != 0U;
        GrayS1 = (address & 2U) != 0U;
        GrayS2 = (address & 4U) != 0U;
        WaitUs(SETTLE_US);
        if (GrayOut) {
            frame |= (unsigned char)(1U << address);
        }
    }
    return frame;
}

static void Uart_Send(unsigned char character)
{
    TI = 0;               /* 清除上一次发送完成标志。 */
    SBUF = character;     /* 启动发送这一字节。 */
    while (!TI) {         /* 等待硬件发送完成。 */
    }
}

static void PrintFrame(unsigned char frame)
{
    unsigned char address;

    for (address = 0; address < 8U; ++address) {
        Uart_Send('C');
        Uart_Send('H');
        Uart_Send((unsigned char)('0' + address));
        Uart_Send('=');
        Uart_Send((frame & (1U << address)) ? '1' : '0');
        Uart_Send(address == 7U ? '\r' : ' ');
    }
    Uart_Send('\n');
}

void main(void)
{
    unsigned int elapsed_ms;

    Board_Init();
    for (;;) {
        gray_raw = Gray_Scan();
        PrintFrame(gray_raw);
        for (elapsed_ms = 0; elapsed_ms < REPORT_MS; ++elapsed_ms) {
            WaitUs(1000U);
        }
    }
}
