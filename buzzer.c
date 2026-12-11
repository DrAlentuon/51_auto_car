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
    0xFC90, 0xFCC0, 0xFCF0, 0xFD1A, /* 1~4 */
    0xFD46, 0xFD6B, 0xFD92, 0xFDB4, /* 5~8 */
    0xFDD4, 0xFDF4, 0xFE12, 0xFE2D, /* 9~12 */
    0xFE47, 0xFE60, 0xFE77, 0xFE8D, /* 13~16 */
    0xFEA2, 0xFEB6, 0xFEC8, 0xFEDA, /* 17~20 */
    0xFEEA, 0xFEFA, 0xFF08, 0xFF16, /* 21~24 */
    0xFF24, 0xFF30, 0xFF3B, 0xFF46, /* 25~28 */
    0xFF51, 0xFF5A, 0xFF64, 0xFF6C, /* 29~32 */
    0xFF76, 0xFF7C, 0xFF84, 0xFF8B, /* 33~36 */
    0xFF92, 0xFF98, 0xFF9E, 0xFFA3, /* 37~40 */
    0xFFA8, 0xFFAD, 0xFFB2, 0xFFB6, /* 41~44 */
    0xFFBA, 0xFFBE, 0xFFC2, 0xFFC6, /* 45~48 */
};

/* 曲谱：{音高索引, 时长}，时长 1 单位 = 130ms */
static u8 code music[][2] = {
    /* 我从山中来，带着兰花草：6 3 3 3 3.2 | 1.2 1 7 6 */
    {22,4},{17,4},{17,4},{17,4},{17,6},{15,2},
    {13,6},{15,2},{13,4},{12,4},{10,8},
    /* 种在小园中，希望花开早：6 6 6 6 6.5 | 3 5 5 #4 3 */
    {22,4},{22,4},{22,4},{22,4},{22,6},{20,2},
    {17,4},{20,4},{20,4},{19,4},{17,8},
    /* 一日看三回，看得花时过：3 6 6 5 3.2 | 3 1 1 7 6.3 */
    {17,4},{22,4},{22,4},{20,4},{17,6},{15,2},
    {17,4},{13,4},{13,4},{12,4},{10,6},{17,2},
    /* 兰花却依然：2.1 7 5 6 */
    {15,6},{13,2},{12,4},{8,4},{10,8},
    {0,4},
    {0xFF,0xFF}
};

/* 倒车：《The Way I Still Love You》片段（光遇数字谱：7 7 1 5 6 | 7 5 6 2 5 | 7 5 7 5 6 | 7 5 5 5 6 | 7 5 3 6）
 * 1=C5：1=13 2=15 3=17 5=20 6=22 7=24
 */
static u8 code rev_tab[][2] = {
    {24,2},{24,2},{13,2},{20,2},{22,4},
    {24,2},{20,2},{22,2},{15,2},{20,4},
    {24,2},{20,2},{24,2},{20,2},{22,4},
    {24,2},{20,2},{20,2},{20,2},{22,4},
    {24,4},{20,4},{17,4},{22,8},
    {0,10},
    {0xFF,0xFF}
};

#define UNIT  8                     /* 1 个时长单位 = 8 × 10ms（越快越小） */
#define GAP  5                      /* 同音重复之间停 50ms */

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
        if (m == 0xFF)
        {
            rev_idx = 0;
            m = rev_tab[0][0];
            n = rev_tab[0][1];
        }
        rev_idx++;
        left = (u8)(n * UNIT);
        if (m == 0)
        {
            tone_stop();
        }
        else
        {
            tone_start(note_t[m]);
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
