#ifndef V1_PROTOCOL_H
#define V1_PROTOCOL_H
#include <stdint.h>
#include <stddef.h>

struct Measurement {
    uint8_t device_id;
    uint16_t sequence;
    int32_t temperature_tenths;
    uint8_t status;
};
enum ParseResult {
    PARSE_OK=0, PARSE_ARGUMENT, PARSE_CAPACITY, PARSE_SIZE,
    PARSE_HEADER, PARSE_VERSION, PARSE_LENGTH, PARSE_CRC, PARSE_STATUS
};
struct V1Stream {
    unsigned char buffer[12];
    size_t used;
    size_t frames_ok;
    size_t frames_dropped;
    /* 仅用于本实验检查输出：保存最后一个成功解析的结果。 */
    struct Measurement last;
};

enum ParseResult parse_v1(const unsigned char *data, size_t capacity, size_t received, struct Measurement *out);
int feed_v1(struct V1Stream *s, const unsigned char *data, size_t length);
#endif
