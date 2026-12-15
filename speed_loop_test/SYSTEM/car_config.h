#ifndef CAR_CONFIG_H
#define CAR_CONFIG_H

/* 调车先看这几项。速度用 mm/s，PWM 用 0～1000。 */
#define CAR_BASE_SPEED 3000          /* 低档时左右轮目标速度，300 即 0.30 m/s。 */
#define CAR_STEP_SPEED 4200 /* 高档目标速度，550 即 0.55 m/s。 */
#define CAR_LEFT_START_PWM 600U     /* 左轮从静止启动的试跑值。 */
#define CAR_RIGHT_START_PWM 600U    /* 右轮从静止启动的试跑值。 */
#define CAR_START_FRAMES 10U        /* 起转阶段保持 5 个 10 ms 周期，共 50 ms。 */
#define CAR_REPORT_FRAMES 20U       /* 每帧 10 ms，累计 10 帧统计并发送一次平均轮速。 */
#define CAR_MAX_PWM 950U            /* 两轮共同的输出上限。 */
#define CAR_SPEED_KP 600L           /* 增量 PI 的比例项，600 代表 0.60。 */
#define CAR_SPEED_KI_STEP 12L       /* 每 10 ms 的积分系数，12 代表 0.012。 */
#define CAR_LEFT_FORWARD_DIR 1U    /* 前进时左编码器方向电平。 */
#define CAR_RIGHT_FORWARD_DIR 0U   /* 前进时右编码器方向电平。 */

#define CAR_SYSCLK_HZ 35000000UL
#define CAR_PWM_HZ 20000UL
#define CAR_TICK_HZ 1000UL
#define CAR_GRAY_SETTLE_US 200U
#define CAR_PWM_TICKS (CAR_SYSCLK_HZ / CAR_PWM_HZ)
#define CAR_TIMER4_RELOAD (65536UL - CAR_SYSCLK_HZ / CAR_TICK_HZ)
#define CAR_DUTY_TICKS(pwm) ((unsigned int)(CAR_PWM_TICKS * (pwm) / 1000UL))

#if CAR_MAX_PWM > 1000U || CAR_LEFT_START_PWM > CAR_MAX_PWM || CAR_RIGHT_START_PWM > CAR_MAX_PWM
#error Invalid PWM settings
#endif

#endif
