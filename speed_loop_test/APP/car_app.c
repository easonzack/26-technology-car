#include "car_app.h"
#include "car_config.h"
#include "encoder.h"
#include "motor.h"
#include "wheel_pi.h"

#define REPORT_DIVISOR (1000UL * CAR_REPORT_FRAMES) /* 按统计帧数换算平均速度，单位 mm/s。 */
static unsigned char phase, running, start_frames, report_frames;
static unsigned int left_pwm, right_pwm;
unsigned int car_report_left_pwm, car_report_right_pwm;
static unsigned long left_counts, right_counts;
static WheelPI left_pi, right_pi;

unsigned int car_target, car_report_target, car_report_left, car_report_right;
unsigned char car_report_ready;

void Car_Init(void)
{
    Motor_Init();
    Encoder_Init();
}

/* g 启动低档，h 和 l 切换速度，x 随时关电机。 */
void Car_Command(unsigned char command)
{
    if (command == 'x') {
        Motor_Stop();
        running = 0;
        car_target = 0;
        left_pwm = right_pwm = 0;
    } else if (!running && command == 'g') {
        car_target = CAR_BASE_SPEED;
        start_frames = CAR_START_FRAMES;
        running = 1;
    } else if (running && command == 'h') {
        car_target = CAR_STEP_SPEED;
    } else if (running && command == 'l') {
        car_target = CAR_BASE_SPEED;
    }
}

static int WheelSpeed(const EncoderSample *sample, unsigned char forward)
{
    unsigned int speed = (unsigned int)((sample->pulses * 817UL + 500UL) / 1000UL);

    if (speed > 6000U) speed = 6000U;
    return sample->direction == forward ? (int)speed : -(int)speed;
}

void Car_Tick(void)
{
    EncoderSample left, right;


    /* 10 ms 整理一次计数并更新左右速度 PI。 */
    if (++phase < 10U) return;
    phase = 0;
    Encoder_Read(&left, &right);

    left_counts += left.pulses;
    right_counts += right.pulses;
    if (++report_frames == CAR_REPORT_FRAMES) {
        car_report_target = car_target;
        car_report_left_pwm = left_pwm;
        car_report_right_pwm = right_pwm;
        car_report_left = (unsigned int)((left_counts * 817UL + REPORT_DIVISOR / 2UL) / REPORT_DIVISOR);
        car_report_right = (unsigned int)((right_counts * 817UL + REPORT_DIVISOR / 2UL) / REPORT_DIVISOR);
        report_frames = 0;
        left_counts = right_counts = 0;
        car_report_ready = 1;
    }

    if (!running) return;

    /* 起转阶段保持固定 PWM。每侧独立验证反馈，DIR 瞬变只影响对应轮。 */
    if (start_frames || left.stable || !left.pulses) {
        left_pwm = WheelPI_Update(&left_pi, (int)car_target - WheelSpeed(&left, CAR_LEFT_FORWARD_DIR),
                                  CAR_LEFT_START_PWM, start_frames != 0U);
    }
    if (start_frames || right.stable || !right.pulses) {
        right_pwm = WheelPI_Update(&right_pi, (int)car_target - WheelSpeed(&right, CAR_RIGHT_FORWARD_DIR),
                                   CAR_RIGHT_START_PWM, start_frames != 0U);
    }
    Motor_Apply(CAR_DUTY_TICKS(left_pwm), CAR_DUTY_TICKS(right_pwm));
    if (start_frames) --start_frames;
}