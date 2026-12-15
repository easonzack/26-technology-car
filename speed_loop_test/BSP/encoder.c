#include "board.h"
#include "encoder.h"

static unsigned int last_left;
static unsigned int last_right;
static unsigned char last_directions;

void Encoder_Init(void)
{
    /* P3.4=T0、P3.5=T1，P3.2/P3.3 为独立 DIR 输入。 */
    P3M0 &= 0xC3U;
    P3M1 |= 0x3CU;
    TR0 = 0;
    TR1 = 0;
    ET0 = 0;
    ET1 = 0;
    TM0PS = 0;
    TM1PS = 0;
    TMOD = 0x55U;
    TH0 = 0;
    TL0 = 0;
    TH1 = 0;
    TL1 = 0;
    last_left = 0;
    last_right = 0;
    last_directions = P3 & 0x0CU;
    TR0 = 1;
    TR1 = 1;
}

static unsigned int ReadLeft(void)
{
    unsigned char high;
    unsigned char low;

    do {
        high = TH0;
        low = TL0;
    } while (high != TH0);
    return ((unsigned int)high << 8) | low;
}

static unsigned int ReadRight(void)
{
    unsigned char high;
    unsigned char low;

    do {
        high = TH1;
        low = TL1;
    } while (high != TH1);
    return ((unsigned int)high << 8) | low;
}

void Encoder_Read(EncoderSample *left, EncoderSample *right)
{
    unsigned char before = P3 & 0x0CU;
    unsigned int now_left = ReadLeft();
    unsigned int now_right = ReadRight();
    unsigned char after = P3 & 0x0CU;
    unsigned char changed = (before ^ after) | (last_directions ^ before);

    /* 计数器持续运行，16 位差值自然处理回绕。DIR 跳变的窗口作废。 */
    left->pulses = (unsigned int)(now_left - last_left);
    right->pulses = (unsigned int)(now_right - last_right);
    left->direction = (after & 0x04U) != 0U;
    right->direction = (after & 0x08U) != 0U;
    left->stable = (changed & 0x04U) == 0U;
    right->stable = (changed & 0x08U) == 0U;
    last_left = now_left;
    last_right = now_right;
    last_directions = after;
}
