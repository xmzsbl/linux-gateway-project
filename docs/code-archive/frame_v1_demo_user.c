#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

/* CRC-16/IBM-3740：只计算，不打印、不解释报文字段 */
static uint16_t crc16_ibm3740(const unsigned char *data,
                            size_t length)
{
    uint16_t crc = 0xFFFF;

    for (size_t i = 0; i < length; i++)
    {
        /* 将当前字节混入CRC的高8位 */
        crc ^= (uint16_t)((uint16_t)data[i] << 8);

        /* 每个字节按8个位处理 */
        for (unsigned int bit = 0; bit < 8; bit++)
        {
            if ((crc & 0x8000u) != 0)
            {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            }
            else
            {
                crc = (uint16_t)(crc << 1);
            }
        }
    }

    return crc;
}

int main(void)
{
    const unsigned char frame[] = {
        0xAA, 0x55,
        0x01, 0x03, 0x01,
        0x00, 0x01,
        0xFF, 0xCB,
        0x02,              /* 协议不允许的状态 */
        0xB8, 0xF4         /* 与这份内容匹配的CRC */
    };

    size_t received = sizeof(frame);

    /* 先检查完整长度，再访问后面的字段 */
    if (received != 12)
    {
        printf("error: invalid frame size\n");
        return 1;
    }

    if (frame[0] != 0xAA || frame[1] != 0x55)
    {
        printf("error: invalid header\n");
        return 1;
    }

    if (frame[2] != 0x01 || frame[3] != 0x03)
    {
        printf("error: unsupported version or payload length\n");
        return 1;
    }

    uint16_t received_crc =
        (uint16_t)(((uint16_t)frame[10] << 8) | frame[11]);
    uint16_t actual_crc = crc16_ibm3740(&frame[2], 8);

    printf("CRC: calculated=%04X, received=%04X\n",
           (unsigned int)actual_crc,
           (unsigned int)received_crc);

    if (actual_crc != received_crc)
    {
        printf("error: CRC mismatch\n");
        return 1;
    }

    if (frame[9] != 0x00 && frame[9] != 0x01)
    {
        printf("error: invalid status\n");
        return 1;
    }

    uint16_t sequence =
        (uint16_t)(((uint16_t)frame[5] << 8) | frame[6]);
    uint16_t raw_temperature =
        (uint16_t)(((uint16_t)frame[7] << 8) | frame[8]);
    /* 协议温度为16位补码，先放入更宽的有符号类型。 */
    int32_t temperature_tenths = (int32_t)raw_temperature;
    if (raw_temperature >= 0x8000u)
    {
        temperature_tenths -= 65536;
    }

    printf("device_id: %u\n", (unsigned int)frame[4]);
    printf("sequence: %u\n", (unsigned int)sequence);
    printf("temperature: %.1f C\n", temperature_tenths / 10.0);
    printf("status: %u\n", (unsigned int)frame[9]);
    printf("frame accepted\n");
    return 0;
}
