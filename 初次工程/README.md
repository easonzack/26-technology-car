# STC32G12K128 智能车第一阶段

用 Keil 5 打开 `test.uvproj`，目标为 **STC32G Stage 1**，使用 C251 和 Keil 设备库中的 `STC32G.H`。上电自动检测。连续见线后先按起转油门预转，预转结束后降至运行油门，见线时车轮起步。全白立即停轮，连续全白满设定时间后风扇回最低油门。全黑立即停轮并给最低油门。

## 候选引脚分配

按 STC 官方复用表选择。芯片封装、板卡引出和实物走线尚待核对。若使用 P1.6/P1.7 外部晶振功能，灰度引脚需重新分配。

| 外设信号 | MCU 引脚 | 模式 |
| --- | --- | --- |
| 左轮 AT8236 IN1 / IN2 | P2.0 / P2.1 | PWMA CH1 正输出 / GPIO 低电平 |
| 右轮 AT8236 IN1 / IN2 | P2.2 / P2.3 | PWMA CH2 正输出 / GPIO 低电平 |
| 原 TB6612 余下引脚 | P2.4 / P2.5 / P2.6 | 本版车轮驱动不使用 |
| 左 / 右 PULSE | P3.4 / P3.5 | T0 / T1 默认复用，GPIO 高阻输入 |
| 左 / 右 DIR | P3.2 / P3.3 | GPIO 高阻输入 |
| 灰度 S0 / S1 / S2 | P1.4 / P1.5 / P1.6 | GPIO 推挽 |
| 灰度 OUT | P1.7 | GPIO 高阻输入 |
| JY60 UART 预留 | P3.0 RX / P3.1 TX | UART1 默认候选，与 ISP 共用，当前未初始化或接线 |

两颗 AT8236 分别驱动一台有刷电机。此版本只控制前进，停机为两个输入都低的滑行。驱动板供电和 N30 额定电压仍须单独核对。

## 负压风扇启动与停车

| 方案 | 电调白色信号线 | 车轮接线影响 |
| --- | --- | --- |
| 已启用 | P0.0，PWMB CH5，C5PS=10b | 保持现有接线。须核对 P0.0 在板卡上已引出且空闲。 |
| 备选 | P2.3，PWMB CH8，C8PS=00b | 右轮 IN2 从 P2.3 移到 P2.7，前提是 P2.7 已引出且空闲。须先改接线定义后才能启用。 |

电调为好盈 Skywalker 15A V2。车轮保持 PWMA 的 20 kHz，风扇的 PWMB 周期独立。35 MHz 下可设分频 35、ARR=19999，得到 1 µs 计数与 20 ms 测试帧。50 Hz 是台架目标，尚未上板验证。原厂默认油门范围为 1100～1940 µs，实物的已校准端点待核对。白线接选定 PWM，黑线与控制板共地。控制板已由 USB 或其他电源供电时，将 BEC 红线留空，黄线本阶段不用。

依据：[STC32G 官方引脚复用表](https://stcmicro.com/datasheet/stc32g-en.pdf)、[好盈 Skywalker V2 说明书](https://www.hobbywing.com/uploads/file/20250930/5d4d5963cfc6900111583a79ca1abd11.pdf)。

## 外设资源分配

| 资源 | 用途与边界 |
| --- | --- |
| T0 / T1 | 两个 16 位外部计数器，模式 1，输入下降沿计数。前台读取，不启用计数中断。每 1 ms 读计数差和 DIR；能发现采样端点之间的 DIR 变化，不能逐脉冲处理反转。 |
| T2 | UART1 波特率发生器。 |
| T3 | 内部 1T 自由运行、轮询计数，用于灰度换路稳定等待。单路等待时间由实测填写，当前扫描预算上限为每路 50 µs。 |
| PWMA CH1 / CH2 | 共用 16 位周期计数器，分别更新占空比。35 MHz 系统时钟、分频为 1、ARR=1749，得到 20 kHz。AT8236 手册规定输入 PWM 上限为 100 kHz，实际波形待测。 |
| UART1 | 115200 波特，发送左右轮速。 |
| PWMB CH5 | 负压风扇电调使用 P0.0，配置 50 Hz，最低油门 1100 µs，起转与运行脉宽按设定百分比换算。 |
| T4 | 1 ms 调度节拍，每 10 ms 更新一次发车计时。 |

参考 [STC32G 官方技术手册](https://stcmicro.com/datasheet/stc32g-cn.pdf) 的引脚复用、定时器和高级 PWM 章节，以及 [中科微 AT8236 原厂手册](https://atta.szlcsc.com/upload/public/pdf/source/20210923/1552D95CBAF8BE780D06AE79E7783380.pdf)。

## 启动时序验证

在 SYSTEM/car_config.h 第 19 至 23 行依次调整见线等待、预转时间、丢线保留时间、起转油门和运行油门。时间单位为 ms，范围 10 至 65530，按 10 递增。保存后按 F7 编译，若出现 Target not created，向上查找首条 error。ISP 设 35 MHz。每 10 ms 判断一次完整灰度帧。风扇由定时控制，实际起转需观察确认。

1. 连续见线等待期间若全白，重新计时。预转和循迹期间若全白，车轮立即关驱动，风扇继续运行。
2. 全白保持期内找回线，预转结束后即可恢复起步，否则等剩余预转时间。连续全白超时或任一帧全黑后，再见线重新执行完整启动流程。
3. 上板核对 P0.0 脉宽、车轮起步时刻及停车和恢复行为。
## 完整修改清单

| 操作 | 文件 |
| --- | --- |
| 更新 Keil 工程 | `test.uvproj` |
| 新增应用与入口 | `APP/main.c`、`APP/car_app.c`、`APP/car_app.h` |
| 新增板级引脚 | `BSP/board.h` |
| 新增电机驱动 | `BSP/motor.c`、`BSP/motor.h` |
| 新增编码器驱动 | `BSP/encoder.c`、`BSP/encoder.h` |
| 新增灰度驱动 | `BSP/grayscale.c`、`BSP/grayscale.h` |
| 新增时基 | `BSP/timebase.c`、`BSP/timebase.h` |
| 新增标准 C 算法 | `Algorithm/control.c`、`Algorithm/control.h` |
| 新增系统参数 | `SYSTEM/car_config.c`、`SYSTEM/car_config.h` |
| 新增本说明 | `README.md` |
| 更新总目录项目记录 | `../AGENTS.md`、`../PROJECT.md`、`../ALGORITHM.md`、`../PROGRESS.md` |
