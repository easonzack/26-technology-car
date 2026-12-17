#include "car_app.h"
#include "car_config.h"
#include "encoder.h"
#include "grayscale.h"
#include "motor.h"
#include "line_pd.h"
#include "wheel_pi.h"

static unsigned char phase, frame, running, start_frames;
static unsigned int left_pwm, right_pwm;
static unsigned int line_frames, lost_frames;
static int left_ref, right_ref; /* 实际送给速度环的目标，单位 mm/s。 */
static signed char last_turn; /* 最近一次非零纠偏方向，左为 -1，右为 1。 */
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

/* 每 10 ms 判断一次。全白时沿上次纠偏的方向找线。 */
static unsigned char ReadyToDrive(void)
{
    if (frame && frame != 0xFFU) {
        lost_frames = 0U;
        if (line_frames < CAR_START_DELAY_MS / 10U) {
            ++line_frames;
            return 0U;
        }
        return 1U;
    }

    if (!frame && running && lost_frames < CAR_SEARCH_TIMEOUT_MS / 10U) {
        ++lost_frames;
        /* 短暂全白时保持上次目标，确认丢线后才要求有方向。 */
        if (lost_frames < CAR_WHITE_CONFIRM_FRAMES || last_turn) return 1U;
    }

    /* 全黑、起步前丢线、没有可用方向或找线超时，都清除发车资格。 */
    line_frames = 0U;
    lost_frames = 0U;
    last_turn = 0;
    return 0U;
}

/* 每轮独立限制目标变化，停车仍直接切断输出。 */
static int StepTarget(int current, int goal)
{
    int change = goal - current;
    if (change > CAR_TARGET_STEP) return current + CAR_TARGET_STEP;
    if (change < -CAR_TARGET_STEP) return current - CAR_TARGET_STEP;
    return goal;
}

static void UpdateWheels(void)
{
    EncoderSample left, right;
    int correction, diff, inner_target, outer_target;
    unsigned char was_searching = lost_frames != 0U;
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
    if (!running) {
        start_frames = CAR_START_FRAMES;
        left_ref = right_ref = CAR_BASE_SPEED;
    }
    if (lost_frames >= CAR_WHITE_CONFIRM_FRAMES) {
        /* 两轮都向前，内轮慢、外轮快。 */
        left_target = last_turn < 0 ? CAR_SEARCH_INNER_SPEED : CAR_SEARCH_OUTER_SPEED;
        right_target = last_turn > 0 ? CAR_SEARCH_INNER_SPEED : CAR_SEARCH_OUTER_SPEED;
    } else if (frame) {
        /* 找回黑线的首帧跳过微分项，轮速 PI 保留上次输出。 */
        correction = LinePD_Update(frame, running && !was_searching);
        if (correction) {
            last_turn = correction < 0 ? -1 : 1;
            diff = correction < 0 ? -correction : correction;

            /* 内轮先从基准速度减，达到下限后由外轮补足剩余差速。 */
            inner_target = CAR_BASE_SPEED - diff;
            if (inner_target < CAR_MIN_INNER_SPEED) inner_target = CAR_MIN_INNER_SPEED;
            outer_target = inner_target + diff;

            left_target = last_turn < 0 ? inner_target : outer_target;
            right_target = last_turn > 0 ? inner_target : outer_target;
        }
    }

    /* 全白确认期间冻结目标，速度环继续运行。找线和回线也限制变化。 */
    if (frame || lost_frames >= CAR_WHITE_CONFIRM_FRAMES) {
        left_ref = StepTarget(left_ref, left_target);
        right_ref = StepTarget(right_ref, right_target);
    }

    /* 起转时两轮保持固定 PWM，之后各轮独立判断自己的 DIR 和计数。 */
    if (start_frames || left.stable || !left.pulses) {
        left_pwm = WheelPI_Update(&left_pi, left_ref - WheelSpeed(&left, CAR_LEFT_FORWARD_DIR),
                                  CAR_LEFT_START_PWM, start_frames != 0U);
    }
    if (start_frames || right.stable || !right.pulses) {
        right_pwm = WheelPI_Update(&right_pi, right_ref - WheelSpeed(&right, CAR_RIGHT_FORWARD_DIR),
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
