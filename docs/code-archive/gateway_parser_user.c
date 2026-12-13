/* 用户回交 gateway_parser.c；仅统一缩进，逻辑不变。 */
#include <stdio.h>
#include "gateway_parser.h"

int print_bytes(const unsigned char *data, size_t capacity, size_t received)
{
    if (received > capacity)
    {
        printf("error: received exceeds capacity\n");
        return 1;
    }
    printf("capacity bytes: %zu\n", capacity);
    printf("received bytes: %zu\n", received);
    printf("bytes:");
    for (size_t i = 0; i < received; i++)
    {
        printf(" %02X", (unsigned int)data[i]);
    }
    printf("\n");
    return 0;
}

int parse_frame(const unsigned char *data, size_t capacity, size_t received)
{
    if (received > capacity)
    {
        printf("error: received exceeds capacity\n");
        return 1;
    }
    if (received < 3)
    {
        printf("error: incomplete frame\n");
        return 2;
    }
    if (data[0] != 0xAA)
    {
        printf("error: invalid header\n");
        return 3;
    }
    unsigned char device_id = data[1];
    unsigned char status = data[2];
    if (status != 0x00 && status != 0x01)
    {
        printf("error: invalid status\n");
        return 4;
    }
    printf("device_id: %u\n", (unsigned int)device_id);
    printf("status: %u\n", (unsigned int)status);
    return print_bytes(data, capacity, received);
}

/* 调用方必须传入有效的 StreamBuffer 地址 */
int append_byte(struct StreamBuffer *s, unsigned char byte)
{
    if (s->used >= sizeof(s->buffer))
    {
        printf("error: buffer full\n");
        return 1;
    }
    s->buffer[s->used] = byte;
    s->used++;
    printf("append byte=%02X, used=%zu\n", (unsigned int)byte, s->used);
    return 0;
}

int feed_bytes(struct StreamBuffer *s, const unsigned char *data, size_t length)
{
    for (size_t i = 0; i < length; i++)
    {
        if (s->used == 0 && data[i] != 0xAA)
        {
            printf("skip: %02X\n", (unsigned int)data[i]);
            s->bytes_skipped++;
            continue;
        }
        int result = append_byte(s, data[i]);
        if (result != 0)
        {
            return result;
        }
        if (s->used == 3)
        {
            result = parse_frame(s->buffer, sizeof(s->buffer), s->used);
            if (result == 4)
            {
                printf("drop: invalid status frame\n");
                s->frames_dropped++;
                if (s->buffer[2] == 0xAA)
                {
                    s->buffer[0] = s->buffer[2];
                    s->used = 1;
                    printf("resync: keep AA, used=%zu\n", s->used);
                }
                else
                {
                    s->used = 0;
                }
                continue;
            }
            if (result != 0)
            {
                return result;
            }
            s->frames_ok++;
            s->used = 0;
        }
    }
    return 0;
}
