#include "car_app.h"
#include "car_config.h"
#include "encoder.h"
#include "grayscale.h"
#include "motor.h"
#include "fan_esc.h"
#include "line_pd.h"
#include "wheel_pi.h"

static unsigned char phase, frame, running, start_frames;
static unsigned int left_pwm, right_pwm;
static WheelPI left_pi, right_pi;

#if CAR_UART_REPORT
static unsigned char report_frames;
static unsigned long left_counts, right_counts;
unsigned int car_report_left, car_report_right; /* 单位 mm/s，串口转换成 m/s。 */
unsigned char car_report_ready;
#endif

void Car_Init(void)
{
    Motor_Init();
    FanEsc_Init();
    Encoder_Init();
    (void)Grayscale_Init();
}

/* 每圈 10000 脉冲、轮径 26 mm，10 ms 内每个计数约等于 0.817 mm/s。 */
static int WheelSpeed(const EncoderSample *sample, unsigned char forward)
{
    unsigned int speed = (unsigned int)((sample->pulses * 817UL + 500UL) / 1000UL);

    if (speed > 6000U) speed = 6000U;
    return sample->direction == forward ? (int)speed : -(int)speed;
}

/* 每 10 ms 调用。等待时车轮停转，灰度和编码器继续采样。 */
static unsigned char ReadyToDrive(void)
{
    /* 以灰度帧为单位，首个有效帧从 0 开始。发车后计数饱和。 */
    static unsigned int elapsed, lost;

    if (frame == 0xFFU || lost >= CAR_FAN_HOLD_MS / 10U) {
        FanEsc_SetPulse(CAR_FAN_IDLE_US);
        elapsed = 0U;
        lost = 0U;
        if (frame == 0xFFU) return 0U;
    }

    if (!frame) {
        /* 开风扇前必须连续见线。开风扇后，丢线只暂停车轮。 */
        if (elapsed <= CAR_FAN_DELAY_MS / 10U) {
            elapsed = 0U;
            return 0U;
        }
        ++lost;
    } else {
        lost = 0U;
    }

    if (elapsed == CAR_FAN_DELAY_MS / 10U) {
        FanEsc_SetPulse(CAR_FAN_PULSE_US(CAR_FAN_START_PCT));
    }
    if (elapsed < CAR_FAN_DELAY_MS / 10U + CAR_FAN_SPINUP_MS / 10U) {
        ++elapsed;
        return 0U;
    }
    /* 预转结束后降到运行油门。短暂全白停轮时也维持此油门。 */
    FanEsc_SetPulse(CAR_FAN_PULSE_US(CAR_FAN_RUN_PCT));
    return frame;
}

static void UpdateWheels(void)
{
    EncoderSample left, right;
    int correction;
    int left_target = CAR_BASE_SPEED;
    int right_target = CAR_BASE_SPEED;


    Encoder_Read(&left, &right);
#if CAR_UART_REPORT
    left_counts += left.pulses;
    right_counts += right.pulses;
    if (++report_frames == 50U) {
        /* 50 个 10 ms 窗口累加后换算，得到最近半秒的平均轮速。 */
        car_report_left = (unsigned int)((left_counts * 817UL + 25000UL) / 50000UL);
        car_report_right = (unsigned int)((right_counts * 817UL + 25000UL) / 50000UL);
        report_frames = 0;
        left_counts = right_counts = 0;
        car_report_ready = 1U;
    }

#endif

    if (!ReadyToDrive()) {
        Motor_Stop();
        running = 0U;
        return;
    }
    if (!running) start_frames = CAR_START_FRAMES;
    /* 黑线偏右时减右轮，偏左时减左轮。重新见黑时跳过微分项。 */
    correction = LinePD_Update(frame, running);
    if (correction > CAR_BASE_SPEED) correction = CAR_BASE_SPEED;
    if (correction < -CAR_BASE_SPEED) correction = -CAR_BASE_SPEED;
    if (correction > 0) right_target -= correction;
    if (correction < 0) left_target += correction;

    /* 起转时两轮保持固定 PWM，之后各轮独立判断自己的 DIR 和计数。 */
    if (start_frames || left.stable || !left.pulses) {
        left_pwm = WheelPI_Update(&left_pi, left_target - WheelSpeed(&left, CAR_LEFT_FORWARD_DIR),
                                  CAR_LEFT_START_PWM, start_frames != 0U);
    }
    if (start_frames || right.stable || !right.pulses) {
        right_pwm = WheelPI_Update(&right_pi, right_target - WheelSpeed(&right, CAR_RIGHT_FORWARD_DIR),
                                   CAR_RIGHT_START_PWM, start_frames != 0U);
    }
    Motor_Apply(CAR_DUTY_TICKS(left_pwm), CAR_DUTY_TICKS(right_pwm));
    if (start_frames) --start_frames;
    running = 1;
}

void Car_Tick(void)
{
    /* 前八拍各读一路，第十拍用整帧灰度更新双轮速度环。 */
    if (phase < 8U) {
        frame >>= 1;
        if (Grayscale_ReadChannel(phase)) frame |= 0x80U;
    }
    if (++phase == 10U) {
        phase = 0;
        UpdateWheels();
    }
}
