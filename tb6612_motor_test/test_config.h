#ifndef TB6612_TEST_CONFIG_H
#define TB6612_TEST_CONFIG_H

#define SYSCLK_HZ          35000000UL
#define PWM_HZ             20000UL
#define UART_BAUD          115200UL

/* 台架开环占空比。左右差速分别使用同一时长与差值。 */
#define BASE_DUTY_PCT      80UL
#define DIFF_DUTY_PCT      10UL
#define ACCEL_MS           2000U
#define TURN_MS            1300U
#define TURN_BLEND_MS      300U
#define DECEL_MS           2000U
#define PROFILE_STEP_MS    10U
#define REST_MS            1500U

/* 1 表示 IN1 高、IN2 低。先架空确认两轮实际前进方向。 */
#define LEFT_IN1_FORWARD   1U
#define RIGHT_IN1_FORWARD  1U

#if BASE_DUTY_PCT == 0 || DIFF_DUTY_PCT == 0 || DIFF_DUTY_PCT >= BASE_DUTY_PCT || BASE_DUTY_PCT + DIFF_DUTY_PCT > 90UL
#error Keep both wheel duties within the bench envelope
#endif
#if !ACCEL_MS || !TURN_BLEND_MS || !DECEL_MS || !PROFILE_STEP_MS || TURN_MS < 2UL * TURN_BLEND_MS || 0UL + ACCEL_MS + 2UL * TURN_MS + DECEL_MS > 8000UL
#error Invalid or excessive bench profile duration
#endif
#if LEFT_IN1_FORWARD > 1U || RIGHT_IN1_FORWARD > 1U
#error Wheel direction must be 0 or 1
#endif

#endif
