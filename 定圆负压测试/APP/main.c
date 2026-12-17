#include "car_app.h"
#include "timebase.h"

void main(void)
{
    Timebase_Init();
    Car_Init();
    (void)Timebase_TakeTick();
    for (;;) {
        if (Timebase_TakeTick()) Car_Tick();
    }
}