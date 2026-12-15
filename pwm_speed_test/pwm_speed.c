 #include "settings.h"


#define UART_BAUD       115200UL
#define UART_DIVISOR    (4UL * UART_BAUD)
#define UART_RELOAD     (65536UL - (SYSCLK_HZ + UART_DIVISOR / 2UL) / UART_DIVISOR)
static void Board_Init(void)
{
    EA = 0;
    EAXFR = 1;
    /* AT8236 两侧 IN1/IN2 全部推挽输出低，上电关闭驱动。 */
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

#include "drive.inc"



static volatile unsigned int clock_ms;
static unsigned int left_pwm = DEFAULT_LEFT, right_pwm = DEFAULT_RIGHT;
static unsigned int last_left, last_right, sample_time, setting;
static unsigned char running, samples, field, has_digit, bad_setting;
static unsigned long sum_left, sum_right;

void Tick_ISR(void) interrupt TMR4_VECTOR
{
    T4IF = 0;
    ++clock_ms;
}

static unsigned int Millis(void)
{
    unsigned int result;
    EA = 0;
    result = clock_ms;
    EA = 1;
    return result;
}

static void EndLine(void)
{
    Uart_Send('\r');
    Uart_Send('\n');
}

static void Reply(unsigned char status)
{
    Uart_Send(status);
    EndLine();
}

/* 以 mm/s 整数保存测量值，显示时移动小数点，保留三位。 */
static void PrintMetersPerSecond(unsigned long speed_mm_s)
{
    unsigned int fraction = (unsigned int)(speed_mm_s % 1000UL);

    PrintNumber(speed_mm_s / 1000UL);
    Uart_Send('.');
    Uart_Send((unsigned char)('0' + fraction / 100U));
    Uart_Send((unsigned char)('0' + fraction / 10U % 10U));
    Uart_Send((unsigned char)('0' + fraction % 10U));
}

static void PrintPair(unsigned char kind, unsigned long left, unsigned long right)
{
    Uart_Send(kind);
    Uart_Send(' '); Uart_Send('L'); Uart_Send('=');
    if (kind == 'P') PrintNumber(left);
    else PrintMetersPerSecond(left);
    Uart_Send(' '); Uart_Send('R'); Uart_Send('=');
    if (kind == 'P') PrintNumber(right);
    else {
        PrintMetersPerSecond(right);
        Uart_Send(' '); Uart_Send('m'); Uart_Send('/'); Uart_Send('s');
    }
    EndLine();
}

static unsigned int CompareTicks(unsigned int pwm)
{
    return (unsigned int)((CAR_PWM_TICKS * pwm) / PWM_FULL_SCALE);
}

static void Start(void)
{
    last_left = ReadCounter(0);
    last_right = ReadCounter(1);
    samples = 0;
    sum_left = sum_right = 0;
    sample_time = Millis();
    running = 1;
    Motor_Apply(CompareTicks(left_pwm), CompareTicks(right_pwm));
    PrintPair('P', left_pwm, right_pwm);
}

/* 26 mm 轮径、10000 脉冲/圈、500 ms 窗口：每个脉冲约 0.016336 mm/s。 */
static unsigned long Speed(unsigned long count, unsigned char windows)
{
    return (count * 16336UL + 500000UL * windows) / (1000000UL * windows);
}

static void Sample(void)
{
    unsigned int left = ReadCounter(0);
    unsigned int right = ReadCounter(1);
    unsigned int left_count = (unsigned int)(left - last_left);
    unsigned int right_count = (unsigned int)(right - last_right);

    last_left = left;
    last_right = right;
    PrintPair('V', Speed(left_count, 1U), Speed(right_count, 1U));
    if (running) {
        ++samples;
        if (samples > SAMPLE_COUNT - AVERAGE_COUNT) {
            sum_left += left_count;
            sum_right += right_count;
        }
        if (samples == SAMPLE_COUNT) {
            Motor_Stop();
            running = 0;
            PrintPair('A', Speed(sum_left, AVERAGE_COUNT), Speed(sum_right, AVERAGE_COUNT));
            Reply('D');
        }
    }
}
/* 空闲时用 l650! 或 r500! 设置。运行时只接受停车指令。 */
static void Command(unsigned char c)
{
    if (c == 'x') {
        Motor_Stop();
        running = 0;
        field = 0;
        Reply('X');
    } else if (!running) {
        if (field) {
            if (c == '!' || c == '\r' || c == '\n') {
                if (has_digit && !bad_setting && setting <= PWM_FULL_SCALE) {
                    if (field == 'l') left_pwm = setting;
                    else right_pwm = setting;
                    PrintPair('P', left_pwm, right_pwm);
                } else {
                    Reply('?');
                }
                field = 0;
            } else if (c >= '0' && c <= '9' && setting <= PWM_FULL_SCALE / 10U) {
                setting = setting * 10U + (c - '0');
                has_digit = 1;
            } else {
                bad_setting = 1;
            }
        } else if (c == 'l' || c == 'r') {
            field = c;
            setting = 0;
            has_digit = bad_setting = 0;
        } else if (c == 'g') {
            Start();
        } else if (c == '?') {
            PrintPair('P', left_pwm, right_pwm);
        }
    }
}

void main(void)
{
    unsigned char command;
    Board_Init();
    Motor_Init();

    /* T4 每 1 ms 中断；T2 保留给 UART1，T0/T1 继续数硬件脉冲。 */
    T4R = 0;
    T4_CT = 0;
    T4x12 = 1;
    TM4PS = 0;
    T4L = (unsigned char)(65536UL - SYSCLK_HZ / 1000UL);
    T4H = (unsigned char)((65536UL - SYSCLK_HZ / 1000UL) >> 8);
    T4IF = 0;
    ET4 = 1;
    T4R = 1;
    EA = 1;
    last_left = ReadCounter(0);
    last_right = ReadCounter(1);
    sample_time = Millis();

    for (;;) {
        if (RI) {
            command = SBUF;
            RI = 0;
            Command(command);
        }
        if ((unsigned int)(Millis() - sample_time) >= SAMPLE_MS) {
            sample_time += SAMPLE_MS;
            Sample();
        }
    }
}
