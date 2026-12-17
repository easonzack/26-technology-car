#include "car_app.h"
#include "car_config.h"
#include "encoder.h"
#include "grayscale.h"
#include "motor.h"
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
    /* 每帧 10 ms。全黑立即复位，发车前需连续见线。 */
    static unsigned int elapsed, lost;
    if (frame == 0xFFU || !frame) {
        if (frame == 0xFFU || !running ||
            ++lost >= CAR_LOST_RESET_MS / 10U) {
            elapsed = lost = 0U;
            return 0U;
        }
        return 1U;
    }
    lost = 0U;
    if (elapsed < CAR_START_DELAY_MS / 10U) {
        ++elapsed;
        return 0U;
    }
    return 1U;
}

static void UpdateWheels(void)
{
    EncoderSample left, right;
    static int correction; /* 短暂全白沿用上一帧差速，轮速闭环继续更新。 */
    int diff, inner, outer;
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
    /* 正值右转，负值左转。按比例分配两轮目标速度差。 */
    if (frame) correction = LinePD_Update(frame, running);
    diff = correction < 0 ? -correction : correction;
    /* 用长整型避免乘法溢出，四舍五入到 mm/s。 */
    inner = CAR_BASE_SPEED - (int)(((long)diff * (100 - CAR_OUTER_PERCENT) + 50L) / 100L);
    if (inner < CAR_MIN_INNER_SPEED) inner = CAR_MIN_INNER_SPEED;
    outer = inner + diff;
    left_target = correction < 0 ? inner : outer;
    right_target = correction > 0 ? inner : outer;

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
