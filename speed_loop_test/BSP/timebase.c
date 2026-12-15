#include "board.h"
#include "car_config.h"
#include "timebase.h"

static volatile unsigned char pending_ticks;

/* 中断只发布节拍，主循环按收到的节拍扫描灰度。 */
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

    /* T4 内部 1T 时钟，16 位自动重装。 */
    T4R = 0;
    T4_CT = 0;
    T4x12 = 1;
    TM4PS = 0;
    T4L = (unsigned char)CAR_TIMER4_RELOAD;
    T4H = (unsigned char)(CAR_TIMER4_RELOAD >> 8);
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

