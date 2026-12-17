#include <STC32G.H>

void main(void)
{
    unsigned char received_byte;

    /* P3.6 配置为高阻 RX，P3.7 先置高再配置为推挽 TX。 */
    P3 |= 0x80U;
    P3M1 = (P3M1 & 0x7FU) | 0x40U;
    P3M0 = (P3M0 & 0xBFU) | 0x80U;

    /* UART1 切换到 P3.6/P3.7，启用 8 位 UART 接收。 */
    P_SW1 = (P_SW1 & 0x3FU) | 0x40U;
    SCON = 0x50U;

    /* T2 使用 35 MHz 系统时钟。重装值 65536 - 76，对应约 115200 波特。 */
    T2R = 0;
    T2x12 = 1;
    T2L = 0xB4U;
    T2H = 0xFFU;
    S1BRT = 1;
    T2R = 1;

    for (;;) {
        /* 收满一个字节后读出并清标志，原样发回。 */
        if (RI) {
            received_byte = SBUF;
            RI = 0;
            TI = 0;
            SBUF = received_byte;
            while (!TI) {
            }
        }
    }
}
