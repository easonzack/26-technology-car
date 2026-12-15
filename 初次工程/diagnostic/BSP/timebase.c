#include "board.h"
#include "car_config.h"
#include "timebase.h"

static volatile unsigned char pending_ticks;

/* 中断只发布节拍。任务堆积后由主循环停机，不补跑历史控制帧。 */
void Timebase_OnTimer4(void) interrupt TMR4_VECTOR
{
    T4IF = 0;
    if (pending_ticks < 2U) {
        ++pending_ticks;
    }
}

void Timebase_Init(void)
{
    EA = 0;
    EAXFR = 1;
    pending_ticks = 0;

    /* T3 自由运行，16 位回绕用于微秒等待。 */
    T4T3M &= 0xF0U;
    TM3PS = 0;
    T3H = 0;
    T3L = 0;
    T4T3M |= 0x0AU;

    /* T4 内部 1T 时钟，16 位自动重装。 */
    T4R = 0;
    T4_CT = 0;
    T4x12 = 1;
    TM4PS = 0;
    T4L = (unsigned char)CAR_TIMER2_RELOAD;
    T4H = (unsigned char)(CAR_TIMER2_RELOAD >> 8);
    T4IF = 0;
    ET4 = 1;
    T4R = 1;
    EA = 1;
}

unsigned char Timebase_TakeTick(void)
{
    unsigned char ticks;

    EA = 0;
    ticks = pending_ticks;
    pending_ticks = 0;
    EA = 1;
    return ticks;
}

static unsigned int Timer3Read(void)
{
    unsigned char high;
    unsigned char low;

    do {
        high = T3H;
        low = T3L;
    } while (high != T3H);
    return ((unsigned int)high << 8) | low;
}

void Timebase_WaitUs(unsigned int duration_us)
{
    unsigned int start = Timer3Read();
    unsigned int cycles = duration_us * (unsigned int)(CAR_SYSCLK_HZ / 1000000UL);

    /* 无符号减法转换为 16 位，允许定时器跨越一次回绕。 */
    while ((unsigned int)(Timer3Read() - start) < cycles) {
    }
}
