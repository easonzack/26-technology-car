#include <STC32G.H>
#define CAR_PWM_TICKS 1750UL /* 35 MHz / 20 kHz */
#define WHEEL_INPUT_MASK 0x0FU
#define WHEEL_PWM_ENABLE_MASK 5U
#define DEFAULT_MM 50000U    /* 行程，毫米 */
#define DEFAULT_SPEED 2000U  /* 巡航速度，毫米/秒 */
#define MAX_SPEED 2500U    /* 串口允许设定的最高速度，毫米/秒。 */
#define DEFAULT_ACCEL 1500U  /* 加减速度，毫米/秒² */
#define DUTY_LIMIT 700      /* 千分比上限；以下增益为未实测初值 */
#define FF_PERCENT 65       /* 前馈：目标速度乘此系数再除以 100 */
#define KP_PERCENT 60       /* 比例：速度误差乘此系数再除以 100 */
#define KI_PERCENT 120      /* 积分：每秒累加的系数，按 10 ms 离散 */
#define CHECK_DIRECTION 0 /* 观察实际转向时设 0；确认方向后设 1 恢复方向停机。 */
