#include "line_pd.h"
#include "car_config.h"

int LinePD_Update(unsigned char bits, unsigned char continuous)
{
    static int previous_error;
    int reference = continuous ? previous_error : 0;
    int error = 0;
    int center, distance, best_distance = 64;
    int delta, correction;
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
        do {
            bits >>= 1;
            ++channel;
        } while (bits & 1U);

        /* channel 指向黑段后一格。仅最外单路改为 ±10，最外双路仍为 ±6。 */
        center = (int)first + (int)channel - 8;
        if (center == -7) center = -10;
        if (center == 7) center = 10;
        distance = center - reference;
        if (distance < 0) distance = -distance;

        /* 最大位置距离是 20，单路额外加 32，确保连续黑段优先。 */
        if (channel - first == 1) distance += 32;
        if (distance < best_distance) {
            best_distance = distance;
            error = center;
        }
    }

    /* 按选中黑段的中心判断直行。第 3+4、5+6 路见黑时已开始转向。 */
    if (error >= -1 && error <= 1) {
        previous_error = 0;
        return 0;
    }

    /* 连续见黑时算位置变化，重新见黑的第一帧只使用比例项。 */
    delta = continuous ? error - previous_error : 0;
    previous_error = error;

    /* 输出为左轮目标减右轮目标，正值右转，单位 mm/s。 */
    correction = CAR_LINE_KP * error + CAR_LINE_KD * delta;
    if (correction > CAR_LINE_MAX_DIFF) return CAR_LINE_MAX_DIFF;
    if (correction < -CAR_LINE_MAX_DIFF) return -CAR_LINE_MAX_DIFF;
    return correction;
}
