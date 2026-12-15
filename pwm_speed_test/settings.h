#include <STC32G.H>
#define SYSCLK_HZ 35000000UL
#define CAR_PWM_TICKS (SYSCLK_HZ / 20000UL) /* 保持 20 kHz 硬件 PWM。 */
#define PWM_FULL_SCALE 1000U               /* 串口占空比满量程，500 即 50%。 */
#define WHEEL_INPUT_MASK 0x0FU
#define WHEEL_PWM_ENABLE_MASK 5U
#define DEFAULT_LEFT 650U
#define DEFAULT_RIGHT 500U
#define SAMPLE_MS 500U
#define SAMPLE_COUNT 8U                    /* 每次运行 4 秒后自动停车。 */
#define AVERAGE_COUNT 4U                    /* 后 4 个窗口用于计算平均轮速。 */
