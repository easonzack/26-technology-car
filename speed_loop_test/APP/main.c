#include "board.h"
#include "car_app.h"
#include "timebase.h"

extern unsigned int car_report_target, car_report_left, car_report_right;
extern unsigned char car_report_ready;
extern unsigned int car_report_left_pwm, car_report_right_pwm;

static unsigned char tx[40];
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

/* PWM 为 0～700，分别写入百位、十位和个位。 */
static void FormatPwm(unsigned char index, unsigned int pwm)
{
    tx[index] = '0' + pwm / 100U;
    tx[index + 1U] = '0' + pwm / 10U % 10U;
    tx[index + 2U] = '0' + pwm % 10U;
}

static void Report(void)
{
    /* T 是目标速度，L/R 是最近 100 ms 的左右轮速，均以 m/s 显示。 */
    tx[0]='T'; tx[1]='=';
    FormatSpeed(2U, car_report_target);
    tx[7]=' '; tx[8]='L'; tx[9]='=';
    FormatSpeed(10U, car_report_left);
    tx[15]=' '; tx[16]='R'; tx[17]='=';
    FormatSpeed(18U, car_report_right);
    tx[23]=' '; tx[24]='m'; tx[25]='/'; tx[26]='s';
    tx[27]=' '; tx[28]='P'; tx[29]='=';
    FormatPwm(30U, car_report_left_pwm);
    tx[33]='/';
    FormatPwm(34U, car_report_right_pwm);
    tx[37]='\r'; tx[38]='\n';
    tx_index = 0;
    tx_length = 39U;
}

void main(void)
{
    Timebase_Init();
    Car_Init();
    /* 原下载串口 UART1，35 MHz 下使用 T2 产生 115200。 */
    P_SW1 &= 0x3FU;
    P3 |= 0x02U;
    P3M1 &= 0xFDU;
    P3M0 |= 0x02U;
    SCON = 0x50U;
    T2x12 = 1;
    T2L = 0xB4U;
    T2H = 0xFFU;
    S1BRT = 1;
    T2R = 1;
    TI = 1;
    (void)Timebase_TakeTick();

    for (;;) {
        if (RI) {
            RI = 0;
            Car_Command(SBUF);
        }
        if (Timebase_TakeTick() != 0U) Car_Tick();
        if (car_report_ready && tx_index == tx_length) {
            car_report_ready = 0U;
            Report();
        }
        if (TI && tx_index < tx_length) {
            TI = 0;
            SBUF = tx[tx_index++];
        }
    }
}
