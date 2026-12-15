#ifndef CAR_BOARD_H
#define CAR_BOARD_H

#include <STC32G.H>

/* 候选引脚集中在此处。P3.0/P3.1 预留 UART1，保留下载通道。 */
/* AT8236：P2.0/P2.2 是 PWMA 硬件输出，IN2 固定为低。 */
#define WHEEL_INPUT_MASK 0x0FU
#define WHEEL_PWM_ENABLE_MASK 0x05U

sbit LEFT_DIR_PIN = P3^2;
sbit RIGHT_DIR_PIN = P3^3;
sbit GRAY_OUT = P1^7;

#define GRAY_ADDR_MASK 0x70U
#define GRAY_ADDR_SHIFT 4U

#endif
