#include "board.h"
#include "encoder.h"
#include "grayscale.h"
#include "car_app.h"
#include "timebase.h"

static void Send(unsigned char value)
{
    TI = 0;
    SBUF = value;
    while (!TI) {}
}

static unsigned char Hex(unsigned char value)
{
    return value < 10U ? value + '0' : value - 10U + 'A';
}

void main(void)
{
    EncoderSample left, right;
    unsigned char ticks, phase = 0, frame = 0, raw = 0;
    unsigned char bad_dir = 0, last_bad_dir = 0, late = 0, gray_ok;

    Timebase_Init();
    Car_Init(); /* 电机初始化为关闭，诊断期间仅采集输入。 */
    Encoder_Init();
    gray_ok = Grayscale_Init();
    P_SW1 &= 0x3FU;
    P3M1 = (P3M1 | 1U) & 0xFDU;
    P3M0 = (P3M0 | 2U) & 0xFEU;
    SCON = 0x50U;
    T2x12 = 1;
    T2H = 0xFFU;
    T2L = 0xB4U;
    S1BRT = 1;
    T2R = 1;
    (void)Timebase_TakeTick();

    for (;;) {
        ticks = Timebase_TakeTick();
        if (ticks > 1U) late = 1U;
        if (ticks && gray_ok) {
            Encoder_Read(&left, &right);
            if (!left.stable || !right.stable) bad_dir = 1U;
            if (phase < 8U) {
                frame >>= 1;
                if (Grayscale_ReadChannel(phase)) frame |= 0x80U;
            }
            if (++phase == 10U) {
                phase = 0;
                raw = frame;
                last_bad_dir = bad_dir;
                bad_dir = 0;
            }
        }
        if (RI) {
            RI = 0;
            if (SBUF == '?') {
                /* 状态后紧跟两个十六进制字符，表示八路灰度位图。 */
                Send(!gray_ok ? 'G' : late ? 'T' : last_bad_dir ? 'E' : raw ? 'R' : 'L');
                Send(Hex(raw >> 4));
                Send(Hex(raw & 15U));
                Send('\r');
                Send('\n');
                late = 0;
            }
        }
    }
}
