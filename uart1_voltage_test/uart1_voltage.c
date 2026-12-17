#include <STC32G.H>

void main(void)
{
    /* P3.7 先置高，再配置成推挽输出。 */
    P3 |= 0x80U;
    P3M1 &= 0x7FU;
    P3M0 |= 0x80U;

    /* UART1 切换到 P3.6 RX 和 P3.7 TX。 */
    P_SW1 = (P_SW1 & 0x3FU) | 0x40U;
    SCON = 0x40U;  /* 8 位 UART，仅测 TX，关闭接收。 */

    /* 35 MHz 时钟下，T2 产生约 115200 波特。 */
    T2R = 0;
    T2x12 = 1;
    T2L = 0xB4U;
    T2H = 0xFFU;
    S1BRT = 1;
    T2R = 1;

    /* 启动时发送一个 U，随后 TX 维持空闲高电平。 */
    SBUF = 'U';
    for (;;) {
    }
}
