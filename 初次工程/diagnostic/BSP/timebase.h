#ifndef CAR_TIMEBASE_H
#define CAR_TIMEBASE_H

void Timebase_Init(void);
unsigned char Timebase_TakeTick(void);
void Timebase_WaitUs(unsigned int duration_us);

#endif
