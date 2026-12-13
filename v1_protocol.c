#include <stdio.h>
#include "v1_protocol.h"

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
enum ParseResult parse_v1(const unsigned char *data, size_t capacity,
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



/* 返回0：本批处理完成，可有半帧，也可丢弃过坏帧。
 * 返回1：参数或内部状态错误；不是parse_v1的报文错误码。
 */
int feed_v1(struct V1Stream *s, const unsigned char *data, size_t length)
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

