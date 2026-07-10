/**
 * @file modbus_test.c
 * @brief Startup Modbus RTU FC03 test via UART3 + RS485
 *        STM32L152RC - SPL
 *
 * Wiring:
 *   NL3 MODBUS TX (PB10) --> RS485 Driver DI  (SN65HVD72 pin 4)
 *   NL3 MODBUS RX (PB11) --> RS485 Driver RO  (SN65HVD72 pin 1)
 *   DE/RE control (PA8)  --> RS485 Driver DE  (SN65HVD72 pin 3)
 *                        --> RS485 Driver RE  (SN65HVD72 pin 2)
 *
 * Compare output with USB-to-RS485 converter using
 * RealTerm at 9600 8N1 Hex display.
 *
 * Expected TX frame every 1 second:
 *   01 03 00 00 00 01 84 0A
 */

#include "stm32l1xx.h"
#include <stdint.h>

/*==============================================================================
 * Pin Definitions
 *============================================================================*/

/* UART3 data pins  on GPIOB */
#define RS485_TX_PIN        GPIO_Pin_10     /* PB10 = UART3 TX              */
#define RS485_RX_PIN        GPIO_Pin_11     /* PB11 = UART3 RX              */
#define RS485_UART_PORT     GPIOB           /* TX/RX port                   */

/* DE/RE direction control  on GPIOA */
#define RS485_TX_EN_PIN     GPIO_Pin_8      /* PA8  = DE/RE, active HIGH    */
#define RS485_EN_PORT       GPIOA           /* DE/RE port                   */

/* Direction control macros */
#define RS485_TX_ENABLE()   GPIO_SetBits(RS485_EN_PORT, RS485_TX_EN_PIN)
#define RS485_RX_ENABLE()   GPIO_ResetBits(RS485_EN_PORT, RS485_TX_EN_PIN)

/*==============================================================================
 * Modbus Settings
 *============================================================================*/

#define MODBUS_BAUD_RATE             9600
#define MODBUS_SLAVE_ADDR            0x01   /* Change to match your device  */
#define MODBUS_START_REG             0x0000 /* Starting register address    */
#define MODBUS_REG_COUNT             0x0001 /* Number of registers to read  */

#define MODBUS_RESPONSE_TIMEOUT_MS   50
#define MODBUS_MAX_RESPONSE_LEN      32

/*==============================================================================
 * Simple Delay (~1ms per count at 32MHz HSI)
 *============================================================================*/

static void delay_ms(uint32_t ms)
{
    volatile uint32_t count;
    while (ms--)
    {
        count = 3200;
        while (count--);
    }
}

/*==============================================================================
 * CRC16 - Modbus RTU Standard
 *============================================================================*/

static uint16_t Modbus_CRC16(uint8_t *data, uint16_t length)
{
    uint16_t crc = 0xFFFF;
    uint16_t i;
    uint8_t  bit;

    for (i = 0; i < length; i++)
    {
        crc ^= (uint16_t)data[i];
        for (bit = 0; bit < 8; bit++)
        {
            if (crc & 0x0001)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc >>= 1;
        }
    }
    return crc;
}

/*==============================================================================
 * UART3 + RS485 GPIO Initialization
 *============================================================================*/

static void RS485_Init(void)
{
    GPIO_InitTypeDef  GPIO_InitStruct;
    USART_InitTypeDef USART_InitStruct;

    /* 1. Enable clocks
     *    GPIOA  - for PA8 DE/RE pin
     *    GPIOB  - for PB10/PB11 UART3 pins
     *    USART3 - on APB1 bus (not APB2 like USART1) */
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOA,  ENABLE);
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_GPIOB,  ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    /* 2. PA8 = DE/RE direction control, push-pull output */
    GPIO_InitStruct.GPIO_Pin   = RS485_TX_EN_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_OUT;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_40MHz;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStruct.GPIO_PuPd  = GPIO_PuPd_NOPULL;
    GPIO_Init(RS485_EN_PORT, &GPIO_InitStruct);

    /* Start in RX mode - bus is idle */
    RS485_RX_ENABLE();

    /* 3. PB10 (TX), PB11 (RX) = Alternate Function for UART3 */
    GPIO_InitStruct.GPIO_Pin   = RS485_TX_PIN | RS485_RX_PIN;
    GPIO_InitStruct.GPIO_Mode  = GPIO_Mode_AF;
    GPIO_InitStruct.GPIO_Speed = GPIO_Speed_40MHz;
    GPIO_InitStruct.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStruct.GPIO_PuPd  = GPIO_PuPd_UP;
    GPIO_Init(RS485_UART_PORT, &GPIO_InitStruct);

    /* 4. Connect PB10/PB11 to USART3 alternate function */
    GPIO_PinAFConfig(RS485_UART_PORT, GPIO_PinSource10, GPIO_AF_USART3);
    GPIO_PinAFConfig(RS485_UART_PORT, GPIO_PinSource11, GPIO_AF_USART3);

    /* 5. Configure USART3: 9600 8N1 */
    USART_InitStruct.USART_BaudRate            = MODBUS_BAUD_RATE;
    USART_InitStruct.USART_WordLength          = USART_WordLength_8b;
    USART_InitStruct.USART_StopBits            = USART_StopBits_1;
    USART_InitStruct.USART_Parity              = USART_Parity_No;
    USART_InitStruct.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStruct.USART_Mode                = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART3, &USART_InitStruct);

    /* 6. Enable USART3 */
    USART_Cmd(USART3, ENABLE);
}

/*==============================================================================
 * Send / Receive Helpers
 *============================================================================*/

static void RS485_SendByte(uint8_t byte)
{
    /* Wait until TX data register is empty */
    while (USART_GetFlagStatus(USART3, USART_FLAG_TXE) == RESET);
    USART_SendData(USART3, byte);
}

static void RS485_FlushTX(void)
{
    /* Wait until last bit has physically left the wire
     * TC flag = Transmission Complete
     * Must wait for this before pulling DE/RE LOW */
    while (USART_GetFlagStatus(USART3, USART_FLAG_TC) == RESET);
}

static uint8_t RS485_ReceiveByte(uint8_t *out_byte, uint32_t timeout_ms)
{
    uint32_t t = timeout_ms * 320; /* rough loop count per ms at 32MHz */
    while (t--)
    {
        if (USART_GetFlagStatus(USART3, USART_FLAG_RXNE) != RESET)
        {
            *out_byte = (uint8_t)USART_ReceiveData(USART3);
            return 1; /* byte received */
        }
    }
    return 0; /* timeout */
}

/*==============================================================================
 * Build and Send Modbus FC03 Request
 *============================================================================*/

static void Modbus_SendFC03(uint8_t slave, uint16_t start_reg, uint16_t reg_count)
{
    uint8_t  frame[8];
    uint16_t crc;
    uint8_t  i;

    /* Build 8-byte Modbus RTU FC03 request frame */
    frame[0] = slave;
    frame[1] = 0x03;                           /* Function code FC03        */
    frame[2] = (uint8_t)(start_reg >> 8);      /* Register address high     */
    frame[3] = (uint8_t)(start_reg & 0xFF);    /* Register address low      */
    frame[4] = (uint8_t)(reg_count >> 8);      /* Register count high       */
    frame[5] = (uint8_t)(reg_count & 0xFF);    /* Register count low        */

    /* Calculate and append CRC16 (low byte first) */
    crc = Modbus_CRC16(frame, 6);
    frame[6] = (uint8_t)(crc & 0xFF);          /* CRC low byte              */
    frame[7] = (uint8_t)(crc >> 8);            /* CRC high byte             */

    /*
     * For slave=0x01, start_reg=0x0000, reg_count=0x0001
     * Frame = 01 03 00 00 00 01 84 0A
     */

    /* Drive PA8 HIGH - enable RS485 driver for transmit */
    RS485_TX_ENABLE();
    delay_ms(1);        /* DE/RE settling time before first bit */

    /* Send all 8 bytes */
    for (i = 0; i < 8; i++)
        RS485_SendByte(frame[i]);

    /* Wait for last bit to physically leave the wire */
    RS485_FlushTX();

    /* Modbus inter-frame gap >= 3.5 char times
     * At 9600 baud: 1 char = ~1.04ms, so 3.5 chars = ~3.65ms
     * Using 5ms to be safe */
    delay_ms(5);

    /* Release bus - back to receive mode */
    RS485_RX_ENABLE();
}

/*==============================================================================
 * Receive and Validate FC03 Response
 *============================================================================*/

typedef enum {
    MODBUS_OK = 0,
    MODBUS_ERR_TIMEOUT,
    MODBUS_ERR_CRC,
    MODBUS_ERR_FRAME,
    MODBUS_ERR_EXCEPTION
} modbus_result_t;

static modbus_result_t Modbus_ReceiveFC03(uint8_t *buffer, uint8_t *out_len)
{
    uint8_t  byte;
    uint8_t  len     = 0;
    uint16_t crc_rx;
    uint16_t crc_calc;

    /*
     * Collect bytes until timeout or buffer full
     * Expected FC03 response for 1 register = 7 bytes:
     *   [0] Slave address
     *   [1] Function code 0x03
     *   [2] Byte count    0x02
     *   [3] Data high byte
     *   [4] Data low byte
     *   [5] CRC low byte
     *   [6] CRC high byte
     */
    while (len < MODBUS_MAX_RESPONSE_LEN)
    {
        if (!RS485_ReceiveByte(&byte, MODBUS_RESPONSE_TIMEOUT_MS))
            break; /* timeout - no more bytes coming */

        buffer[len++] = byte;
    }

    *out_len = len;

    /* Need at least 5 bytes for a valid response */
    if (len < 5)
        return MODBUS_ERR_TIMEOUT;

    /* Check for Modbus exception response (function code | 0x80) */
    if (buffer[1] == (0x03 | 0x80))
        return MODBUS_ERR_EXCEPTION;

    /* Validate CRC - recalculate over all bytes except last 2 */
    crc_calc = Modbus_CRC16(buffer, len - 2);
    crc_rx   = (uint16_t)(buffer[len - 2]) |
               ((uint16_t)(buffer[len - 1]) << 8);

    if (crc_calc != crc_rx)
        return MODBUS_ERR_CRC;

    return MODBUS_OK;
}

/*==============================================================================
 * Main
 *============================================================================*/

int main(void)
{
    uint8_t         response[MODBUS_MAX_RESPONSE_LEN];
    uint8_t         resp_len = 0;
    modbus_result_t result;

    /* System clock init */
    SystemInit();

    /* Initialize UART3 + GPIO for RS485 */
    RS485_Init();

    /* Let transceiver settle after power on */
    delay_ms(200);

    while (1)
    {
        /* --- SEND FC03 REQUEST ---
         * Sends: 01 03 00 00 00 01 84 0A
         * Visible in RealTerm as hex every 1 second */
        Modbus_SendFC03(MODBUS_SLAVE_ADDR, MODBUS_START_REG, MODBUS_REG_COUNT);

        /* --- RECEIVE RESPONSE ---
         * If a Modbus slave is connected it replies here.
         * If no slave: result = MODBUS_ERR_TIMEOUT, resp_len = 0
         * That is fine for this test - TX frame is what we verify */
        result = Modbus_ReceiveFC03(response, &resp_len);

        /*
         * ---- HOW TO VERIFY ----
         *
         * Option A - RealTerm (hardware check):
         *   Connect USB-RS485 converter to same A/B lines.
         *   Should see: 01 03 00 00 00 01 84 0A every second.
         *
         * Option B - Keil Watch Window (software check):
         *   Set breakpoint on delay_ms(1000) below.
         *   Add to Watch Window:
         *     response    (shows response bytes as array)
         *     resp_len    (shows how many bytes received)
         *     result      (0=OK, 1=timeout, 2=CRC err, 3=frame err, 4=exception)
         *
         * Expected response from slave (1 register):
         *   response[0] = 0x01  slave address
         *   response[1] = 0x03  function code
         *   response[2] = 0x02  byte count
         *   response[3] = 0xXX  data high
         *   response[4] = 0xXX  data low
         *   response[5] = 0xXX  CRC low
         *   response[6] = 0xXX  CRC high
         */

        /* Suppress unused warnings */
        (void)result;
        (void)resp_len;

        /* Wait 1 second before next request */
        delay_ms(100);
    }
}
