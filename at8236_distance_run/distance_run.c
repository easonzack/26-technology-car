 #include "settings.h"

#define SYSCLK_HZ       35000000UL
#define UART_BAUD       115200UL
#define UART_DIVISOR    (4UL * UART_BAUD)
#define UART_RELOAD     (65536UL - (SYSCLK_HZ + UART_DIVISOR / 2UL) / UART_DIVISOR)
static void Board_Init(void)
{
    EA = 0;
    EAXFR = 1;
    /* AT8236 两侧 IN1/IN2 全部推挽输出低，上电关闭驱动。 */
    P2 &= 0xF0U;
    P2M1 &= 0xF0U;
    P2M0 |= 0x0FU;
    /* P3.0 接串口 RX，P3.2/3 接 DIR，P3.4/5 接两路 STEP。 */
    P3M0 &= 0xC2U;
    P3M1 |= 0x3DU;
    TR0 = 0;
    TR1 = 0;
    TM0PS = 0;
    TM1PS = 0;
    TMOD = 0x55U; /* T0、T1 均为外部下降沿计数，16 位模式。 */
    TH0 = TL0 = TH1 = TL1 = 0;
    TR0 = 1;
    TR1 = 1;
    /* UART1 默认引脚，P3.1 发送，T2 提供 8N1 波特率。 */
    P_SW1 &= 0x3FU;
    P3 |= 0x02U;
    P3M1 &= 0xFDU;
    P3M0 |= 0x02U;
    SCON = 0x50U;
    T2R = 0;
    T2_CT = 0;
    T2x12 = 1;
    TM2PS = 0;
    T2L = (unsigned char)UART_RELOAD;
    T2H = (unsigned char)(UART_RELOAD >> 8);
    S1BRT = 1;
    T2R = 1;
}

static void Uart_Send(unsigned char character)
{
    TI = 0;               /* 清除上一次发送完成标志。 */
    SBUF = character;     /* 启动发送这一字节。 */
    while (!TI) {         /* 等待硬件发送完成。 */
    }
}

static void PrintNumber(unsigned long value)
{
    char digits[10];
    unsigned char n = 0;
    do {
        digits[n++] = '0' + (unsigned char)(value % 10UL);
        value /= 10UL;
    } while (value);
    while (n) Uart_Send(digits[--n]); /* 先取出的个位最后发送。 */
}

static unsigned int ReadCounter(unsigned char right)
{
    unsigned char high, low;
    /* 高字节前后读数一致，说明读取低字节期间没有进位。 */
    do {
        high = right ? TH1 : TH0;
        low = right ? TL1 : TL0;
    } while (high != (right ? TH1 : TH0));
    return ((unsigned int)high << 8) | low;
}

#include "drive.inc"

static unsigned int distance_mm=DEFAULT_MM, speed=DEFAULT_SPEED, accel=DEFAULT_ACCEL;
static unsigned char running, field, invalid, digits_seen;	
static unsigned int number, previous_l, previous_r, last_time;
static unsigned long pulses, target_pulses, elapsed, limit_ticks, target100;
static long integral_l, integral_r;
static unsigned int stalled_l, stalled_r;
static unsigned int peak_l, peak_r;

static unsigned int ClockUs(void)
{
    unsigned char h,l;
    do { h=T3H; l=T3L; } while(h!=T3H);
    return ((unsigned int)h<<8)|l;
}

static void Reply(char status)
{
    Uart_Send(status); Uart_Send('\r'); Uart_Send('\n');
}

static void Stop(char reason)
{
    unsigned char was_running = running;
    Motor_Stop();
    running = 0;
    Reply(reason);
    if (was_running) {
        /* 先关闭驱动，再回报设定速度和两侧实测峰值，单位 mm/s。 */
        Uart_Send('V'); Uart_Send('='); PrintNumber(speed);
        Uart_Send(' '); Uart_Send('L'); Uart_Send('='); PrintNumber((peak_l*817UL+500UL)/1000UL);
        Uart_Send(' '); Uart_Send('R'); Uart_Send('='); PrintNumber((peak_r*817UL+500UL)/1000UL);
        Reply(' ');
    }
}

/* 每轮单独积分；限幅时仅允许积分朝退出饱和的方向变化。 */
static unsigned int WheelPI(int target, unsigned int count, long *sum)
{
    int measured=(int)((count*817UL+500UL)/1000UL);
    int error=target-measured;
    long base=((long)FF_PERCENT*target+(long)KP_PERCENT*error)/100L;
    long candidate=*sum+(long)KI_PERCENT*error;
    long duty=base+candidate/10000L;
    if ((duty<=DUTY_LIMIT || error<0) && (duty>=0 || error>0)) *sum=candidate;
    duty=base+*sum/10000L;
    if(duty<0) duty=0;
    if(duty>DUTY_LIMIT) duty=DUTY_LIMIT;
    return (unsigned int)(duty*CAR_PWM_TICKS/1000UL);
}

static void Start(void)
{
    previous_l=ReadCounter(0); previous_r=ReadCounter(1);
    /* 两轮计数之和：每毫米约 244.85 脉冲，避免做浮点运算。 */
    target_pulses=((unsigned long)distance_mm*24485UL+50UL)/100UL;
    pulses=elapsed=target100=0;
    integral_l=integral_r=0;
    stalled_l=stalled_r=0;
    peak_l=peak_r=0;
    limit_ticks=500UL+200UL*distance_mm/speed+200UL*speed/accel;
    last_time=ClockUs(); running=1; Reply('G');
}

static void Control(void)
{
    unsigned int l=ReadCounter(0), r=ReadCounter(1);
    unsigned int dl=(unsigned int)(l-previous_l), dr=(unsigned int)(r-previous_r);
    unsigned int target=(unsigned int)(target100/100UL), left_pwm, right_pwm;
    unsigned long remaining, braking;
    previous_l=l; previous_r=r;
    if (dl > peak_l) peak_l = dl;
    if (dr > peak_r) peak_r = dr;
    pulses+=(unsigned long)dl+dr;
    if(pulses>=target_pulses) {Stop('D'); return;}
    if(++elapsed>=limit_ticks) {Stop('T'); return;}
#if CHECK_DIRECTION
    if((dl>8U && !(P3 & 4U)) || (dr>8U && (P3 & 8U))) {
        /* 先停机，再打印本次触发方向检查的计数及当前电平。 */
        unsigned char dirs=P3;
        Stop('F');
        Uart_Send('L'); Uart_Send('='); PrintNumber(dl);
        Uart_Send(' '); Uart_Send('R'); Uart_Send('='); PrintNumber(dr);
        Uart_Send(' '); Uart_Send('L'); Uart_Send('D'); Uart_Send('='); Uart_Send((dirs&4U)?'1':'0');
        Uart_Send(' '); Uart_Send('R'); Uart_Send('D'); Uart_Send('='); Uart_Send((dirs&8U)?'1':'0');
        Reply(' ');
        return;
    }
#endif
    stalled_l=dl ? 0 : stalled_l+1;
    stalled_r=dr ? 0 : stalled_r+1;
    if(stalled_l>=150 || stalled_r>=150) {Stop('S'); return;}
    /* v²/(2a) 是减速距离；末端保留低速目标，直到走满行程。 */
    remaining=(target_pulses-pulses)*100UL/24485UL;
    braking=(unsigned long)target*target/(2UL*accel);
    if(remaining<=braking && target>40U) {
        target100-=accel;
    } else if(target100<(unsigned long)speed*100UL) {
        target100+=accel;
        if(target100>(unsigned long)speed*100UL) target100=(unsigned long)speed*100UL;
    }
    target=(unsigned int)(target100/100UL);
    left_pwm=WheelPI(target,dl,&integral_l);
    right_pwm=WheelPI(target,dr,&integral_r);
    Motor_Apply(left_pwm,right_pwm);
}

/* d/v/a 后跟整数，用 ! 或回车提交；非法设置不覆盖旧值。 */
static void Command(unsigned char c)
{
    if(c=='x') {field=0; Stop('X'); return;}
    if(running) return;
    if(field) {
        if(c=='!' || c=='\r' || c=='\n') {
            if(!digits_seen || invalid) Reply('?');
            else if(field=='d' && number>=50 && number<=10000) {distance_mm=number; Reply('K');}
            else if(field=='v' && number>=50 && number<=MAX_SPEED) {speed=number; Reply('K');}
            else if(field=='a' && number>=50 && number<=2000) {accel=number; Reply('K');}
            else Reply('?');
            field=0;
        } else if(c>='0' && c<='9' && number<=1000U) {
            number=number*10U+(c-'0'); digits_seen=1;
        } else invalid=1;
    } else if(c=='d' || c=='v' || c=='a') {
        field=c; number=0; invalid=digits_seen=0;
    } else if(c=='g') Start();
    else if(c=='?') {
        Uart_Send('d'); PrintNumber(distance_mm); Uart_Send(' ');
        Uart_Send('v'); PrintNumber(speed); Uart_Send(' ');
        Uart_Send('a'); PrintNumber(accel); Reply(' ');
    }
}

void main(void)
{
    unsigned char c;
    Board_Init(); Motor_Init();
    /* T3 按 35 分频成为 1 MHz，计数差 10000 对应 10 ms。 */
    T4T3M &= 0xF0U; TM3PS=34U; T3L=0; T3H=0; T4T3M |= 0x0AU;
    Reply('I');
    for(;;) {
        if(RI) {c=SBUF; RI=0; Command(c);}
        if(running && (unsigned int)(ClockUs()-last_time)>=10000U) {
            last_time+=10000U; Control();
        }
    }
}
