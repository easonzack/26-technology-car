#include "board.h"
#include "car_config.h"
#include "grayscale.h"
#include "timebase.h"

unsigned char Grayscale_Init(void)
{
    /* 实测 CH0 到 CH7 依次从左到右，通道号直接作为位选地址。 */
    P1 &= (unsigned char)~GRAY_ADDR_MASK;
    P1M0 = (P1M0 & 0x0FU) | GRAY_ADDR_MASK;
    P1M1 = (P1M1 & 0x0FU) | 0x80U;
    return 1U;
}

unsigned char Grayscale_ReadChannel(unsigned char channel)
{
    /* 地址低三位送到位选引脚，稳定后读取这一路的原始电平。 */
    P1 = (P1 & 0x8FU) | (channel << GRAY_ADDR_SHIFT);
    Timebase_WaitUs((unsigned int)CAR_GRAY_SETTLE_US);
    return GRAY_OUT ? 1U : 0U;
}
