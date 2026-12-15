#include <STC32G.H>
#include "fan_esc_config.h"

#define FAN_PWM_DIV       (FAN_SYSCLK_HZ / 1000000UL - 1UL)
#define FAN_PWM_ARR       (FAN_FRAME_US - 1UL)
#define UART_DIVISOR      (4UL * FAN_BAUD)
#define UART_RELOAD       (65536UL - (FAN_SYSCLK_HZ + UART_DIVISOR / 2UL) / UART_DIVISOR)
#define STATE_IDLE        0U
#define STATE_UP          1U
#define STATE_DOWN        2U

static unsigned char stage;
static unsigned char step_frames;
static unsigned int ready_frames;
static unsigned char arm_frames;
volatile unsigned int fan_pulse_us;

static void Esc_SetPulse(unsigned int pulse_us)
{
    fan_pulse_us = pulse_us;                            /* 供 Keil Watch 查看。 */
    PWMB_CCR5H = (unsigned char)(pulse_us >> 8);          /* 比较值高字节。 */
    PWMB_CCR5L = (unsigned char)pulse_us;                 /* 比较值低字节。 */
}

static void Hardware_Init(void)
{
    EA = 0;
    EAXFR = 1;

    /* P0.0 先置低。关闭通道后配置 PWMB CH5 的复用和预装载。 */
    P0 &= 0xFEU;
    P0M1 &= 0xFEU;
    P0M0 |= 0x01U;
    PWMB_CR1 = 0;
    PWMB_ENO = 0;
    PWMB_BKR = 0;
    PWMB_IER = 0;
    PWMB_CCER1 = 0;
    PWMB_CCER2 = 0;
    PWMB_PS = (PWMB_PS & 0xFCU) | 0x02U;
    PWMB_CCMR1 = 0x68U;
    PWMB_PSCRH = (unsigned char)(FAN_PWM_DIV >> 8);
    PWMB_PSCRL = (unsigned char)FAN_PWM_DIV;
    PWMB_ARRH = (unsigned char)(FAN_PWM_ARR >> 8);
    PWMB_ARRL = (unsigned char)FAN_PWM_ARR;
    PWMB_RCR = 0;
    Esc_SetPulse(FAN_IDLE_US);
    PWMB_EGR = 0x01U;
    PWMB_SR1 = 0;
    PWMB_CCER1 = 0x01U;
    PWMB_ENO = 0x01U;
    PWMB_BKR = 0x80U;
    PWMB_CR1 = 0x81U;

    /* UART1 使用 P3.0 RX / P3.1 TX，T2 产生波特率。 */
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
    if (TI) {                       /* 发送忙时跳过提示，保证控制循环继续。 */
        TI = 0;                      /* 清除发送完成标志。 */
        SBUF = letter;               /* 开始发送本次状态。 */
    }
}

static void ReturnToIdle(void)
{
    Esc_SetPulse(FAN_IDLE_US);        /* 在下一帧使用最低油门。 */
    stage = STATE_IDLE;             /* 结束本轮测试。 */
    step_frames = 0;                /* 清空斜坡节拍。 */
    arm_frames = 0;                 /* 下一轮需要重新确认。 */
}

static void HandleCommand(void)
{
    unsigned char command;

    if (!RI) {
        return;
    }
    command = SBUF;
    RI = 0;
    if (command == 'x' || command == 'X') {
        ReturnToIdle();
        Reply('X');
    } else if (stage == STATE_IDLE) {
        /* 确认后只保留 5 秒启动窗口，不缓存提前发送的启动指令。 */
        if (command == 'a' || command == 'A') {
            if (ready_frames == FAN_START_FRAMES) {
                arm_frames = FAN_ARM_FRAMES;
                Reply('A');
            } else {
                Reply('W');
            }
        } else if (command == 'g' || command == 'G') {
            if (arm_frames != 0U) {
                stage = STATE_UP;
                step_frames = 0;
                arm_frames = 0;
                Reply('G');
            } else {
                Reply('W');
            }
        }
    }
}

static void HandleFrame(void)
{
    unsigned int next_pulse;

    /* 提示 R 表示程序已发最低油门 3 秒，不代表电调已确认就绪。 */
    if (ready_frames < FAN_START_FRAMES) {
        if (++ready_frames == FAN_START_FRAMES) {
            Reply('R');
        }
    }
    if (arm_frames != 0U) {
        --arm_frames;
    }
    if (stage == STATE_IDLE || ++step_frames < FAN_STEP_FRAMES) {
        return;
    }
    step_frames = 0;

    /* 每 100 ms 变化 6 µs，到上限后按同样速率返回最低油门。 */
    if (stage == STATE_UP) {
        next_pulse = fan_pulse_us + FAN_STEP_US;
        if (next_pulse >= FAN_PEAK_US) {
            next_pulse = FAN_PEAK_US;
            stage = STATE_DOWN;
        }
        Esc_SetPulse(next_pulse);
    } else if (fan_pulse_us <= FAN_IDLE_US + FAN_STEP_US) {
        ReturnToIdle();
        Reply('D');
    } else {
        Esc_SetPulse(fan_pulse_us - FAN_STEP_US);
    }
}

void main(void)
{
    Hardware_Init();                /* 初始化后只输出最低油门。 */
    for (;;) {
        HandleCommand();            /* 每次循环先处理退出指令。 */
        if ((PWMB_SR1 & 0x01U) != 0U) {
            PWMB_SR1 = 0;            /* 确认本次 PWM 更新事件。 */
            HandleFrame();           /* 按 20 ms 帧推进测试。 */
        }
    }
}
