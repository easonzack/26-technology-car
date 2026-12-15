#include "ti_msp_dl_config.h"
#include "delay.h"
// CPUCLK_FREQ 自动由syscfg时钟配置生成，单位Hz
void delay_ms(uint32_t ms)
{
    // 1ms需要的时钟周期 = 主频 / 1000
    uint32_t cycles_per_ms = CPUCLK_FREQ / 1000;
    delay_cycles(ms * cycles_per_ms);
}