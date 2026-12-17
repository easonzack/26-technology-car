#include "board.h"
#include "car_config.h"
#include "fan_esc.h"

/* 与独立风扇工程一致，35 MHz 分频至 1 MHz，每个计数为 1 us。 */
#define FAN_PWM_DIV (CAR_SYSCLK_HZ / 1000000UL - 1UL)
#define FAN_PWM_ARR (20000UL - 1UL)

/* 比较值预装载，下一帧生效。停机时持续发送最低油门。 */
void FanEsc_SetPulse(unsigned int pulse_us)
{
    PWMB_CCR5H = (unsigned char)(pulse_us >> 8);
    PWMB_CCR5L = (unsigned char)pulse_us;
}

void FanEsc_Init(void)
{
    /* P0.0 推挽输出，使用独立的 PWMB CH5 输出 50 Hz 电调信号。 */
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
    FanEsc_SetPulse(CAR_FAN_IDLE_US);
    PWMB_EGR = 0x01U;
    PWMB_SR1 = 0;
    PWMB_CCER1 = 0x01U;
    PWMB_ENO = 0x01U;
    PWMB_BKR = 0x80U;
    PWMB_CR1 = 0x81U;
}
