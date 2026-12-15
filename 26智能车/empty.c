#include "ti_msp_dl_config.h"
#include "delay.h"
#include "grayscale.h"
#include <math.h>

// ====== 运动控制参数 ======
#define MAX_SPEED       0.25f
#define ACCEL           0.08f
#define PWM_PER_MPS     4000.0f
#define SPEED_KP        800.0f
#define SPEED_KI         80.0f
#define RIGHT_OFFSET     61

// ====== 循迹参数 ======
#define POSITION_COEFF  0.012f  // 位置→速度差系数（m/s per unit）
#define DEAD_ZONE       2.0f
#define ALPHA_STRAIGHT  0.5f
#define ALPHA_CURVE     0.78f
#define GRAYSCALE_PERIOD_MS   2U  // 与 empty.syscfg 的 TIMA1 周期一致
#define SPEED_PERIOD_MS       10U
#define STARTUP_STOP_IGNORE_MS 1000U
#define STOP_CONFIRM_FRAMES   5U

// ====== 物理参数 ======
#define M_PER_CNT       (0.2042f / 740.0f)

#define PHASE_ACCEL     0
#define PHASE_CRUISE    1

// ====== 模式 ======
#define MODE_IDLE       0
#define MODE_TRACK      1

// ====== 按钮 GPIO（高电平触发）=====
#define BTN_TRACK_PIN    BTN_TRACK_BTN_TRACK_PIN_PIN

// ====== 传感器权重 ======
static const int8_t sensor_weights[8] = {-20,-8,-5,-1,1,5,8,20};

// ====== 全局变量 ======
static volatile uint32_t g_enc_left = 0;
static volatile uint32_t g_enc_right = 0;

static float spd_int_left = 0, spd_int_right = 0;
static float spd_filt_left = 0, spd_filt_right = 0;
static int32_t pwm_left = 0, pwm_right = 0;

static volatile float g_target_speed = 0.0f;
static volatile float g_pos_m = 0.0f;
static volatile uint32_t g_total_cnt = 0;
static volatile uint32_t g_elapsed_ticks = 0;
static volatile uint8_t g_phase = PHASE_ACCEL;
static volatile uint8_t g_start_motion = 0;
static volatile uint8_t g_emg_stop = 0;
static volatile uint16_t g_emg_delay = 0;
static volatile uint8_t  g_emg_cnt = 0;
static volatile uint8_t g_mode = MODE_IDLE;

static uint16_t sensor_data[8];
static float filter_bin[8] = {0};
static uint8_t first_read = 1;
static float position = 0.0f;
static float error = 0.0f;
static float diff_filt = 0.0f;

// ====== 编码器中断 ======
void GROUP1_IRQHandler(void)
{
    switch (DL_Interrupt_getPendingGroup(DL_INTERRUPT_GROUP_1)) {
        case DL_INTERRUPT_GROUP1_IIDX_GPIOA: {
            switch (DL_GPIO_getPendingInterrupt(GPIOA)) {
                case DC_MOTOR_AA_IIDX:
                case DC_MOTOR_AB_IIDX:
                    g_enc_left++;
                    break;
                case DC_MOTOR_BA_IIDX:
                case DC_MOTOR_BB_IIDX:
                    g_enc_right++;
                    break;
                default:
                    break;
            }
            break;
        }
        default:
            break;
    }
}

// ====== 速度PI ======
static int32_t SpeedPI(float target_mps, float actual_mps,
                       float* integral, float kp, float ki)
{
    float err = target_mps - actual_mps;
    *integral += err;
    if (*integral > 3.0f) *integral = 3.0f;
    if (*integral < -3.0f) *integral = -3.0f;
    float ff = target_mps * PWM_PER_MPS;
    float output = ff + kp * err + ki * (*integral);
    if (output > 4000.0f) output = 4000.0f;
    if (output < 0.0f) output = 0.0f;
    return (int32_t)output;
}

// ====== 循迹模式速度规划：加速后无限巡航 ======
static float CalcSpeedTrack(float pos_m)
{
    float v = sqrtf(2.0f * ACCEL * pos_m);
    if (v < 0.05f) v = 0.05f;
    if (v > MAX_SPEED) {
        v = MAX_SPEED;
        g_phase = PHASE_CRUISE;
    } else {
        g_phase = PHASE_ACCEL;
    }
    return v;
}

// ====== 急停 ======
static void EmergencyStop(void)
{
    spd_int_left = 0;
    spd_int_right = 0;
    pwm_left = 0;
    pwm_right = 0;
    DL_Timer_setCaptureCompareValue(PWMA_INST, pwm_left,  GPIO_PWMA_C1_IDX);
    DL_Timer_setCaptureCompareValue(PWMA_INST, pwm_right, GPIO_PWMA_C0_IDX);
    DL_GPIO_setPins(DC_MOTOR_AIN1_PORT, DC_MOTOR_AIN1_PIN);
    DL_GPIO_setPins(DC_MOTOR_AIN2_PORT, DC_MOTOR_AIN2_PIN);
    DL_GPIO_setPins(DC_MOTOR_BIN1_PORT, DC_MOTOR_BIN1_PIN);
    DL_GPIO_setPins(DC_MOTOR_BIN2_PORT, DC_MOTOR_BIN2_PIN);
    g_start_motion = 0;
    g_emg_stop = 1;
}

static void ScanTrack(void)
{
    Grayscale_Sensor_Read_All(sensor_data);

    if (g_emg_delay > 0) {
        g_emg_delay--;
        return;
    }

    uint8_t count = 0;
    for (uint8_t i = 0; i < GRAYSCALE_SENSOR_CHANNELS; i++) {
        if (sensor_data[i]) count++;
    }
    if (count < 5U) {
        g_emg_cnt = 0;
    } else if (++g_emg_cnt >= STOP_CONFIRM_FRAMES) {
        EmergencyStop();
    }
}

// 灰度和横线停车每 2 ms 刷新，方向修正和速度 PI 每 10 ms 更新。
void TIMA1_IRQHandler(void)
{
    static uint8_t speed_ticks = 0;

    switch (DL_Timer_getPendingInterrupt(MOTOR_PID_TIMER_INST)) {
        case DL_TIMER_IIDX_LOAD: {
            if (g_start_motion && g_mode == MODE_TRACK) {
                ScanTrack();
            }

            if (++speed_ticks < SPEED_PERIOD_MS / GRAYSCALE_PERIOD_MS) {
                break;
            }
            speed_ticks = 0;

            // ── ① 编码器读取（所有模式共用）──
            uint32_t enc_l = g_enc_left;
            uint32_t enc_r = g_enc_right;
            g_enc_left = 0;
            g_enc_right = 0;

            g_total_cnt += enc_l;
            g_pos_m = (float)g_total_cnt * M_PER_CNT;

            if (g_start_motion) g_elapsed_ticks++;

            float raw_l = (float)enc_l * 0.025f;
            float raw_r = (float)enc_r * 0.025f;
            spd_filt_left  = spd_filt_left  * 0.7f + raw_l * 0.3f;
            spd_filt_right = spd_filt_right * 0.7f + raw_r * 0.3f;

            if (!g_start_motion) {
                pwm_left = 0;
                pwm_right = 0;
                DL_Timer_setCaptureCompareValue(PWMA_INST, pwm_left,  GPIO_PWMA_C1_IDX);
                DL_Timer_setCaptureCompareValue(PWMA_INST, pwm_right, GPIO_PWMA_C0_IDX);
                break;
            }

            // ── ② 模式分支 ──
            if (g_mode == MODE_TRACK) {
                // 动态滤波 + 重心法
                if (first_read) {
                    for (uint8_t i = 0; i < 8; i++)
                        filter_bin[i] = (float)sensor_data[i];
                    first_read = 0;
                } else {
                    float alpha = (fabs(error) < DEAD_ZONE) ? ALPHA_STRAIGHT : ALPHA_CURVE;
                    for (uint8_t i = 0; i < 8; i++)
                        filter_bin[i] = alpha * (float)sensor_data[i] + (1.0f - alpha) * filter_bin[i];
                }

                {
                    float sum_w = 0.0f;
                    float sum_v = 0.0f;
                    for (uint8_t i = 0; i < 8; i++) {
                        if (filter_bin[i] > 0.1f) {
                            sum_w += filter_bin[i];
                            sum_v += filter_bin[i] * sensor_weights[i];
                        }
                    }
                    position = (sum_w > 0.01f) ? (sum_v / sum_w) : -999.0f;
                }

                if (position > -99.0f) {
                    error = position;
                } else {
                    EmergencyStop();
                    break;
                }

                float target = CalcSpeedTrack(g_pos_m);
                g_target_speed = target;

                float diff_raw = 0.0f;
                if (fabs(error) > DEAD_ZONE) {
                    diff_raw = error * POSITION_COEFF;
                }
                diff_filt = diff_filt * 0.70f + diff_raw * 0.30f;
                float tgt_l = target + diff_filt;
                float tgt_r = target - diff_filt;
                if (tgt_l < 0.0f) tgt_l = 0.0f;
                if (tgt_r < 0.0f) tgt_r = 0.0f;

                pwm_left  = SpeedPI(tgt_l, spd_filt_left,  &spd_int_left,  SPEED_KP, SPEED_KI);
                pwm_right = SpeedPI(tgt_r, spd_filt_right, &spd_int_right, SPEED_KP, SPEED_KI) + RIGHT_OFFSET;
                if (pwm_right > 4000) pwm_right = 4000;

            }

            // 限幅
            if (pwm_left < 0) pwm_left = 0;
            if (pwm_right < 0) pwm_right = 0;
            if (pwm_left > 4000) pwm_left = 4000;
            if (pwm_right > 4000) pwm_right = 4000;

            DL_Timer_setCaptureCompareValue(PWMA_INST, pwm_left,  GPIO_PWMA_C1_IDX);
            DL_Timer_setCaptureCompareValue(PWMA_INST, pwm_right, GPIO_PWMA_C0_IDX);
            break;
        }
        default:
            break;
    }
}

// ====== 模式启动 ======
static void StartMode(uint8_t mode)
{
    g_total_cnt = 0;
    g_pos_m = 0.0f;
    g_elapsed_ticks = 0;
    g_phase = PHASE_ACCEL;
    g_emg_stop = 0;
    g_emg_cnt = 0;
    g_emg_delay = STARTUP_STOP_IGNORE_MS / GRAYSCALE_PERIOD_MS;
    first_read = 1;
    diff_filt = 0.0f;
    g_mode = mode;
    g_start_motion = 1;
}

// ====== 相位名称 ======
int main(void)
{
    SYSCFG_DL_init();

    // 电机方向（正转）
    DL_GPIO_setPins(DC_MOTOR_AIN1_PORT, DC_MOTOR_AIN1_PIN);
    DL_GPIO_clearPins(DC_MOTOR_AIN2_PORT, DC_MOTOR_AIN2_PIN);
    DL_GPIO_setPins(DC_MOTOR_BIN1_PORT, DC_MOTOR_BIN1_PIN);
    DL_GPIO_clearPins(DC_MOTOR_BIN2_PORT, DC_MOTOR_BIN2_PIN);

    // 初始 PWM = 0
    pwm_left = 0;
    pwm_right = 0;
    DL_Timer_setCaptureCompareValue(PWMA_INST, pwm_left, GPIO_PWMA_C1_IDX);
    DL_Timer_setCaptureCompareValue(PWMA_INST, pwm_right, GPIO_PWMA_C0_IDX);

    // 使能编码器中断
    NVIC_EnableIRQ(DC_MOTOR_INT_IRQN);

    // 启动 PWM 和定时器
    DL_Timer_startCounter(PWMA_INST);
    DL_Timer_startCounter(MOTOR_PID_TIMER_INST);
    NVIC_EnableIRQ(MOTOR_PID_TIMER_INST_INT_IRQN);

    g_mode = MODE_IDLE;
    g_start_motion = 0;

    uint8_t button_debounce = 0;
    while (1) {
        if (g_mode == MODE_IDLE && DL_GPIO_readPins(BTN_TRACK_PORT, BTN_TRACK_PIN)) {
            if (++button_debounce > 3) {
                StartMode(MODE_TRACK);
            }
        } else {
            button_debounce = 0;
        }
        delay_ms(50);
    }
}
