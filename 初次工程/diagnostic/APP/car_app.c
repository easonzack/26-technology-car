#include "car_app.h"
#include "motor.h"
void Car_Init(void) { Motor_Init(); }
void Car_Tick(void) {}
void Car_Fault(void) { Motor_Stop(); }
