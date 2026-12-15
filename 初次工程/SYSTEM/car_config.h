#ifndef CAR_CONFIG_H
#define CAR_CONFIG_H

#define CAR_UART_REPORT 0          /* 落地时为 0，台架串口测速时改为 1。 */

/* 调车先看这几项。速度用 mm/s，PWM 用 0～1000。 */
#define CAR_BASE_SPEED 400          /* 黑线居中时左右轮目标速度，单位为 mm/s。 */
#define CAR_LINE_KP 50              /* 循迹比例增益，每一位置权重对应 50 mm/s。 */
#define CAR_LINE_KD 0               /* 循迹微分增益，首测先设为 0。 */
#define CAR_LINE_MAX_DIFF 350      /* 差速上限，单位为 mm/s，实际减量还受基准速度限制。 */
#define CAR_LEFT_START_PWM 450U     /* 左轮从静止启动的试跑值。 */
#define CAR_RIGHT_START_PWM 450U     /* 右轮从静止启动的试跑值。 */
#define CAR_START_FRAMES 5U        /* 固定起转 PWM 持续 5 个 10 ms 周期，共 50 ms。 */
#define CAR_MAX_PWM 750U            /* 两轮共同的输出上限。 */
#define CAR_SPEED_KP 650L           /* 增量 PI 的比例项，650 代表 0.65。 */
#define CAR_SPEED_KI_STEP 12L       /* 每 10 ms 的积分系数，12 代表 0.012。 */
#define CAR_LEFT_FORWARD_DIR 1U    /* 前进时左编码器方向电平。 */
#define CAR_RIGHT_FORWARD_DIR 0U   /* 前进时右编码器方向电平。 */

/* 风扇时间单位为毫秒，填写 10 至 65530 的 10 的倍数。 */
#define CAR_FAN_DELAY_MS 2000U      /* 连续见线到风扇起转。 */
#define CAR_FAN_SPINUP_MS 2000U     /* 起转到切换运行油门并允许发车。 */
#define CAR_FAN_HOLD_MS 1000U       /* 全白后风扇保留时间，车轮立即停。 */
#define CAR_FAN_START_PCT 35UL      /* 预转油门，单位为百分比。 */
#define CAR_FAN_RUN_PCT 15UL        /* 预转结束后用于循迹和短时丢线保持。 */
#define CAR_FAN_IDLE_US 1100UL      /* 电调最低油门脉宽。 */
#define CAR_FAN_FULL_US 1940UL      /* 电调满油门脉宽，仅用于换算。 */

#if CAR_FAN_DELAY_MS < 10 || CAR_FAN_DELAY_MS > 65530UL || CAR_FAN_DELAY_MS % 10
#error CAR_FAN_DELAY_MS must be 10 to 65530 ms in steps of 10
#endif
#if CAR_FAN_SPINUP_MS < 10 || CAR_FAN_SPINUP_MS > 65530UL || CAR_FAN_SPINUP_MS % 10 || \
    CAR_FAN_HOLD_MS < 10 || CAR_FAN_HOLD_MS > 65530UL || CAR_FAN_HOLD_MS % 10
#error Invalid fan spinup or hold time
#endif

#if CAR_FAN_START_PCT > 70 || CAR_FAN_RUN_PCT > 70 || CAR_FAN_IDLE_US < 1100 || CAR_FAN_FULL_US > 1940 || CAR_FAN_IDLE_US >= CAR_FAN_FULL_US
#error Invalid fan throttle settings
#endif

/* 编译时按电调端点换算脉宽。 */
#define CAR_FAN_PULSE_US(pct) (CAR_FAN_IDLE_US + (CAR_FAN_FULL_US - CAR_FAN_IDLE_US) * (pct) / 100UL)

#define CAR_SYSCLK_HZ 35000000UL
#define CAR_PWM_HZ 20000UL
#define CAR_TICK_HZ 1000UL
#define CAR_GRAY_SETTLE_US 200U
#define CAR_PWM_TICKS (CAR_SYSCLK_HZ / CAR_PWM_HZ)
#define CAR_TIMER4_RELOAD (65536UL - CAR_SYSCLK_HZ / CAR_TICK_HZ)
#define CAR_DUTY_TICKS(pwm) ((unsigned int)(CAR_PWM_TICKS * (pwm) / 1000UL))

#if CAR_LINE_KP < 0 || CAR_LINE_KP > 200 || CAR_LINE_KD < 0 || CAR_LINE_KD > 100
#error Invalid line PD gains
#endif

#if CAR_MAX_PWM > 1000U || CAR_LEFT_START_PWM > CAR_MAX_PWM || CAR_RIGHT_START_PWM > CAR_MAX_PWM
#error Invalid PWM settings
#endif

#endif
