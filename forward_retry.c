/* 单进程、每次发送一条pending；匹配ACK后提交本地confirmed。 */
#include <stdio.h>
#include <sqlite3.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>

static int send_record(const char *message, const char *expected)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return 1;
    }
    int exit_status = 1;

    /* 为本实验的阻塞网络操作设置等待限制；不是完整业务总期限。 */
    struct timeval timeout = { .tv_sec = 5, .tv_usec = 0 };
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == -1 ||
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1) {
        perror("setsockopt");
        goto cleanup;
    }

    struct sockaddr_in server = {0};
    server.sin_family = AF_INET;
    server.sin_port = htons(9000);
    if (inet_pton(AF_INET, "127.0.0.1", &server.sin_addr) != 1) {
        fprintf(stderr, "invalid server address\n");
        goto cleanup;
    }
    if (connect(fd, (struct sockaddr *)&server, sizeof(server)) == -1) {
        perror("connect");
        goto cleanup;
    }
    printf("connected: 127.0.0.1:9000\n");

    size_t sent = 0;
    size_t length = strlen(message); /* 不发送C字符串末尾的零字节 */
    while (sent < length) {
        /* Linux MSG_NOSIGNAL：对方关闭时返回错误，不让SIGPIPE直接终止程序。 */
        ssize_t n = send(fd, message + sent, length - sent, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("send");
            goto cleanup;
        }
        if (n == 0) {
            fprintf(stderr, "send: no progress\n");
            goto cleanup;
        }
        sent += (size_t)n;
    }
    printf("sent: %s", message);

    char reply[64];
    size_t used = 0;
    for (;;) {
        char byte;
        ssize_t n = recv(fd, &byte, 1, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("recv");
            goto cleanup;
        }
        if (n == 0) {
            fprintf(stderr, "recv: connection closed before newline\n");
            goto cleanup;
        }
        if (byte == '\n') break;
        if (used >= sizeof(reply) - 1) {
            fprintf(stderr, "recv: reply too long\n");
            goto cleanup;
        }
        reply[used++] = byte;
    }
    reply[used] = '\0';
    /* 同时比较长度及字节，避免中间零字节掩盖额外内容。 */
    if (used != strlen(expected) ||
        memcmp(reply, expected, strlen(expected)) != 0) {
        fprintf(stderr, "recv: unexpected reply\n");
        goto cleanup;
    }
    printf("reply: %s\n", reply);
    exit_status = 0;

cleanup:
    if (close(fd) == -1) {
        perror("close");
        exit_status = 1;
    }
    return exit_status;
}

/* SQL辅助：固定SQL，不拼接外部输入。 */
static int exec_sql(sqlite3 *db, const char *sql)
{
    if (sqlite3_exec(db, sql, NULL, NULL, NULL) != SQLITE_OK) {
        fprintf(stderr, "database: %s\n", sqlite3_errmsg(db));
        return 1;
    }
    return 0;
}

static int forward_once_main(int argc, char **argv)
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

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s DATABASE\n", argv[0]);
        return 1;
    }
    for (int attempt = 1; attempt <= 10; attempt++) {
        printf("attempt: %d/10\n", attempt);
        fflush(stdout);
        if (forward_once_main(argc, argv) == 0) return 0;
        if (attempt < 10) {
            fprintf(stderr, "retry: wait 2 seconds\n");
            sleep(2);
        }
    }
    fprintf(stderr, "retry exhausted: stop; unconfirmed records remain pending\n");
    return 1;
}
