#include "wheel_pi.h"
#include "car_config.h"

unsigned int WheelPI_Update(WheelPI *state, int error, unsigned int start_pwm,
                            unsigned char starting)
{
    long output;

    if (starting) {
        /* 从已实测的起转 PWM 开始，避免低速目标一开始给不够力。 */
        output = (long)start_pwm * 1000L;
    } else {
        /* P 看本拍误差的变化，I 按本拍误差逐步补偿。 */
        output = state->output_scaled +
                 CAR_SPEED_KP * ((long)error - state->previous_error) +
                 CAR_SPEED_KI_STEP * error;
    }
    if (output < 0L) output = 0L;
    if (output > (long)CAR_MAX_PWM * 1000L) output = (long)CAR_MAX_PWM * 1000L;
    /* 保存限幅后的状态，避免积分在上限以外继续累积。 */
    state->output_scaled = output;
    state->previous_error = error;
    return (unsigned int)(output / 1000L);
}
