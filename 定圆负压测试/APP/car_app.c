#include "car_app.h"
#include "car_config.h"
#include "encoder.h"
#include "motor.h"
#include "fan_esc.h"
#include "wheel_pi.h"

/* 角速度 = 左右轮速差 / 轮距。按 10 ms 周期四舍五入圈时。 */
#define ARC_FRAMES ((6283UL * CAR_TRACK_MM * CAR_CIRCLE_LAPS + 5UL * CAR_CIRCLE_DIFF) / (10UL * CAR_CIRCLE_DIFF))
#define STRAIGHT_COUNTS ((200000UL * CAR_STRAIGHT_MM + 816UL) / 817UL)
#define LAUNCH_FRAMES ((CAR_START_DELAY_MS + CAR_FAN_SPINUP_MS) / 10U)
/* 保留指定差速，把两轮目标一起移入允许区间。 */
#define INNER_REQUEST (CAR_BASE_SPEED - (CAR_CIRCLE_DIFF * (100L - CAR_OUTER_PERCENT) + 50L) / 100L)
#define INNER_CEILING (CAR_MAX_SPEED - CAR_CIRCLE_DIFF)
#if INNER_REQUEST < CAR_MIN_INNER_SPEED
#define INNER_TARGET CAR_MIN_INNER_SPEED
#elif INNER_REQUEST > INNER_CEILING
#define INNER_TARGET INNER_CEILING
#else
#define INNER_TARGET INNER_REQUEST
#endif
#define SPEED_READY (CAR_BASE_SPEED - CAR_BASE_SPEED / 20)

enum RunStage { WAITING, STRAIGHT, CIRCLE, FINISHED };
static unsigned char phase, stage, start_frames, steady_frames;
static unsigned long elapsed, straight_counts;
static int target;
static unsigned int left_pwm, right_pwm;
static WheelPI left_pi, right_pi;

void Car_Init(void)
{
    Motor_Init();
    Motor_Stop();
    FanEsc_Init();
    Encoder_Init();
}

static int WheelSpeed(const EncoderSample *sample, unsigned char forward)
{
    unsigned long speed = (sample->pulses * 817UL + 500UL) / 1000UL;
    if (speed > 6000UL) speed = 6000UL;
    return sample->direction == forward ? (int)speed : -(int)speed;
}

static void Finish(void)
{
    Motor_Stop();
    FanEsc_SetPulse(CAR_FAN_IDLE_US);
    stage = FINISHED;
}

static void ControlWheels(void)
{
    EncoderSample left, right;
    int left_speed, right_speed, left_target, right_target;
    unsigned char left_valid, right_valid;

    if (stage == FINISHED) return;
    Encoder_Read(&left, &right);
    if (stage == WAITING) {
        ++elapsed;
#if CAR_FAN_ENABLE
        if (elapsed == CAR_START_DELAY_MS / 10U)
            FanEsc_SetPulse(CAR_FAN_PULSE(CAR_FAN_START_PCT));
#endif
        if (elapsed < LAUNCH_FRAMES) return;
#if CAR_FAN_ENABLE
        FanEsc_SetPulse(CAR_FAN_PULSE(CAR_FAN_RUN_PCT));
#endif
        elapsed = 0;
        stage = STRAIGHT;
        start_frames = CAR_START_FRAMES;
    }

    left_valid = left.stable || !left.pulses;
    right_valid = right.stable || !right.pulses;
    left_speed = WheelSpeed(&left, CAR_LEFT_FORWARD_DIR);
    right_speed = WheelSpeed(&right, CAR_RIGHT_FORWARD_DIR);
    if (stage == STRAIGHT) {
        if (++elapsed > CAR_STRAIGHT_TIMEOUT_MS / 10U) {
            Finish();
            return;
        }
        if (left_valid && left_speed > 0) straight_counts += left.pulses;
        if (right_valid && right_speed > 0) straight_counts += right.pulses;

        target += CAR_ACCEL_STEP;
        if (target > CAR_BASE_SPEED) target = CAR_BASE_SPEED;
        /* 直线距离和轮速都达标才进弯。连续五拍达到目标速度的 95%。 */
        if (!start_frames && target == CAR_BASE_SPEED && left_valid && right_valid &&
            left_speed >= SPEED_READY && right_speed >= SPEED_READY) {
            if (steady_frames < 5U) ++steady_frames;
        } else {
            steady_frames = 0;
        }
        if (straight_counts >= STRAIGHT_COUNTS && steady_frames == 5U) {
            stage = CIRCLE;
            elapsed = 0;
        }
    }

    left_target = right_target = target;
    if (stage == CIRCLE) {
        if (elapsed++ >= ARC_FRAMES) {
            Finish();
            return;
        }
#if CAR_TURN_LEFT
        left_target = (int)INNER_TARGET;
        right_target = left_target + CAR_CIRCLE_DIFF;
#else
        right_target = (int)INNER_TARGET;
        left_target = right_target + CAR_CIRCLE_DIFF;
#endif
    }

    /* 保持原版固定起转 PWM 和各轮独立 DIR 判定。 */
    if (start_frames || left_valid)
        left_pwm = WheelPI_Update(&left_pi, left_target - left_speed, CAR_LEFT_START_PWM, start_frames != 0U);
    if (start_frames || right_valid)
        right_pwm = WheelPI_Update(&right_pi, right_target - right_speed, CAR_RIGHT_START_PWM, start_frames != 0U);
    Motor_Apply(CAR_DUTY_TICKS(left_pwm), CAR_DUTY_TICKS(right_pwm));
    if (start_frames) --start_frames;
}

void Car_Tick(void)
{
    if (++phase == 10U) {
        phase = 0;
        ControlWheels();
    }
}