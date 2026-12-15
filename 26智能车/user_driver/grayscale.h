#ifndef __GRAYSCALE_H
#define __GRAYSCALE_H

#include <stdint.h>

#define GRAYSCALE_SENSOR_CHANNELS 8

extern uint16_t g_sensor_data[GRAYSCALE_SENSOR_CHANNELS];

void Grayscale_Sensor_Init(void);
void Grayscale_Sensor_Read_All(uint16_t* sensor_values);
uint16_t Grayscale_Sensor_Read_Single(uint8_t channel);

#endif