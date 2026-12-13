"""Assemble teaching files from preserved, tested references; never edit originals."""
from pathlib import Path
import zipfile
root = Path(__file__).resolve().parent
out = root / 'v1-integration-reference'
out.mkdir(exist_ok=True)
src = (root / 'v1_stream_demo_reference.c').read_text(encoding='utf-8')
start = src.index('struct Measurement {')
end = src.index('static uint16_t crc16_ibm3740')
sstart = src.index('struct V1Stream {')
send = src.index('\n};', sstart) + len('\n};')
header = '#ifndef V1_PROTOCOL_H\n#define V1_PROTOCOL_H\n#include <stdint.h>\n#include <stddef.h>\n\n' + src[start:end] + src[sstart:send] + '\n\nenum ParseResult parse_v1(const unsigned char *data, size_t capacity, size_t received, struct Measurement *out);\nint feed_v1(struct V1Stream *s, const unsigned char *data, size_t length);\n#endif\n'
core_end = src.index('struct StreamCase {')
core = '#include <stdio.h>\n#include "v1_protocol.h"\n\n' + src[end:sstart] + src[send:core_end]
core = core.replace('static enum ParseResult parse_v1(', 'enum ParseResult parse_v1(').replace('static int feed_v1(', 'int feed_v1(')
tests = '#include <stdio.h>\n#include "v1_protocol.h"\n\n' + src[core_end:]
pty = (root / 'pty_gateway_deadline_reference.c').read_text(encoding='utf-8')
pty = pty.replace('/* 教学参考：在用户V17基础上加入半帧总期限；尚待Ubuntu编译与实测。 */', '/* V1 PTY入口参考：保留旧网关，本文件待Ubuntu联调。 */')
pty = pty.replace('"gateway_parser.h"', '"v1_protocol.h"').replace('struct StreamBuffer', 'struct V1Stream').replace('feed_bytes(', 'feed_v1(')
pty = pty.replace('针对当前三字节解析器：逐字节处理后used=1，', '针对当前V1解析器：逐字节处理后used=1，').replace('表示新接收帧头或重同步保留了新的AA候选帧头。', '表示开始候选帧或重复AA替换为新的候选起点。').replace('used=2时不修改deadline', 'used在2至11之间时不修改deadline')
pty = pty.replace('dropped=%zu, skipped=%zu, pending=%zu', 'dropped=%zu, pending=%zu').replace('stream.frames_ok, stream.frames_dropped, stream.bytes_skipped,', 'stream.frames_ok, stream.frames_dropped,')
files = {'v1_protocol.h': header, 'v1_protocol.c': core, 'v1_stream_tests.c': tests, 'pty_v1_gateway.c': pty}
for name, text in files.items():
    (out / name).write_text(text, encoding='utf-8')
assert 'StreamBuffer' not in pty and 'bytes_skipped' not in pty
assert core.count('enum ParseResult parse_v1(') == 1
print('Generated:', ', '.join(files))
