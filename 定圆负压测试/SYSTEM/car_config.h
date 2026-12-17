#ifndef CAR_CONFIG_H
#define CAR_CONFIG_H

/* 车速 mm/s，距离 mm。按外轮占比分配差速。 */
#define CAR_BASE_SPEED 800          /* 直线目标及转弯分配基准。 */
#define CAR_STRAIGHT_MM 1000UL
#define CAR_ACCEL_STEP 5             /* 每 10 ms 增加 5 mm/s，即 0.5 m/s²。 */
#define CAR_CIRCLE_DIFF 800          /* 左右轮目标差，单位 mm/s。 */
#define CAR_CIRCLE_LAPS 3
#define CAR_TURN_LEFT 1              /* 1 左转，0 右转。 */
#define CAR_TRACK_MM 120UL
#define CAR_MIN_INNER_SPEED 100
#define CAR_OUTER_PERCENT 50        /* 50 平分，15 为外轮加 15%、内轮减 85%。 */
#define CAR_MAX_SPEED 1500          /* 单轮目标速度上限，单位 mm/s。 */

/* 用同样的等待时间对照开关负压。关闭档持续输出最低油门。 */
#define CAR_FAN_ENABLE 0
#define CAR_START_DELAY_MS 2000U
#define CAR_FAN_SPINUP_MS 1000U
#define CAR_FAN_IDLE_US 1100UL
#define CAR_FAN_FULL_US 1940UL
#define CAR_FAN_START_PCT 35UL
#define CAR_FAN_RUN_PCT 20UL
#define CAR_FAN_PULSE(pct) (CAR_FAN_IDLE_US + (CAR_FAN_FULL_US - CAR_FAN_IDLE_US) * (pct) / 100UL)
#define CAR_STRAIGHT_TIMEOUT_MS 6000U

/* 轮速 PI、起步、PWM 和编码器方向继承原版循迹。 */
#define CAR_LEFT_START_PWM 450U     /* 左轮从静止启动的试跑值。 */
#define CAR_RIGHT_START_PWM 450U     /* 右轮从静止启动的试跑值。 */
#define CAR_START_FRAMES 5U        /* 固定起转 PWM 持续 5 个 10 ms 周期，共 50 ms。 */
#define CAR_MAX_PWM 750U            /* 两轮共同的输出上限。 */
#define CAR_SPEED_KP 650L           /* 增量 PI 的比例项，650 代表 0.65。 */
#define CAR_SPEED_KI_STEP 12L       /* 每 10 ms 的积分系数，12 代表 0.012。 */
#define CAR_LEFT_FORWARD_DIR 1U    /* 前进时左编码器方向电平。 */
#define CAR_RIGHT_FORWARD_DIR 0U   /* 前进时右编码器方向电平。 */
#define CAR_SYSCLK_HZ 35000000UL
#define CAR_PWM_HZ 20000UL
#define CAR_TICK_HZ 1000UL
#define CAR_PWM_TICKS (CAR_SYSCLK_HZ / CAR_PWM_HZ)
#define CAR_TIMER4_RELOAD (65536UL - CAR_SYSCLK_HZ / CAR_TICK_HZ)
#define CAR_DUTY_TICKS(pwm) ((unsigned int)(CAR_PWM_TICKS * (pwm) / 1000UL))

#if CAR_BASE_SPEED < 1 || CAR_BASE_SPEED > 3000 || CAR_ACCEL_STEP < 1 || CAR_CIRCLE_DIFF < 1 || CAR_CIRCLE_DIFF > CAR_MAX_SPEED - CAR_MIN_INNER_SPEED
#error Invalid circle wheel targets: check difference and wheel speed limits
#endif
#if CAR_OUTER_PERCENT < 0 || CAR_OUTER_PERCENT > 100 || CAR_MIN_INNER_SPEED < 1 || CAR_MIN_INNER_SPEED > CAR_BASE_SPEED || CAR_MAX_SPEED < CAR_BASE_SPEED || CAR_MAX_SPEED > 6000
#error Invalid outer share or wheel speed limits
#endif
#if CAR_TRACK_MM < 1 || CAR_TRACK_MM > 500 || CAR_CIRCLE_LAPS < 1 || CAR_CIRCLE_LAPS > 20 || CAR_STRAIGHT_MM < 1 || CAR_STRAIGHT_MM > 20000
#error Invalid circle distance or laps
#endif
#if CAR_FAN_ENABLE < 0 || CAR_FAN_ENABLE > 1 || CAR_TURN_LEFT < 0 || CAR_TURN_LEFT > 1 || CAR_FAN_START_PCT > 70 || CAR_FAN_RUN_PCT > 70
#error Invalid fan or turn settings
#endif
#endif