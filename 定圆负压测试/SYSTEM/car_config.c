#include "car_config.h"

/* 编译配置默认关闭板级初始化和运动，各模块共享同一份只读开关。 */
const unsigned char code car_board_confirmed = CAR_BOARD_CONFIRMED;
const unsigned char code car_motion_enabled = CAR_MOTION_ENABLED;
