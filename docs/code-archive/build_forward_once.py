from pathlib import Path
import zipfile, sqlite3
root = Path(__file__).resolve().parent
out = root / 'forward-once-reference'
out.mkdir(exist_ok=True)
src = (root/'tcp_channel_client_reference.c').read_text(encoding='utf-8')
src = src.replace('int main(void)', 'static int send_record(const char *message, const char *expected)')
src = src.replace('    const char message[] = "HELLO\\n";\n', '')
src = src.replace('sizeof(message) - 1', 'strlen(message)')
src = src.replace('printf("sent: HELLO\\n");', 'printf("sent: %s", message);')
src = src.replace('    const char expected[] = "RECEIVED";\n', '')
src = src.replace('sizeof(expected) - 1', 'strlen(expected)')
src = src.replace('#include <stdio.h>', '#include <stdio.h>\n#include <sqlite3.h>')
src = src.replace('/* Linux教学参考：TCP通道探针，不读写数据库，不处理业务ACK。 */', '/* 单进程、每次发送一条pending；匹配ACK后提交本地confirmed。 */')
main = r'''
/* SQL辅助：固定SQL，不拼接外部输入。 */
static int exec_sql(sqlite3 *db, const char *sql)
{
    if (sqlite3_exec(db, sql, NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "database: %s\n", sqlite3_errmsg(db));
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s DATABASE\n", argv[0]);
        return 1;
    }
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    int status = 1;
    int rc = sqlite3_open_v2(argv[1], &db, SQLITE_OPEN_READWRITE, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "open: %s\n", db ? sqlite3_errmsg(db) : sqlite3_errstr(rc));
        goto done;
    }
    if (sqlite3_busy_timeout(db, 5000) != SQLITE_OK) goto db_error;
    /* 给每条本地记录持久保存一个随机消息ID；重试沿用它。
       实验限制：不删除/复用原记录id，不修改已进入发送流程的测量字段。 */
    if (exec_sql(db,
        "CREATE TABLE IF NOT EXISTS gateway_outbox ("
        "measurement_id INTEGER PRIMARY KEY, message_id TEXT UNIQUE NOT NULL);")) goto done;
    if (exec_sql(db, "BEGIN IMMEDIATE;")) goto done;
    if (exec_sql(db,
        "INSERT INTO gateway_outbox(measurement_id,message_id) "
        "SELECT id, lower(hex(randomblob(16))) FROM measurements "
        "WHERE delivery_state='pending' AND NOT EXISTS "
        "(SELECT 1 FROM gateway_outbox WHERE measurement_id=measurements.id) "
        "ORDER BY id LIMIT 1;")) goto done;
    if (exec_sql(db, "COMMIT;")) goto done;

    const char *query =
        "SELECT m.id,o.message_id,m.device_id,m.sequence,m.temperature_tenths,m.status "
        "FROM measurements m JOIN gateway_outbox o ON o.measurement_id=m.id "
        "WHERE m.delivery_state='pending' ORDER BY m.id LIMIT 1;";
    rc = sqlite3_prepare_v2(db, query, -1, &stmt, NULL);
    if (rc != SQLITE_OK) goto db_error;
    rc = sqlite3_step(stmt);
    if (rc == SQLITE_DONE) {
        puts("no pending records");
        status = 0;
        goto done;
    }
    if (rc != SQLITE_ROW) goto db_error;
    sqlite3_int64 id = sqlite3_column_int64(stmt, 0);
    const unsigned char *raw_id = sqlite3_column_text(stmt, 1);
    if (!raw_id || sqlite3_column_bytes(stmt, 1) != 32) {
        fprintf(stderr, "invalid persisted message id\n");
        goto done;
    }
    char mid[33];
    memcpy(mid, raw_id, 32);
    mid[32] = '\0';
    for (size_t i = 0; i < 32; i++) {
        if (!((mid[i] >= '0' && mid[i] <= '9') || (mid[i] >= 'a' && mid[i] <= 'f'))) {
            fprintf(stderr, "invalid message id characters\n");
            goto done;
        }
    }
    int device = sqlite3_column_int(stmt, 2);
    int seq = sqlite3_column_int(stmt, 3);
    int temp = sqlite3_column_int(stmt, 4);
    int state = sqlite3_column_int(stmt, 5);
    rc = sqlite3_finalize(stmt);
    stmt = NULL;
    if (rc != SQLITE_OK) goto db_error;

    char message[128], expected[64];
    int n = snprintf(message, sizeof(message), "DATA %s %d %d %d %d\n", mid, device, seq, temp, state);
    if (n < 0 || (size_t)n >= sizeof(message)) goto done;
    n = snprintf(expected, sizeof(expected), "ACK %s", mid);
    if (n < 0 || (size_t)n >= sizeof(expected)) goto done;
    printf("pending: local_id=%lld message_id=%s\n", (long long)id, mid);
    /* 网络期间不持有数据库写事务。失败保持pending，下次沿用消息ID。 */
    if (send_record(message, expected) != 0) {
        fprintf(stderr, "not confirmed: keep pending\n");
        goto done;
    }
    rc = sqlite3_prepare_v2(db,
        "UPDATE measurements SET delivery_state='confirmed' "
        "WHERE id=? AND delivery_state='pending';", -1, &stmt, NULL);
    if (rc != SQLITE_OK) goto db_error;
    if (sqlite3_bind_int64(stmt, 1, id) != SQLITE_OK) goto db_error;
    if (sqlite3_step(stmt) != SQLITE_DONE) goto db_error;
    if (sqlite3_changes(db) != 1) {
        fprintf(stderr, "confirmation update did not change exactly one row\n");
        goto done;
    }
    rc = sqlite3_finalize(stmt);
    stmt = NULL;
    if (rc != SQLITE_OK) goto db_error;
    printf("confirmed: local_id=%lld\n", (long long)id);
    status = 0;
    goto done;
db_error:
    fprintf(stderr, "database: %s\n", sqlite3_errmsg(db));
done:
    if (stmt && sqlite3_finalize(stmt) != SQLITE_OK) status = 1;
    if (db) {
        if (!sqlite3_get_autocommit(db)) exec_sql(db, "ROLLBACK;");
        if (sqlite3_close(db) != SQLITE_OK) status = 1;
    }
    return status;
}
'''
(out/'forward_once.c').write_text(src+main,encoding='utf-8',newline='\n')
receiver=(root/'ack-lab-reference'/'ack_receiver.py').read_text(encoding='utf-8')
(out/'ack_receiver.py').write_text(receiver,encoding='utf-8',newline='\n')
# 独立验证SQL状态流程，不将它冒充C运行。
db=sqlite3.connect(':memory:')
db.executescript("CREATE TABLE measurements(id INTEGER PRIMARY KEY,device_id INTEGER,sequence INTEGER,temperature_tenths INTEGER,status INTEGER,delivery_state TEXT); INSERT INTO measurements VALUES(1,1,1,253,0,'pending'),(2,1,1,-53,0,'pending'); CREATE TABLE gateway_outbox(measurement_id INTEGER PRIMARY KEY,message_id TEXT UNIQUE NOT NULL);")
assign="INSERT INTO gateway_outbox SELECT id,lower(hex(randomblob(16))) FROM measurements WHERE delivery_state='pending' AND NOT EXISTS(SELECT 1 FROM gateway_outbox WHERE measurement_id=measurements.id) ORDER BY id LIMIT 1"
db.execute(assign); db.commit()
first=db.execute('SELECT message_id FROM gateway_outbox WHERE measurement_id=1').fetchone()[0]
db.execute(assign); db.commit()
assert db.execute('SELECT message_id FROM gateway_outbox WHERE measurement_id=1').fetchone()[0]==first
assert db.execute('SELECT delivery_state FROM measurements WHERE id=1').fetchone()[0]=='pending'
db.execute("UPDATE measurements SET delivery_state='confirmed' WHERE id=? AND delivery_state='pending'",(1,)); db.commit()
assert db.execute('SELECT id,delivery_state FROM measurements ORDER BY id').fetchall()==[(1,'confirmed'),(2,'pending')]
db.close()
print('PASS: SQL stable message ID, pending retained before ACK, targeted confirmation.')
with zipfile.ZipFile(root/'forward-once-reference.zip','w',zipfile.ZIP_DEFLATED) as z:
    for name in ['forward_once.c','ack_receiver.py']: z.write(out/name,name)
with zipfile.ZipFile(root/'forward-once-reference.zip') as z: assert z.testzip() is None
print('ZIP verified. Linux C compile/end-to-end still awaits Ubuntu.')
