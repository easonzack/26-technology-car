#ifndef CAR_CONFIG_H
#define CAR_CONFIG_H

#define CAR_UART_REPORT 0          /* 落地时为 0，台架串口测速时改为 1。 */

/* 调车先看这几项。速度用 mm/s，PWM 用 0～1000。 */
#define CAR_BASE_SPEED 500          /* 黑线居中时左右轮目标速度，单位为 mm/s。 */
#define CAR_LINE_KP 80              /* 循迹比例增益，每一位置权重对应 100 mm/s。 */
#define CAR_LINE_KD 0               /* 循迹微分增益，首测先设为 0。 */
#define CAR_LINE_MAX_DIFF 700      /* 正常循迹的最大左右轮速差，单位 mm/s。 */
#define CAR_MIN_INNER_SPEED 200    /* 内轮的最低目标速度，单位 mm/s。 */
#define CAR_WHITE_CONFIRM_FRAMES 3U /* 连续全白第 3 帧才找线。 */
#define CAR_TARGET_STEP 100         /* 每轮每 10 ms 最多增减的目标速度，单位 mm/s。 */
#define CAR_LEFT_START_PWM 500U     /* 左轮从静止启动的试跑值。 */
#define CAR_RIGHT_START_PWM 500U     /* 右轮从静止启动的试跑值。 */
#define CAR_START_FRAMES 5U        /* 固定起转 PWM 持续 5 个 10 ms 周期，共 50 ms。 */
#define CAR_MAX_PWM 750U            /* 两轮共同的输出上限。 */
#define CAR_SPEED_KP 600L           /* 增量 PI 的比例项，600 代表 0.60。 */
#define CAR_SPEED_KI_STEP 12L       /* 每 10 ms 的积分系数，8 代表 0.008。 */
#define CAR_LEFT_FORWARD_DIR 1U    /* 前进时左编码器方向电平。 */
#define CAR_RIGHT_FORWARD_DIR 0U   /* 前进时右编码器方向电平。 */

/* 连续看到局部黑线后发车，单位为 ms，按 10 ms 步进。 */
#define CAR_START_DELAY_MS 2000U

#if CAR_START_DELAY_MS < 10U || CAR_START_DELAY_MS > 65530UL || CAR_START_DELAY_MS % 10U
#error CAR_START_DELAY_MS must be 10 to 65530 ms in steps of 10
#endif

/* 找线沿用正常循迹最大差速时的内轮目标，外轮再加一点。 */
#define CAR_SEARCH_OUTER_BOOST 50  /* mm/s */
#if CAR_BASE_SPEED - CAR_LINE_MAX_DIFF < CAR_MIN_INNER_SPEED
#define CAR_SEARCH_INNER_SPEED CAR_MIN_INNER_SPEED
#else
#define CAR_SEARCH_INNER_SPEED (CAR_BASE_SPEED - CAR_LINE_MAX_DIFF)
#endif
#define CAR_SEARCH_OUTER_SPEED (CAR_SEARCH_INNER_SPEED + CAR_LINE_MAX_DIFF + CAR_SEARCH_OUTER_BOOST)
#define CAR_SEARCH_TIMEOUT_MS 3000U

#if CAR_WHITE_CONFIRM_FRAMES < 1 || CAR_WHITE_CONFIRM_FRAMES > CAR_SEARCH_TIMEOUT_MS / 10U || CAR_TARGET_STEP < 1 || CAR_TARGET_STEP > 6000
#error Invalid white confirmation or speed step
#endif

#if CAR_MIN_INNER_SPEED < 1 || CAR_MIN_INNER_SPEED > CAR_BASE_SPEED || CAR_LINE_MAX_DIFF < 0
#error Invalid line wheel speeds
#endif

#if CAR_SEARCH_OUTER_BOOST < 1 || CAR_SEARCH_OUTER_SPEED > 6000
#error Invalid search wheel speeds
#endif

#if CAR_SEARCH_TIMEOUT_MS < 10U || CAR_SEARCH_TIMEOUT_MS > 65530UL || CAR_SEARCH_TIMEOUT_MS % 10U
#error CAR_SEARCH_TIMEOUT_MS must be 10 to 65530 ms in steps of 10
#endif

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
