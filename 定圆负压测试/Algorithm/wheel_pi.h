#ifndef WHEEL_PI_H
#define WHEEL_PI_H

typedef struct {
    long output_scaled;
    int previous_error;
} WheelPI;

unsigned int WheelPI_Update(WheelPI *state, int error, unsigned int start_pwm,
                            unsigned char starting);

#endif
