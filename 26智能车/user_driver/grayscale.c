#include "grayscale.h"
#include "ti_msp_dl_config.h"

#define SENSOR_OUT_READ() DL_GPIO_readPins(GOUT_PORT, GOUT_GOUT_PIN_PIN)
#define CHANNEL_SETTLE_US 10U

#if CPUCLK_FREQ != 32000000 || GRAY_SETTLE_TIMER_INST_LOAD_VALUE != 65535
#error The grayscale settling delay requires a 1 MHz 16-bit up-counter.
#endif

static void _wait_channel_settle(void)
{
    uint16_t start = (uint16_t)DL_Timer_getTimerCount(GRAY_SETTLE_TIMER_INST);
    while ((uint16_t)((uint16_t)DL_Timer_getTimerCount(GRAY_SETTLE_TIMER_INST) - start) <
           CHANNEL_SETTLE_US) {
    }
}

static void _select_channel(uint8_t channel)
{
    const uint32_t address_mask = GAD0_GAD0_PIN_PIN | GAD1_GAD1_PIN_PIN | GAD2_GAD2_PIN_PIN;
    uint32_t address_value = 0;
    if (channel & 1U) address_value |= GAD0_GAD0_PIN_PIN;
    if (channel & 2U) address_value |= GAD1_GAD1_PIN_PIN;
    if (channel & 4U) address_value |= GAD2_GAD2_PIN_PIN;
    DL_GPIO_writePinsVal(GAD0_PORT, address_mask, address_value);
}

static uint16_t Read_OUT_value(void)
{
    return SENSOR_OUT_READ();
}

uint16_t g_sensor_data[GRAYSCALE_SENSOR_CHANNELS];

void Grayscale_Sensor_Init(void)
{
}

void Grayscale_Sensor_Read_All(uint16_t* sensor_values)
{
    uint8_t i;
    for (i = 0; i < GRAYSCALE_SENSOR_CHANNELS; i++)
    {
        _select_channel(i);
        _wait_channel_settle();
        sensor_values[i] = Read_OUT_value();
    }
}

uint16_t Grayscale_Sensor_Read_Single(uint8_t channel)
{
    if (channel >= GRAYSCALE_SENSOR_CHANNELS)
    {
        return 0;
    }
    _select_channel(channel);
    _wait_channel_settle();
    return Read_OUT_value();
}
