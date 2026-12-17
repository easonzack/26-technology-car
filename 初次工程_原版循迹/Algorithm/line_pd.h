#ifndef LINE_PD_H
#define LINE_PD_H

/* 输入黑线位图与上一帧是否见黑，返回带方向的左右目标轮速差，单位 mm/s。 */
int LinePD_Update(unsigned char bits, unsigned char continuous);

#endif