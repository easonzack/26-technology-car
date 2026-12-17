#ifndef CAR_MOTOR_H
#define CAR_MOTOR_H

void Motor_Init(void);
void Motor_Apply(unsigned int left_ticks, unsigned int right_ticks);
void Motor_Stop(void);

#endif
