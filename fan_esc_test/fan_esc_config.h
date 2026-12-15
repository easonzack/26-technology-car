#ifndef FAN_ESC_CONFIG_H
#define FAN_ESC_CONFIG_H

/* 台架参数：35 MHz，20 ms 一帧，每 5 帧调整 6 µs。 */
#define FAN_SYSCLK_HZ       35000000UL
#define FAN_BAUD            115200UL
#define FAN_FRAME_US        20000UL
#define FAN_IDLE_US         1100U
#define FAN_FULL_US         1940UL
#define FAN_CAP_PERCENT     70UL
#define FAN_PEAK_US         (FAN_IDLE_US + (FAN_FULL_US - FAN_IDLE_US) * FAN_CAP_PERCENT / 100UL)
#define FAN_STEP_US         6U
#define FAN_STEP_FRAMES     5U
#define FAN_START_FRAMES    150U
#define FAN_ARM_FRAMES      250U

#if FAN_IDLE_US < 1100 || FAN_FULL_US > 1940 || FAN_CAP_PERCENT > 70 || FAN_PEAK_US <= FAN_IDLE_US || \
    FAN_STEP_US == 0 || FAN_STEP_FRAMES == 0 || FAN_STEP_FRAMES > 255
#error Test pulse parameters outside the bench envelope
#endif

#endif
