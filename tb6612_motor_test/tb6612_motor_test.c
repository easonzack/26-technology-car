#include <STC32G.H>
#include "test_config.h"

#define PWM_TICKS       (SYSCLK_HZ / PWM_HZ)
#define PWM_RELOAD      (PWM_TICKS - 1UL)
#define BASE_COMPARE    (PWM_TICKS * BASE_DUTY_PCT / 100UL)
#define DIFF_COMPARE    (PWM_TICKS * DIFF_DUTY_PCT / 100UL)
#define RIGHT_END_MS    (ACCEL_MS + TURN_MS)
#define TURN_END_MS     (RIGHT_END_MS + TURN_MS)
#define PROFILE_END_MS  (TURN_END_MS + DECEL_MS)
#define TIMER_RELOAD    (65536UL - SYSCLK_HZ / 1000UL)
#define UART_DIVISOR    (4UL * UART_BAUD)
#define UART_RELOAD     (65536UL - (SYSCLK_HZ + UART_DIVISOR / 2UL) / UART_DIVISOR)
#define MOTOR_MASK      0x7FU

sbit AIN1 = P2^1;
sbit AIN2 = P2^3;
sbit BIN1 = P2^4;
sbit BIN2 = P2^5;
sbit STBY = P2^6;

static unsigned int elapsed_ms;
static unsigned char running;
static unsigned int rest_ms;

static void SetPwm(unsigned int left, unsigned int right)
{
    PWMA_CCR1H = (unsigned char)(left >> 8);  /* 写 A 路比较值高字节。 */
    PWMA_CCR1L = (unsigned char)left;         /* 写 A 路比较值低字节。 */
    PWMA_CCR2H = (unsigned char)(right >> 8); /* 写 B 路比较值高字节。 */
    PWMA_CCR2L = (unsigned char)right;        /* 写 B 路比较值低字节。 */
}

static void HardwareInit(void)
{
    EA = 0;
    EAXFR = 1;

    /* 先将 P2.0～P2.6 的锁存值清零，再设推挽，STBY 保持低。 */
    P2 &= (unsigned char)~MOTOR_MASK;
    P2M1 &= (unsigned char)~MOTOR_MASK;
    P2M0 |= MOTOR_MASK;

    /* PWMA CH1/CH2 分别复用到 P2.0/P2.2，输出同频独立占空比。 */
    PWMA_CR1 = 0;
    PWMA_ENO = 0;
    PWMA_BKR = 0;
    PWMA_CCER1 = 0;
    PWMA_CCER2 = 0;
    PWMA_PS = 0x05U;
    PWMA_PSCRH = 0;
    PWMA_PSCRL = 0;
    PWMA_ARRH = (unsigned char)(PWM_RELOAD >> 8);
    PWMA_ARRL = (unsigned char)PWM_RELOAD;
    PWMA_CCMR1 = 0x68U;
    PWMA_CCMR2 = 0x68U;
    SetPwm(0U, 0U);
    PWMA_EGR = 0x01U;
    PWMA_CCER1 = 0x11U;
    PWMA_ENO = 0x05U;
    PWMA_BKR = 0x80U;
    PWMA_CR1 = 0x81U;

    /* T0 模式 0 在 STC32G 上是 16 位自动重载，轮询 1 ms 溢出标志。 */
    TR0 = 0;
    TMOD &= 0xF0U;
    T0x12 = 1;
    TM0PS = 0;
    TL0 = (unsigned char)TIMER_RELOAD;
    TH0 = (unsigned char)(TIMER_RELOAD >> 8);
    TF0 = 0;
    TR0 = 1;

    /* UART1：P3.0 RX、P3.1 TX，T2 产生 115200 波特率。 */
    P_SW1 &= 0x3FU;
    P3 |= 0x02U;
    P3M1 = (P3M1 & 0xFCU) | 0x01U;
    P3M0 = (P3M0 & 0xFCU) | 0x02U;
    SCON = 0x50U;
    T2R = 0;
    T2_CT = 0;
    T2x12 = 1;
    TM2PS = 0;
    T2L = (unsigned char)UART_RELOAD;
    T2H = (unsigned char)(UART_RELOAD >> 8);
    S1BRT = 1;
    T2R = 1;
    TI = 1;
}

static void Reply(unsigned char letter)
{
    if (TI) {              /* 串口空闲才回传，避免阻塞停机计时。 */
        TI = 0;            /* 清上一字节的发送完成标志。 */
        SBUF = letter;     /* 启动本次发送。 */
    }
}

static void Stop(void)
{
    STBY = 0;              /* 先关闭驱动，输出进入高阻。 */
    SetPwm(0U, 0U);        /* 清空两路占空比。 */
    AIN1 = 0;              /* 清 A 路方向输入 1。 */
    AIN2 = 0;              /* 清 A 路方向输入 2。 */
    BIN1 = 0;              /* 清 B 路方向输入 1。 */
    BIN2 = 0;              /* 清 B 路方向输入 2。 */
    running = 0U;          /* 结束本轮跑动。 */
    rest_ms = REST_MS;     /* 暂停接收启动，留出滑行时间。 */
}

static void Start(void)
{
    /* 使能前先设两个电机方向，初始占空比为零。 */
    AIN1 = LEFT_IN1_FORWARD;
    AIN2 = !LEFT_IN1_FORWARD;
    BIN1 = RIGHT_IN1_FORWARD;
    BIN2 = !RIGHT_IN1_FORWARD;
    SetPwm(0U, 0U);
    PWMA_EGR = 0x01U;
    elapsed_ms = 0U;
    running = 1U;
    STBY = 1;
    Reply('G');
}

static void HandleCommand(unsigned char command)
{
    if (command == 'x' || command == 'X') {
        Stop();
        Reply('X');
    } else if (command == 'g' || command == 'G') {
        if (!running && rest_ms == 0U) {
            Start();
        } else {
            Reply('W');
        }
    }
}

static void UpdateProfile(void)
{
    unsigned int base;
    unsigned int difference = 0U;
    unsigned int edge_ms;
    unsigned int turn_elapsed_ms;
    unsigned char turn_left = 0U;

    /* 相同占空比加速，左右各差速一次，每段两端渐变，最后同步减速。 */
    if (elapsed_ms < ACCEL_MS) {
        base = (unsigned int)(BASE_COMPARE * elapsed_ms / ACCEL_MS);
    } else if (elapsed_ms < TURN_END_MS) {
        base = (unsigned int)BASE_COMPARE;
        turn_left = elapsed_ms >= RIGHT_END_MS;
        turn_elapsed_ms = elapsed_ms - (turn_left ? RIGHT_END_MS : ACCEL_MS);
        edge_ms = turn_elapsed_ms;
        if (TURN_MS - turn_elapsed_ms < edge_ms) {
            edge_ms = TURN_MS - turn_elapsed_ms;
        }
        if (edge_ms > TURN_BLEND_MS) {
            edge_ms = TURN_BLEND_MS;
        }
        difference = (unsigned int)(DIFF_COMPARE * edge_ms / TURN_BLEND_MS);
    } else {
        base = (unsigned int)(BASE_COMPARE * (PROFILE_END_MS - elapsed_ms) / DECEL_MS);
    }
    if (turn_left) {
        SetPwm(base - difference, base + difference);
    } else {
        SetPwm(base + difference, base - difference);
    }
}

static void Tick(void)
{
    if (rest_ms != 0U) {
        --rest_ms;
    }
    if (!running) {
        return;
    }

    ++elapsed_ms;
    if (elapsed_ms >= PROFILE_END_MS) {
        Stop();
        Reply('D');
    } else if (elapsed_ms % PROFILE_STEP_MS == 0U) {
        UpdateProfile();
    }
}

void main(void)
{
    unsigned char command;

    HardwareInit();
    Reply('R');
    for (;;) {
        /* 非阻塞主循环先推进跑动时序，再读取串口。 */
        if (TF0) {
            TF0 = 0;
            Tick();
        }
        if (RI) {
            command = SBUF;
            RI = 0;
            HandleCommand(command);
        }
    }
}
