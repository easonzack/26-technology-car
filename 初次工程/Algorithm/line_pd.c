#include "line_pd.h"
#include "car_config.h"

/* 灰度探头从左到右的权重，黑线盖住连续多路时取平均。 */
static const signed char line_weight[8] = {-8, -5, -3, -1, 1, 3, 5, 8};

int LinePD_Update(unsigned char bits, unsigned char continuous)
{
    static int previous_error;
    int reference = continuous ? previous_error : 0;
    int error = 0;
    int center, distance, best_distance = 512;
    int delta;
    long correction;
    unsigned char channel = 0;
    unsigned char first;

    if (!bits) return 0;

    /* 位 0 对应最左路。每找到一个连续黑段，就计算这段的中心位置。 */
    while (bits) {
        while (!(bits & 1U)) {
            bits >>= 1;
            ++channel;
        }
        first = channel;
        center = 0;
        do {
            center += line_weight[channel];
            bits >>= 1;
            ++channel;
        } while (bits & 1U);

        /* channel 指向黑段后一格，权重和除以黑段长度。 */
        center /= (int)channel - (int)first;
        distance = center - reference;
        if (distance < 0) distance = -distance;

        /* 两个有符号 8 位权重的距离最多 255，单路加 256，优先选连续黑段。 */
        if (channel - first == 1) distance += 256;
        if (distance < best_distance) {
            best_distance = distance;
            error = center;
        }
    }

    /* 选中的黑段中心落在第 4、5 路之间（含这两路）时保持直行。 */
    if (error >= -1 && error <= 1) {
        previous_error = 0;
        return 0;
    }

    /* 连续见黑时算位置变化，重新见黑的第一帧只使用比例项。 */
    delta = continuous ? error - previous_error : 0;
    previous_error = error;

    /* 输出是两轮的目标速度差，正负号用于确定转向，单位 mm/s。 */
    correction = (long)CAR_LINE_KP * error + (long)CAR_LINE_KD * delta;
    if (correction > CAR_LINE_MAX_DIFF) return CAR_LINE_MAX_DIFF;
    if (correction < -CAR_LINE_MAX_DIFF) return -CAR_LINE_MAX_DIFF;
    return (int)correction;
}
