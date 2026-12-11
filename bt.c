#include "bt.h"
#include "uart.h"
#include "car.h"
#include "timer.h"
#include "config.h"
#include "sensor.h"
#include "matrix.h"

static u8  cmd_buf[12];
static u8  cmd_len;
static u16 last_rx_ms;
static u8  cur_speed;

/* 模式请求：由 bt_exec 置位，main 用 bt_mode_take() 取走并清零 */
static u8  mode_req;

static u8 to_upper(u8 c)
{
    if (c >= 'a' && c <= 'z')
    {
        return (u8)(c - 32);
    }
    return c;
}

static u8 is_digit(u8 c)
{
    return (u8)(c >= '0' && c <= '9');
}

static void bt_help(void)
{
    uart_puts("\r\nF/B/L/R/S  Q/E strafe  V0-100  T1-T4  M screen  T track  ? help\r\n");
}

static void bt_exec(u8 *s, u8 n)
{
    u8 cmd;
    u8 i;
    u8 has;
    u16 val;

    if (n == 0)
    {
        return;
    }

    cmd = to_upper(s[0]);
    has = 0;
    val = 0;

    for (i = 1; i < n; i++)
    {
        if (is_digit(s[i]))
        {
            val = val * 10 + (u16)(s[i] - '0');
            has = 1;
        }
        else
        {
            break;
        }
    }

    if (has && val > 100)
    {
        val = 100;
    }

    /* 纯数字：设置默认速度 */
    if (cmd >= '0' && cmd <= '9')
    {
        if (cmd == '0')
        {
            cur_speed = 100;
        }
        else
        {
            cur_speed = (u8)((cmd - '0') * 10);
        }
        return;
    }

    switch (cmd)
    {
        case 'F':
            mode_req = BT_MODE_BASIC;
            car_forward(has ? (u8)val : cur_speed);
            break;

        case 'B':
            mode_req = BT_MODE_BASIC;
            car_backward(has ? (u8)val : cur_speed);
            break;

        case 'L':
            mode_req = BT_MODE_BASIC;
            car_turn_left(has ? (u8)val : cur_speed);
            break;

        case 'R':
            mode_req = BT_MODE_BASIC;
            car_turn_right(has ? (u8)val : cur_speed);
            break;

        case 'Q':
            mode_req = BT_MODE_BASIC;
            car_strafe_left(has ? (u8)val : cur_speed);
            break;

        case 'E':
            mode_req = BT_MODE_BASIC;
            car_strafe_right(has ? (u8)val : cur_speed);
            break;

        case 'S':
            mode_req = BT_MODE_BASIC;
            car_stop();
            break;


        case 'V':
            if (has)
            {
                cur_speed = (u8)val;
            }
            break;

        case 'T':
            if (has && val >= 1 && val <= 4)
            {
                car_test_motor((u8)(val - 1), 100, 800);
                uart_clear_rx();          /* 丢弃测试期间收到的数据 */
            }
            else
            {
                mode_req = BT_MODE_TRACK; /* 单独一个 T = 进入循迹模式 */
            }
            break;

        case 'P':
            uart_puts("PONG\r\n");
            break;

        case 'M':
            matrix_test();            /* 点阵屏自检图，看方向和极性 */
            uart_clear_rx();
            break;

        case 'D':
            uart_putc('E');
            uart_putc((u8)('0' + sensor_edge()));
            uart_putc('O');
            uart_putc((u8)('0' + sensor_obstacle()));
            uart_puts("\r\n");
            break;

        case '?':
            bt_help();
            break;

        default:
            uart_puts("ERR\r\n");
            break;
    }
}

void bt_init(void)
{
    cmd_len = 0;
    cur_speed = DEFAULT_SPEED;
    last_rx_ms = 0;
}

/* main 每圈调用：取走模式请求并清零。0=无 1=进循迹 2=回基础 */
u8 bt_mode_take(void)
{
    u8 v;

    v = mode_req;
    mode_req = 0;

    return v;
}

/* 主循环调用：把串口字节拼成命令，支持 "F80#" 和单个 "F" 两种风格 */
void bt_poll(void)
{
    s16 c;
    u8 ch;

    while ((c = uart_getc()) >= 0)
    {
        ch = (u8)c;
        last_rx_ms = timer_millis();

        if (ch == '#' || ch == '\r' || ch == '\n')
        {
            if (cmd_len)
            {
                bt_exec(cmd_buf, cmd_len);
                cmd_len = 0;
            }
        }
        else if (ch == ' ' || ch == '\t')
        {
            /* 忽略空白 */
        }
        else
        {
            if (cmd_len < sizeof(cmd_buf) - 1)
            {
                cmd_buf[cmd_len] = ch;
                cmd_len++;
            }
            else
            {
                cmd_len = 0;              /* 超长命令丢弃 */
            }
        }
    }

    /* 单个字母命令没有结束符时，30ms 后自动执行 */
    if (cmd_len && (u16)(timer_millis() - last_rx_ms) > BT_CMD_TIMEOUT_MS)
    {
        bt_exec(cmd_buf, cmd_len);
        cmd_len = 0;
    }
}
