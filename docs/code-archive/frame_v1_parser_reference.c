/* 教学参考：独立V1单帧解析器与测试，不替换现有三字节网关。 */
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>

/* 解析后的业务数据。温度保留整数，展示时才转换。 */
struct Measurement {
    uint8_t device_id;
    uint16_t sequence;
    int32_t temperature_tenths;
    uint8_t status;
};

/* 用名字区分失败原因，调用方不必靠解析printf文字判断。 */
enum ParseResult {
    PARSE_OK = 0,
    PARSE_ARGUMENT,
    PARSE_CAPACITY,
    PARSE_SIZE,
    PARSE_HEADER,
    PARSE_VERSION,
    PARSE_LENGTH,
    PARSE_CRC,
    PARSE_STATUS
};

static uint16_t crc16_ibm3740(const unsigned char *data, size_t length)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < length; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (unsigned int bit = 0; bit < 8; bit++) {
            if ((crc & 0x8000u) != 0)
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            else
                crc = (uint16_t)(crc << 1);
        }
    }
    return crc;
}

/* 从两个连续字节解码大端无符号整数；调用前保证两字节有效。 */
static uint16_t read_be16(const unsigned char *data)
{
    return (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
}

/*
 * 调用方必须如实传入capacity，并提供有效的可写out对象。
 * 只接收恰好一帧，不是流式接口。
 * 成功才写*out；任何失败都保持*out原样；不打印。
 */
static enum ParseResult parse_v1(const unsigned char *data,
                                 size_t capacity,
                                 size_t received,
                                 struct Measurement *out)
{
    if (data == NULL || out == NULL) return PARSE_ARGUMENT;
    if (received > capacity) return PARSE_CAPACITY;
    if (received != 12) return PARSE_SIZE;
    if (data[0] != 0xAA || data[1] != 0x55) return PARSE_HEADER;
    if (data[2] != 0x01) return PARSE_VERSION;
    if (data[3] != 0x03) return PARSE_LENGTH;

    uint16_t received_crc = read_be16(&data[10]);
    uint16_t actual_crc = crc16_ibm3740(&data[2], 8);
    if (actual_crc != received_crc) return PARSE_CRC;
    if (data[9] != 0x00 && data[9] != 0x01) return PARSE_STATUS;

    /* 先准备完整结果，所有检查通过后才交给调用方。 */
    struct Measurement parsed = {0};
    parsed.device_id = data[4];
    parsed.sequence = read_be16(&data[5]);
    uint16_t raw_temperature = read_be16(&data[7]);
    parsed.temperature_tenths = (int32_t)raw_temperature;
    if (raw_temperature >= 0x8000u)
        parsed.temperature_tenths -= 65536;
    parsed.status = data[9];

    *out = parsed;
    return PARSE_OK;
}

static const char *result_name(enum ParseResult result)
{
    switch (result) {
        case PARSE_OK: return "OK";
        case PARSE_ARGUMENT: return "ARGUMENT";
        case PARSE_CAPACITY: return "CAPACITY";
        case PARSE_SIZE: return "SIZE";
        case PARSE_HEADER: return "HEADER";
        case PARSE_VERSION: return "VERSION";
        case PARSE_LENGTH: return "LENGTH";
        case PARSE_CRC: return "CRC";
        case PARSE_STATUS: return "STATUS";
    }
    return "UNKNOWN";
}

struct FrameCase {
    const char *name;
    unsigned char data[12];
    size_t capacity;
    size_t received;
    enum ParseResult expected;
    int32_t expected_temperature;
};

int main(void)
{
    const struct FrameCase tests[] = {
        {"positive", {0xAA,0x55,0x01,0x03,0x01,0x00,0x01,0x00,0xFD,0x00,0xF8,0xE6}, 12,12,PARSE_OK,253},
        {"negative", {0xAA,0x55,0x01,0x03,0x01,0x00,0x01,0xFF,0xCB,0x00,0x98,0xB6}, 12,12,PARSE_OK,-53},
        {"bad_crc", {0xAA,0x55,0x01,0x03,0x01,0x00,0x01,0xFF,0xCB,0x00,0x98,0xB7}, 12,12,PARSE_CRC,0},
        {"bad_status", {0xAA,0x55,0x01,0x03,0x01,0x00,0x01,0xFF,0xCB,0x02,0xB8,0xF4}, 12,12,PARSE_STATUS,0},
        {"short_frame", {0}, 12,11,PARSE_SIZE,0},
        {"capacity_guard", {0}, 12,13,PARSE_CAPACITY,0},
        {"bad_header", {0xBB,0x55}, 12,12,PARSE_HEADER,0},
        {"bad_version", {0xAA,0x55,0x02,0x03}, 12,12,PARSE_VERSION,0},
        {"bad_length", {0xAA,0x55,0x01,0x04}, 12,12,PARSE_LENGTH,0}
    };
    size_t failed = 0;
    size_t count = sizeof(tests) / sizeof(tests[0]);
    for (size_t i = 0; i < count; i++) {
        /* 哨兵值：用于检查解析失败是否错误地修改了输出。 */
        struct Measurement output = {77, 1234, 5678, 99};
        enum ParseResult actual = parse_v1(tests[i].data,
                                          tests[i].capacity,
                                          tests[i].received, &output);
        int passed = actual == tests[i].expected;
        if (actual == PARSE_OK) {
            passed = passed && output.device_id == 1 && output.sequence == 1
                     && output.temperature_tenths == tests[i].expected_temperature
                     && output.status == 0;
        } else {
            passed = passed && output.device_id == 77 && output.sequence == 1234
                     && output.temperature_tenths == 5678 && output.status == 99;
        }
        printf("%s: %s expected=%s actual=%s\n", tests[i].name,
               passed ? "PASS" : "FAIL", result_name(tests[i].expected), result_name(actual));
        if (!passed) failed++;
    }
    /* 空指针检查同样不得改动已有结果。 */
    struct Measurement sentinel = {77,1234,5678,99};
    int null_ok = parse_v1(NULL,12,12,&sentinel) == PARSE_ARGUMENT
                  && sentinel.device_id == 77 && sentinel.sequence == 1234
                  && sentinel.temperature_tenths == 5678 && sentinel.status == 99
                  && parse_v1(tests[0].data,12,12,NULL) == PARSE_ARGUMENT;
    printf("null_arguments: %s\n", null_ok ? "PASS" : "FAIL");
    if (!null_ok) failed++;
    printf("summary: total=%zu, failed=%zu\n", count + 1, failed);
    return failed != 0;
}
