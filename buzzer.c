#include "buzzer.h"
#include "config.h"
#include "delay.h"

/* ============================================================
 * 蜂鸣器：J7 -> P2.5，三极管驱动，Timer2 出方波
 *
 * 音准取自教程例程：T[49] 是 12MHz 下 C4 起、按半音递增的
 * 定时器初值。本板 11.0592MHz，先按频率换算成 Timer2 的重装值，
 * 这样每个音的音高和例程完全一致（不是简单照抄）。
 *
 * 中断里必须用整口异或翻转（P2 ^= 0x20），
 * 不能写 BUZ = !BUZ —— 那会先读引脚，被基极拉住读回 0。
 * ============================================================ */

sbit BUZ  = P2^5;

#define BUZ_ON 1

/* C4 起 48 个半音，Timer2 重装值（11.0592MHz） */
static u16 code note_t[49] = {
    0x0000,  /* 0 */
    0xFE48, 0xFE60, 0xFE78, 0xFE8D, /* 1~4 */
    0xFEA3, 0xFEB6, 0xFEC9, 0xFEDA, /* 5~8 */
    0xFEEA, 0xFEFA, 0xFF09, 0xFF16, /* 9~12 */
    0xFF24, 0xFF30, 0xFF3C, 0xFF46, /* 13~16 */
    0xFF51, 0xFF5B, 0xFF64, 0xFF6D, /* 17~20 */
    0xFF75, 0xFF7D, 0xFF84, 0xFF8B, /* 21~24 */
    0xFF92, 0xFF98, 0xFF9E, 0xFFA3, /* 25~28 */
    0xFFA8, 0xFFAD, 0xFFB2, 0xFFB6, /* 29~32 */
    0xFFBB, 0xFFBE, 0xFFC2, 0xFFC6, /* 33~36 */
    0xFFC9, 0xFFCC, 0xFFCF, 0xFFD2, /* 37~40 */
    0xFFD4, 0xFFD6, 0xFFD9, 0xFFDB, /* 41~44 */
    0xFFDD, 0xFFDF, 0xFFE1, 0xFFE3, /* 45~48 */
};/* 曲谱：{音高索引, 时长}，时长 1 单位 = 130ms */
static u8 code music[][2] = {
    {0,4},{11,4},{18,4},{18,4},{18,4},{18,8},{16,4},
    {14,6},{16,2},{16,4},{13,4},{11,12},
    {22,4},{22,4},{22,4},{22,4},{22,6},{21,12},
    {18,4},{21,4},{10,4},{19,4},{18,12},
    {18,4},{23,4},{23,4},{21,4},{18,6},{16,12},
    {14,4},{16,2},{16,4},{13,4},{11,8},{6,8},
    {6,4},{14,4},{14,4},{13,4},{11,6},{18,12},
    {16,6},{14,2},{13,4},{9,4},{11,8},{12,12},{10,4},
    {0xFF,0xFF}
};

/* 倒车提示音：嘀 嘀 嘀 —— */
static u8 code rev_tab[6][2] = {
    {1,12},{0,8},{1,12},{0,8},{1,12},{0,45}
};

#define UNIT 13                     /* 1 个时长单位 = 13 × 10ms */
#define GAP  9                      /* 同音重复之间停 90ms */

static u8 song_now;
static u8 mus_idx;
static u8 left;
static u8 pause_left;
static u8 pause_after;
static u8 rev_idx;
static u8 tone_on;

void timer2_isr(void) interrupt 5
{
    TF2 = 0;
    if (!tone_on)
    {
        return;
    }
    P2 = (u8)(P2 ^ 0x20);           /* P2.5 */
}

static void tone_start(u16 reload)
{
    TR2     = 0;
    RCAP2H  = (u8)(reload >> 8);
    RCAP2L  = (u8)reload;
    TH2     = RCAP2H;
    TL2     = RCAP2L;
    TF2     = 0;
    ET2     = 1;
    TR2     = 1;
    tone_on = 1;
}

static void tone_stop(void)
{
    tone_on = 0;
    TR2     = 0;
    ET2     = 0;
    P2      = (u8)(P2 & 0xDF);
}

void buzzer_init(void)
{
    TR2 = 0;
    ET2 = 0;
    TF2 = 0;
    P2  = (u8)(P2 & 0xDF);

    song_now    = SONG_STOP;
    mus_idx     = 0;
    left        = 0;
    pause_left  = 0;
    pause_after = 0;
    rev_idx     = 0;
    tone_on     = 0;
}

void buzzer_play(u8 song)
{
    if (song == song_now)
    {
        return;
    }
    song_now    = song;
    mus_idx     = 0;
    rev_idx     = 0;
    left        = 0;
    pause_left  = 0;
    pause_after = 0;

    if (song == SONG_STOP)
    {
        tone_stop();
    }
}

/* 每 10ms 一步 */
void buzzer_tick(void)
{
    u8 m;
    u8 n;

    if (song_now == SONG_STOP)
    {
        return;
    }

    if (song_now == SONG_REV)
    {
        if (left)
        {
            left--;
            return;
        }
        m = rev_tab[rev_idx][0];
        n = rev_tab[rev_idx][1];
        rev_idx++;
        if (rev_idx >= 6)
        {
            rev_idx = 0;
        }
        left = n;
        if (m)
        {
            tone_start(0xFF1A);     /* 约 2kHz */
        }
        else
        {
            tone_stop();
        }
        return;
    }

    /* 前进：兰花草 */
    if (left)
    {
        left--;
        if (left == 0 && pause_after)
        {
            tone_stop();
            pause_after = 0;
            pause_left  = GAP;
        }
        return;
    }

    if (pause_left)
    {
        pause_left--;
        return;
    }

    m = music[mus_idx][0];
    n = music[mus_idx][1];

    if (m == 0xFF)
    {
        mus_idx = 0;
        m = music[0][0];
        n = music[0][1];
    }

    mus_idx++;
    left = (u8)(n * UNIT);

    if (m == 0)
    {
        tone_stop();
        return;
    }

    tone_start(note_t[m]);

    if (music[mus_idx][0] == m)
    {
        pause_after = 1;            /* 同音重复，结束时停一下 */
    }
}

/* 上电放一段（约 4.5 秒），确认旋律 */
void buzzer_boottest(void)
{
    u16 t;

    buzzer_play(SONG_FWD);
    for (t = 0; t < 1000; t++)
    {
        buzzer_tick();
        delay_ms(10);
    }
    buzzer_play(SONG_STOP);
}
