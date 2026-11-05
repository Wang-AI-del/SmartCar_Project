#include "bsp_bt.h"
#include <string.h>

/* =========================================================================
 *  内部状态
 * ========================================================================= */

static UART_HandleTypeDef *bt_uart = 0;

static uint8_t  rx_byte;                                  /* 中断接收的单字节 */
static uint8_t  rx_buf[BT_RX_BUF_SIZE];                   /* 环形缓冲区 */
static volatile uint16_t rx_head = 0;                     /* 写指针（中断里改） */
static volatile uint16_t rx_tail = 0;                     /* 读指针（主循环里改） */

static char    line_buf[BT_LINE_MAX];                     /* 正在拼的行 */
static uint8_t line_len = 0;
static volatile uint32_t last_rx_tick = 0;                /* 最后一个字节的到达时刻 */

static char    ready_buf[BT_LINE_MAX];                    /* 已完成的行 */
static volatile uint8_t ready_flag = 0;

/* 没有换行符时，靠"空闲超时"把已有字节当成一整行
 * 很多蓝牙/串口 App 默认不发送 \r\n，没有这个机制的话命令永远解析不到 */
#define BT_IDLE_FLUSH_MS   80

/* =========================================================================
 *  初始化
 * ========================================================================= */

void Bt_Init(UART_HandleTypeDef *huart)
{
    bt_uart  = huart;
    rx_head  = 0;
    rx_tail  = 0;
    line_len = 0;
    ready_flag = 0;

    if (bt_uart)
        HAL_UART_Receive_IT(bt_uart, &rx_byte, 1);
}

/* =========================================================================
 *  中断回调
 * ========================================================================= */

/* 收到 1 个字节：入环形缓冲，然后重新挂接收（HAL 只收一次） */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == bt_uart)
    {
        uint16_t next = (uint16_t)((rx_head + 1) % BT_RX_BUF_SIZE);

        if (next != rx_tail)              /* 缓冲没满才存，满了丢新字节 */
        {
            rx_buf[rx_head] = rx_byte;
            rx_head = next;
        }

        HAL_UART_Receive_IT(bt_uart, &rx_byte, 1);
    }
}

/* 溢出/帧错误后必须重新挂接收，否则串口会"假死" */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart == bt_uart)
    {
        __HAL_UART_CLEAR_OREFLAG(huart);
        HAL_UART_Receive_IT(bt_uart, &rx_byte, 1);
    }
}

/* =========================================================================
 *  行解析
 * ========================================================================= */

/* 把环形缓冲里的字节搬进行缓冲，遇到 \r 或 \n 就产出一条完整命令 */
static void Bt_Scan(void)
{
    while (rx_tail != rx_head)
    {
        char c = (char)rx_buf[rx_tail];
        rx_tail = (uint16_t)((rx_tail + 1) % BT_RX_BUF_SIZE);

        last_rx_tick = HAL_GetTick();          /* 记录最近一次收到字节的时间 */

        if (c == '\r' || c == '\n')
        {
            if (line_len > 0 && !ready_flag)
            {
                memcpy(ready_buf, line_buf, line_len);
                ready_buf[line_len] = '\0';
                ready_flag = 1;
            }
            line_len = 0;
        }
        else if (line_len < BT_LINE_MAX - 1)
        {
            line_buf[line_len++] = c;
        }
        else
        {
            line_len = 0;                 /* 超长，整条丢弃 */
        }
    }
}

uint8_t Bt_GetLine(char *buf, uint8_t size)
{
    if (buf == 0 || size < 2) return 0;

    Bt_Scan();

    /* 没有换行符的 App：字节收完静默 80ms 就当一行结束 */
    if (!ready_flag && line_len > 0 &&
        (HAL_GetTick() - last_rx_tick) >= BT_IDLE_FLUSH_MS)
    {
        memcpy(ready_buf, line_buf, line_len);
        ready_buf[line_len] = '\0';
        ready_flag = 1;
        line_len = 0;
    }

    if (!ready_flag) return 0;

    strncpy(buf, ready_buf, size - 1);
    buf[size - 1] = '\0';
    ready_flag = 0;

    return 1;
}

/* =========================================================================
 *  发送
 * ========================================================================= */

void Bt_SendString(const char *str)
{
    if (bt_uart && str)
        HAL_UART_Transmit(bt_uart, (uint8_t *)str, (uint16_t)strlen(str), 50);
}
