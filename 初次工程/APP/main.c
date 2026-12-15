#include "car_config.h"
#if CAR_UART_REPORT
#include "board.h"
#endif
#include "car_app.h"
#include "timebase.h"

#if CAR_UART_REPORT
extern unsigned int car_report_left, car_report_right;
extern unsigned char car_report_ready;

static unsigned char tx[24];
static unsigned char tx_index, tx_length;

static void FormatSpeed(unsigned char index, unsigned int mm_s)
{
    if (mm_s > 9999U) mm_s = 9999U;
    tx[index] = '0' + mm_s / 1000U;
    tx[index + 1U] = '.';
    tx[index + 2U] = '0' + mm_s / 100U % 10U;
    tx[index + 3U] = '0' + mm_s / 10U % 10U;
    tx[index + 4U] = '0' + mm_s % 10U;
}

static void Report(void)
{
    /* 准备一行 V L=0.000 R=0.000 m/s，串口后台逐字发送。 */
    tx[0]='V'; tx[1]=' '; tx[2]='L'; tx[3]='=';
    FormatSpeed(4U, car_report_left);
    tx[9]=' '; tx[10]='R'; tx[11]='=';
    FormatSpeed(12U, car_report_right);
    tx[17]=' '; tx[18]='m'; tx[19]='/'; tx[20]='s';
    tx[21]='\r'; tx[22]='\n';
    tx_index = 0;
    tx_length = 23U;
}

#endif

void main(void)
{
    Timebase_Init();
    Car_Init();
#if CAR_UART_REPORT
    /* 原下载串口 UART1，35 MHz 下使用 T2 产生 115200。 */
    P_SW1 &= 0x3FU;
    P3 |= 0x02U;
    P3M1 &= 0xFDU;
    P3M0 |= 0x02U;
    SCON = 0x40U;
    T2x12 = 1;
    T2L = 0xB4U;
    T2H = 0xFFU;
    S1BRT = 1;
    T2R = 1;
    TI = 1;
#endif
    (void)Timebase_TakeTick();

    for (;;) {
        if (Timebase_TakeTick() != 0U) Car_Tick();
#if CAR_UART_REPORT
        if (car_report_ready && tx_index == tx_length) {
            car_report_ready = 0U;
            Report();
        }
        if (TI && tx_index < tx_length) {
            TI = 0;
            SBUF = tx[tx_index++];
        }
#endif
    }
}
