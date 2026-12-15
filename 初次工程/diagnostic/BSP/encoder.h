#ifndef CAR_ENCODER_H
#define CAR_ENCODER_H

typedef struct {
    unsigned int pulses;
    unsigned char direction;
    unsigned char stable;
} EncoderSample;

void Encoder_Init(void);
void Encoder_Read(EncoderSample *left, EncoderSample *right);

#endif
