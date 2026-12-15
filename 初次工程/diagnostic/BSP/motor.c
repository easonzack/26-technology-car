#include "board.h"
#include "car_config.h"
#include "motor.h"

static void WriteDuty(unsigned int left_ticks, unsigned int right_ticks)
{
    if (left_ticks > CAR_PWM_TICKS) {
        left_ticks = (unsigned int)CAR_PWM_TICKS;
    }
    if (right_ticks > CAR_PWM_TICKS) {
        right_ticks = (unsigned int)CAR_PWM_TICKS;
    }
    PWMA_CCR1H = (unsigned char)(left_ticks >> 8);
    PWMA_CCR1L = (unsigned char)left_ticks;
    PWMA_CCR2H = (unsigned char)(right_ticks >> 8);
    PWMA_CCR2L = (unsigned char)right_ticks;
}

void Motor_Init(void)
{
    /* 先把左右 IN1/IN2 的 GPIO 锁存值清零，再配置为推挽。 */
    P2 &= (unsigned char)~WHEEL_INPUT_MASK;
    P2M1 &= (unsigned char)~WHEEL_INPUT_MASK;
    P2M0 |= WHEEL_INPUT_MASK;
    PWMA_CR1 = 0;
    PWMA_BKR = 0;
    PWMA_ENO = 0;
    PWMA_CCER1 = 0;
    PWMA_CCER2 = 0;

    /* CH1/CH2 选 P2.0/P2.2，PWM 模式 1，比较值在更新事件生效。 */
    PWMA_PS = 0x05U;
    PWMA_PSCRH = 0;
    PWMA_PSCRL = 0;
    PWMA_ARRH = (unsigned char)((CAR_PWM_TICKS - 1UL) >> 8);
    PWMA_ARRL = (unsigned char)(CAR_PWM_TICKS - 1UL);
    PWMA_CCMR1 = 0x68U;
    PWMA_CCMR2 = 0x68U;
    WriteDuty(0U, 0U);
    PWMA_EGR = 0x01U;
    PWMA_CCER1 = 0x11U;
    PWMA_BKR = 0x80U;
    PWMA_CR1 = 0x81U;
}

void Motor_Stop(void)
{
    /* 关闭复用输出，恢复初始化时锁存的低电平，再清旧的 PWM 比较值。 */
    PWMA_ENO = 0;
    WriteDuty(0U, 0U);
    PWMA_EGR = 0x01U;
}

void Motor_Apply(unsigned int left_ticks, unsigned int right_ticks)
{
    if (!CAR_MOTION_ENABLED || (left_ticks == 0U && right_ticks == 0U)) {
        Motor_Stop();
        return;
    }

    /* 左右 IN1 独立调速，两个 IN2 保持低电平。 */
    WriteDuty(left_ticks, right_ticks);
    PWMA_ENO = WHEEL_PWM_ENABLE_MASK;
}
