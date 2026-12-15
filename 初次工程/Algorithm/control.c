#include "car_config.h"
#include "control.h"

float Algo_Clamp(float value, float lower, float upper)
{
    if (value < lower) {
        return lower;
    }
    if (value > upper) {
        return upper;
    }
    return value;
}

float Algo_WheelSpeed(long pulses, unsigned long counts_per_turn,
                      float diameter_m, float elapsed_s)
{
    /* 每个计数对应轮周长除以每轮计数，速度单位为 m/s。 */
    if (counts_per_turn == 0UL || diameter_m <= 0.0f || elapsed_s <= 0.0f) {
        return 0.0f;
    }
    return (float)pulses * (3.14159265f * diameter_m)
           / ((float)counts_per_turn * elapsed_s);
}

unsigned char Algo_GrayError(unsigned char frame, float span_m, float *error_m)
{
    unsigned char channel;
    unsigned char hits = 0;
    int weight_sum = 0;

    /* 位 0 对应最左，八个位置等距排列。 */
    for (channel = 0; channel < 8U; ++channel) {
        if ((frame & (1U << channel)) != 0U) {
            weight_sum += 2 * (int)channel - 7;
            ++hits;
        }
    }
    if (hits == 0U) {
        return 0;
    }
    *error_m = span_m * (float)weight_sum / (14.0f * (float)hits);
    return 1;
}

float Algo_SpeedPI(SpeedPI *state, const SpeedGains *gains, float target,
                   float actual, float dt_s, float max_duty)
{
    float error_v = target - actual;
    float base = gains->feedforward * target + gains->kp * error_v;
    float delta = gains->ki * error_v * dt_s;
    float candidate = Algo_Clamp(state->integral + delta, -max_duty, max_duty);

    if (target <= 0.0f) {
        state->integral = 0.0f;
        return 0.0f;
    }

    /* 饱和时仅积累有助于退出饱和的误差。 */
    if (!((base + candidate > max_duty && delta > 0.0f) ||
          (base + candidate < 0.0f && delta < 0.0f))) {
        state->integral = candidate;
    }
    return Algo_Clamp(base + state->integral, 0.0f, max_duty);
}

#if CAR_TRACK_USE_D
float Algo_TrackPD(TrackPD *state, float error_m, float kp, float kd,
                   float dt_s, float limit_mps)
{
    float derivative = 0.0f;

    /* 首帧建立历史，不计算突变的微分项。 */
    if (state->valid) {
        derivative = (error_m - state->last_error) / dt_s;
    }
    state->last_error = error_m;
    state->valid = 1;
    return Algo_Clamp(kp * error_m + kd * derivative, -limit_mps, limit_mps);
}
#endif
