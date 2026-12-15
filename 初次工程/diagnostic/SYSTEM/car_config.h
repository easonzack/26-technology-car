#ifndef CAR_CONFIG_H
#define CAR_CONFIG_H

/* 台架配置：核对接线、时钟、电平与换路时序后，才允许初始化端口。 */
#define CAR_BOARD_CONFIRMED       1 /* 初始化灰度、编码器和 AT8236。 */
#define CAR_MOTION_ENABLED        1 /* 循迹首跑已启用。上电即执行，0 可关闭驱动。 */
#define CAR_SYSCLK_HZ             35000000UL
#define CAR_PWM_HZ                20000UL
#define CAR_TICK_HZ               1000UL
#define CAR_CONTROL_TICKS         10U /* 每 10 个 1 ms 节拍更新一次循迹与速度环。 */
#define CAR_CONTROL_DT_S          ((float)CAR_CONTROL_TICKS / (float)CAR_TICK_HZ)
#define CAR_PWM_TICKS             (CAR_SYSCLK_HZ / CAR_PWM_HZ)
#define CAR_TIMER2_RELOAD         (65536UL - CAR_SYSCLK_HZ / CAR_TICK_HZ)

/* 灰度从左至右为 CH0 到 CH7，白底为 0，黑线为 1。 */
#define CAR_GRAY_SETTLE_US        200UL /* 切换灰度通道后等待 200 微秒。 */
#define CAR_GRAY_LINE_LEVEL       1U
#define CAR_GRAY_ORDER_CONFIRMED  1
#define CAR_LEFT_DIR_FORWARD      1U /* 左轮向前滚动时编码器 DIR 为高。 */
#define CAR_RIGHT_DIR_FORWARD     0U /* 右轮向前滚动时编码器 DIR 为低。 */
/* AT8236 每侧 IN1 接 PWM，IN2 固定为低。 */
#define CAR_WHEEL_POLARITY_CONFIRMED 1 /* 采用 AT8236 试跑后对调左电机线的接法。 */
#define CAR_LEFT_COUNTS_PER_WHEEL 10000UL /* 输出轮一圈的计数；手转实测约 10000，按标称值换算。 */
#define CAR_RIGHT_COUNTS_PER_WHEEL 10000UL /* 输出轮一圈的计数；手转实测约 10000，按标称值换算。 */
#define CAR_LEFT_DIAMETER_M       0.026f /* 轮胎直径，单位米；2.6 cm = 0.026 m。 */
#define CAR_RIGHT_DIAMETER_M      0.026f /* 轮胎直径，单位米；2.6 cm = 0.026 m。 */
#define CAR_SENSOR_SPAN_M         0.080f
/* 首跑调参区：优先修改循迹 Kp 和直道目标轮速。 */
#define CAR_BASE_SPEED_MPS        0.30f /* 直道目标轮速，单位 m/s。 */
#define CAR_MAX_WHEEL_MPS         0.50f /* 单轮目标速度上限，单位 m/s。 */
#define CAR_MAX_DUTY              0.50f /* PWM 占空比上限，0.70f 表示最多 70%，实际值按台架测试选。 */
#define CAR_LEFT_PI               {0.25f, 0.60f, 1.20f} /* 左轮：前馈、速度 Kp、速度 Ki。 */
#define CAR_RIGHT_PI              {0.25f, 0.60f, 1.20f} /* 右轮：前馈、速度 Kp、速度 Ki。 */
#define CAR_TRACK_KP              3.0f /* 首跑初值。黑线偏 1 cm，单侧目标轮速修正 0.03 m/s。 */
#define CAR_TRACK_KD              0.0f /* 首跑关闭微分，只调上面的循迹 Kp。 */
#define CAR_TRACK_SIGN            +1 /* 黑线偏右时左轮加速。实车若越偏越远可改 -1。 */

#if CAR_SYSCLK_HZ % CAR_TICK_HZ || CAR_SYSCLK_HZ % CAR_PWM_HZ || \
    CAR_SYSCLK_HZ % 1000000UL || CAR_SYSCLK_HZ / CAR_TICK_HZ > 65535UL || \
    CAR_PWM_TICKS < 2 || CAR_PWM_TICKS > 65535UL || \
    CAR_CONTROL_TICKS < 8 || CAR_CONTROL_TICKS > 255
#error Unsupported timer configuration
#endif
#if CAR_GRAY_SETTLE_US > 200 || (CAR_BOARD_CONFIRMED && !CAR_GRAY_SETTLE_US)
#error Set measured grayscale settle time within the stage-one scan budget
#endif
#if CAR_MOTION_ENABLED && (!CAR_BOARD_CONFIRMED || !CAR_GRAY_ORDER_CONFIRMED || \
    CAR_GRAY_LINE_LEVEL > 1 || CAR_LEFT_DIR_FORWARD > 1 || CAR_RIGHT_DIR_FORWARD > 1 || \
    CAR_WHEEL_POLARITY_CONFIRMED != 1 || \
    !CAR_LEFT_COUNTS_PER_WHEEL || !CAR_RIGHT_COUNTS_PER_WHEEL || \
    (CAR_TRACK_SIGN != 1 && CAR_TRACK_SIGN != -1))
#error Verify board and encoder/sensor calibration before enabling motion
#endif


#endif
