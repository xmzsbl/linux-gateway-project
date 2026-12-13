#include <stdio.h>
#include "v1_protocol.h"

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
