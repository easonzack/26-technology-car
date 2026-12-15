#ifndef CAR_ALGORITHM_H
#define CAR_ALGORITHM_H

typedef struct {
    float feedforward;
    float kp;
    float ki;
} SpeedGains;

typedef struct {
    float integral;
} SpeedPI;

typedef struct {
    float last_error;
    unsigned char valid;
} TrackPD;

float Algo_Clamp(float value, float lower, float upper);
float Algo_WheelSpeed(long pulses, unsigned long counts_per_turn,
                      float diameter_m, float elapsed_s);
unsigned char Algo_GrayError(unsigned char frame, float span_m, float *error_m);
float Algo_SpeedPI(SpeedPI *state, const SpeedGains *gains, float target,
                   float actual, float dt_s, float max_duty);
float Algo_TrackPD(TrackPD *state, float error_m, float kp, float kd,
                   float dt_s, float limit_mps);

#endif
