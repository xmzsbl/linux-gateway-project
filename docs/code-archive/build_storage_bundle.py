from pathlib import Path
import zipfile
root = Path(__file__).resolve().parent
out = root / 'storage-integration-reference'
out.mkdir(exist_ok=True)
with zipfile.ZipFile(root / 'v1-integration-reference.zip') as z:
    gateway = '\n'.join(line for line in z.read('pty_v1_gateway.c').decode().splitlines() if line.strip()) + '\n'
ref = (root / 'sqlite_measurement_demo_reference.c').read_text(encoding='utf-8')
func = ref[ref.index('/* 保存'):ref.index('\nint main(void)')]
func = func.replace('static int save_measurement', 'int save_measurement')
header = '''#ifndef MEASUREMENT_STORE_H
#define MEASUREMENT_STORE_H
#include <sqlite3.h>
#include "v1_protocol.h"
/* 借用连接和测量单；本函数只释放自己准备的SQL语句。 */
int save_measurement(sqlite3 *db, const struct Measurement *m);
#endif
'''
store = '#include <stdio.h>\n#include "measurement_store.h"\n\n' + func + '\n'
def change(old, new):
    global gateway
    assert gateway.count(old) == 1, old
    gateway = gateway.replace(old, new)
change('#include "v1_protocol.h"', '#include "v1_protocol.h"\n#include "measurement_store.h"')
change('if (argc != 2)', 'if (argc != 3)')
change('Usage: %s DEVICE\\n', 'Usage: %s DEVICE DATABASE\\n')
change('    printf("opened raw: %s\\n", argv[1]);', '''    /* 使用已有实验库，不自动创建空库。 */
    sqlite3 *db = NULL;
    int db_rc = sqlite3_open_v2(argv[2], &db, SQLITE_OPEN_READWRITE, NULL);
    if (db_rc != SQLITE_OK) {
        fprintf(stderr, "database open: %s\\n",
                db != NULL ? sqlite3_errmsg(db) : sqlite3_errstr(db_rc));
        if (db != NULL) sqlite3_close(db);
        close(fd);
        return 1;
    }
    printf("opened raw: %s\\n", argv[1]);
    printf("database: %s\\n", argv[2]);
    size_t saved = 0;''')
change('                int result = feed_v1(&stream, &buffer[i], 1);', '''                /* 记住喂入前的成功帧数，喂入后看是否刚完成一帧。 */
                size_t before = stream.frames_ok;
                int result = feed_v1(&stream, &buffer[i], 1);''')
needle = '                /* 针对当前V1解析器：逐字节处理后used=1，'
change(needle, '''                /* 每次只喂一个字节，最多完成一帧，因此last此刻不会漏中间帧。 */
                if (stream.frames_ok != before) {
                    if (save_measurement(db, &stream.last) != 0) {
                        fprintf(stderr, "storage failed: accepted frame NOT confirmed saved\\n");
                        exit_status = 1;
                        break;
                    }
                    saved++;
                    printf("stored: id=%lld seq=%u\\n",
                           (long long)sqlite3_last_insert_rowid(db),
                           (unsigned int)stream.last.sequence);
                }
''' + needle)
change('    if (close(fd) == -1) {', '''    printf("storage stats: saved=%zu\\n", saved);
    db_rc = sqlite3_close(db);
    if (db_rc != SQLITE_OK) {
        fprintf(stderr, "database close: %s\\n", sqlite3_errstr(db_rc));
        exit_status = 1;
    }
    if (close(fd) == -1) {''')
gateway = gateway.replace('/* V1 PTY入口参考：保留旧网关，本文件待Ubuntu联调。 */', '/* 存储集成教学参考：Linux编译与PTY运行待用户验收。 */')
files = {'measurement_store.h': header, 'measurement_store.c': store, 'pty_v1_storage_gateway.c': gateway}
for name, text in files.items():
    (out / name).write_text(text, encoding='utf-8', newline='\n')
archive = root / 'storage-integration-reference.zip'
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
    for name in files:
        z.write(out / name, name)
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None
    assert set(z.namelist()) == set(files)
    for name, text in files.items():
        assert z.read(name).decode() == text
assert 'static int save_measurement' not in store
assert gateway.count('save_measurement(db, &stream.last)') == 1
print('Generated and archive-verified:', ', '.join(files))
print('C compilation and Linux PTY integration NOT tested locally.')
