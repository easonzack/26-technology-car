#ifndef CAR_CONFIG_H
#define CAR_CONFIG_H

#define CAR_UART_REPORT 0          /* 落地时为 0，台架串口测速时改为 1。 */

/* 调车先看这几项。速度用 mm/s，PWM 用 0～1000。 */
#define CAR_BASE_SPEED 700          /* 黑线居中时左右轮目标速度，单位为 mm/s。 */
#define CAR_LINE_KP 80              /* 循迹比例增益，每一位置权重对应 50 mm/s。 */
#define CAR_LINE_KD 3               /* 循迹微分增益，首测先设为 0。 */
#define CAR_LINE_MAX_DIFF 900      /* 两轮目标速度差上限，单位 mm/s。 */
#define CAR_OUTER_PERCENT 15       /* 外轮加速占比 0～100，填 70 即外轮加 70%，内轮减 30%。 */
#define CAR_MIN_INNER_SPEED 100    /* 内轮最低目标 mm/s，达下限后剩余差速由外轮承担。 */

#if CAR_OUTER_PERCENT < 0 || CAR_OUTER_PERCENT > 100
#error Invalid outer wheel percentage
#endif
#if CAR_MIN_INNER_SPEED < 1 || CAR_MIN_INNER_SPEED > CAR_BASE_SPEED || CAR_LINE_MAX_DIFF < 0 || CAR_BASE_SPEED + CAR_LINE_MAX_DIFF > 6000
#error Invalid wheel speed range
#endif
#define CAR_LEFT_START_PWM 450U     /* 左轮从静止启动的试跑值。 */
#define CAR_RIGHT_START_PWM 450U     /* 右轮从静止启动的试跑值。 */
#define CAR_START_FRAMES 5U        /* 固定起转 PWM 持续 5 个 10 ms 周期，共 50 ms。 */
#define CAR_MAX_PWM 750U            /* 两轮共同的输出上限。 */
#define CAR_SPEED_KP 650L           /* 增量 PI 的比例项，650 代表 0.65。 */
#define CAR_SPEED_KI_STEP 12L       /* 每 10 ms 的积分系数，12 代表 0.012。 */
#define CAR_LEFT_FORWARD_DIR 1U    /* 前进时左编码器方向电平。 */
#define CAR_RIGHT_FORWARD_DIR 0U   /* 前进时右编码器方向电平。 */

/* 连续见线发车，运行中全白保持上次差速，满设定时间停车。单位 ms。 */
#define CAR_START_DELAY_MS 2000U
#define CAR_LOST_RESET_MS 1000U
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
