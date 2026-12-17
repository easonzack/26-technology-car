#include <STC32G.H>
#include "settings.h"
#include "drive.inc"

static unsigned int ReadTimer3(void)
{
    unsigned char high;
    unsigned char low;

    do {
        high = T3H;
        low = T3L;
    } while (high != T3H);
    return ((unsigned int)high << 8) | low;
}

static void WaitMs(unsigned int milliseconds)
{
    unsigned int start = ReadTimer3();

    while (milliseconds != 0U) {
        /* T3 每微秒计数一次，无符号差值允许跨一次 16 位回绕。 */
        while ((unsigned int)(ReadTimer3() - start) < 1000U) {
        }
        start += 1000U;
        --milliseconds;
    }
}

static void DriveFor(unsigned int left_pwm, unsigned int right_pwm,
                     unsigned int duration_ms)
{
    Motor_Apply((unsigned int)(CAR_PWM_TICKS * left_pwm / PWM_FULL_SCALE),
                (unsigned int)(CAR_PWM_TICKS * right_pwm / PWM_FULL_SCALE));
    WaitMs(duration_ms);
}

void main(void)
{
    EA = 0;
    EAXFR = 1;
    Motor_Init();

    /* 沿用定距工程的 T3 自由运行配置，35 分频得到 1 MHz。 */
    T4T3M &= 0xF0U;
    TM3PS = (unsigned char)(SYSCLK_HZ / 1000000UL - 1UL);
    T3L = 0;
    T3H = 0;
    T4T3M |= 0x0AU;

    WaitMs(WAIT_MS);
    DriveFor(START_PWM, START_PWM, START_MS);
    DriveFor(STRAIGHT_PWM, STRAIGHT_PWM, STRAIGHT_IN_MS);
    DriveFor(TURN_INNER_PWM, TURN_OUTER_PWM, TURN_MS);
    DriveFor(TURN_OUTER_PWM, TURN_INNER_PWM, TURN_MS);
    DriveFor(STRAIGHT_PWM, STRAIGHT_PWM, STRAIGHT_OUT_MS);
    Motor_Stop();

    for (;;) {
    }
}
