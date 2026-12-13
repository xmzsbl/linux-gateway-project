/* 阶段参考：V1帧头扫描+整帧解析，纯内存测试，尚未接PTY或超时。
 * 有限恢复：拒绝完整12字节候选帧后重新找头；不保证掉字节时任意恢复。
 */
#include <stdio.h>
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
static uint16_t crc16_ibm3740(const unsigned char *data, size_t length)
{
    uint16_t crc=0xFFFF;
    for (size_t i=0; i<length; i++) {
        crc ^= (uint16_t)((uint16_t)data[i]<<8);
        for (unsigned int bit=0; bit<8; bit++) {
            if ((crc & 0x8000u)!=0) crc=(uint16_t)((crc<<1)^0x1021u);
            else crc=(uint16_t)(crc<<1);
        }
    }
    return crc;
}
static uint16_t read_be16(const unsigned char *data)
{
    return (uint16_t)(((uint16_t)data[0]<<8)|data[1]);
}
/* 和单帧实验相同：失败不改输出。capacity须由调用方如实提供。 */
static enum ParseResult parse_v1(const unsigned char *data, size_t capacity,
                                 size_t received, struct Measurement *out)
{
    if (data==NULL || out==NULL) return PARSE_ARGUMENT;
    if (received>capacity) return PARSE_CAPACITY;
    if (received!=12) return PARSE_SIZE;
    if (data[0]!=0xAA || data[1]!=0x55) return PARSE_HEADER;
    if (data[2]!=1) return PARSE_VERSION;
    if (data[3]!=3) return PARSE_LENGTH;
    if (crc16_ibm3740(&data[2],8)!=read_be16(&data[10])) return PARSE_CRC;
    if (data[9]!=0 && data[9]!=1) return PARSE_STATUS;
    struct Measurement parsed={0};
    parsed.device_id=data[4];
    parsed.sequence=read_be16(&data[5]);
    uint16_t raw=read_be16(&data[7]);
    parsed.temperature_tenths=(int32_t)raw;
    if (raw>=0x8000u) parsed.temperature_tenths-=65536;
    parsed.status=data[9];
    *out=parsed;
    return PARSE_OK;
}

struct V1Stream {
    unsigned char buffer[12];
    size_t used;
    size_t frames_ok;
    size_t frames_dropped;
    /* 仅用于本实验检查输出：保存最后一个成功解析的结果。 */
    struct Measurement last;
};

/* 返回0：本批处理完成，可有半帧，也可丢弃过坏帧。
 * 返回1：参数或内部状态错误；不是parse_v1的报文错误码。
 */
static int feed_v1(struct V1Stream *s, const unsigned char *data, size_t length)
{
    if (s==NULL || data==NULL) return 1;
    for (size_t i=0; i<length; i++) {
        unsigned char byte=data[i];
        if (s->used>=sizeof(s->buffer)) return 1;
        if (s->used==0) {
            if (byte==0xAA) {
                s->buffer[0]=byte;
                s->used=1;
            }
            continue;
        }
        if (s->used==1) {
            if (byte==0x55) {
                s->buffer[1]=byte;
                s->used=2;
            } else if (byte==0xAA) {
                s->buffer[0]=byte;
                s->used=1;
            } else {
                s->used=0;
            }
            continue;
        }

        /* 已匹配AA55：正文里的AA也是普通数据，不重新找帧头。 */
        s->buffer[s->used]=byte;
        s->used++;
        if (s->used==sizeof(s->buffer)) {
            struct Measurement measurement={0};
            enum ParseResult result=parse_v1(s->buffer,sizeof(s->buffer),
                                             s->used,&measurement);
            if (result==PARSE_OK) {
                s->frames_ok++;
                s->last=measurement;
                printf("accepted: device=%u seq=%u temperature=%.1f status=%u\n",
                       (unsigned int)measurement.device_id,
                       (unsigned int)measurement.sequence,
                       measurement.temperature_tenths/10.0,
                       (unsigned int)measurement.status);
            } else {
                s->frames_dropped++;
                printf("drop candidate: parse_result=%d\n", (int)result);
            }
            /* 本版丢弃整个候选，不扫描候选内部的潜在帧头。 */
            s->used=0;
        }
    }
    return 0;
}

struct StreamCase {
    const char *name;
    const unsigned char *data;
    size_t length;
    size_t expected_ok;
    size_t expected_dropped;
    size_t expected_pending;
    int32_t expected_last_temperature;
};
int main(void)
{
    const unsigned char positive[]={0xAA,0x55,1,3,1,0,1,0,0xFD,0,0xF8,0xE6};
    const unsigned char overlap[]={0xBB,0xAA,0xAA,0x55,1,3,1,0,1,0,0xFD,0,0xF8,0xE6};
    const unsigned char two_frames[]={
        0xAA,0x55,1,3,1,0,1,0,0xFD,0,0xF8,0xE6,
        0xAA,0x55,1,3,1,0,1,0xFF,0xCB,0,0x98,0xB6};
    const unsigned char bad_then_good[]={
        0xAA,0x55,1,3,1,0,1,0xFF,0xCB,0,0x98,0xB7,
        0xAA,0x55,1,3,1,0,1,0,0xFD,0,0xF8,0xE6};
    const unsigned char partial[]={0xAA,0x55,1};
    const struct StreamCase tests[]={
        {"positive",positive,sizeof(positive),1,0,0,253},
        {"noise_overlap",overlap,sizeof(overlap),1,0,0,253},
        {"two_frames",two_frames,sizeof(two_frames),2,0,0,-53},
        {"bad_then_good",bad_then_good,sizeof(bad_then_good),1,1,0,253},
        {"partial",partial,sizeof(partial),0,0,3,0}
    };
    const size_t batch_sizes[]={1,4,64};
    size_t failed=0;
    size_t total=0;
    for (size_t c=0; c<sizeof(tests)/sizeof(tests[0]); c++) {
        for (size_t b=0; b<sizeof(batch_sizes)/sizeof(batch_sizes[0]); b++) {
            struct V1Stream stream={0};
            size_t offset=0;
            int passed=1;
            printf("case=%s batch_max=%zu\n",tests[c].name,batch_sizes[b]);
            while (offset<tests[c].length) {
                size_t n=tests[c].length-offset;
                if (n>batch_sizes[b]) n=batch_sizes[b];
                if (feed_v1(&stream,&tests[c].data[offset],n)!=0) {
                    passed=0;
                    break;
                }
                offset+=n;
            }
            passed=passed && stream.frames_ok==tests[c].expected_ok
                   && stream.frames_dropped==tests[c].expected_dropped
                   && stream.used==tests[c].expected_pending;
            if (tests[c].expected_ok!=0) {
                passed=passed && stream.last.device_id==1 && stream.last.sequence==1
                       && stream.last.status==0
                       && stream.last.temperature_tenths==tests[c].expected_last_temperature;
            }
            if (stream.used!=0) {
                /* 本例的残留必须保持原样，不仅检查长度。 */
                for (size_t i=0; i<stream.used; i++)
                    passed=passed && stream.buffer[i]==partial[i];
            }
            printf("%s: ok=%zu dropped=%zu pending=%zu\n",
                   passed?"PASS":"FAIL",stream.frames_ok,stream.frames_dropped,stream.used);
            total++;
            if (!passed) failed++;
        }
    }
    printf("summary: total=%zu, failed=%zu\n",total,failed);
    return failed!=0;
}
