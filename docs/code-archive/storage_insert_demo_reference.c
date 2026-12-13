/* 教学参考：向已有实验库插入一条记录，每运行一次都会新增一条。
 * 使用隐式事务（单条INSERT），不创建数据库或表；尚待用户Ubuntu验证。
 */
#include <stdio.h>
#include <sqlite3.h>

int main(void)
{
    sqlite3 *db = NULL;
    sqlite3_stmt *stmt = NULL;
    int exit_status = 1;
    sqlite3_int64 inserted_id = 0;

    /* 不带SQLITE_OPEN_CREATE，路径错误/文件不存在时不偷偷建新库。 */
    int rc = sqlite3_open_v2("gateway_storage_lab.db", &db,
                             SQLITE_OPEN_READWRITE, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "open: %s\n", db ? sqlite3_errmsg(db) : sqlite3_errstr(rc));
        goto cleanup;
    }

    const char *sql =
        "INSERT INTO measurements "
        "(device_id, sequence, temperature_tenths, status, delivery_state) "
        "VALUES (?, ?, ?, ?, ?);";

    rc = sqlite3_prepare_v2(db, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "prepare: %s\n", sqlite3_errmsg(db));
        goto cleanup;
    }

    /* 绑定参数编号从1开始；不是C数组的下标。 */
    rc = sqlite3_bind_int(stmt, 1, 1);
    if (rc == SQLITE_OK) rc = sqlite3_bind_int(stmt, 2, 2);
    if (rc == SQLITE_OK) rc = sqlite3_bind_int(stmt, 3, 253);
    if (rc == SQLITE_OK) rc = sqlite3_bind_int(stmt, 4, 0);
    if (rc == SQLITE_OK)
        rc = sqlite3_bind_text(stmt, 5, "pending", -1, SQLITE_STATIC);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "bind: %s\n", sqlite3_errmsg(db));
        goto cleanup;
    }

    rc = sqlite3_step(stmt);
    if (rc != SQLITE_DONE) {
        fprintf(stderr, "insert: %s\n", sqlite3_errmsg(db));
        goto cleanup;
    }
    inserted_id = sqlite3_last_insert_rowid(db);

    rc = sqlite3_finalize(stmt);
    stmt = NULL;
    if (rc != SQLITE_OK) {
        fprintf(stderr, "finalize: %s\n", sqlite3_errmsg(db));
        goto cleanup;
    }
    printf("inserted: id=%lld device=1 sequence=2 temperature_tenths=253 status=0 state=pending\n",
           (long long)inserted_id);
    exit_status = 0;

cleanup:
    /* 正常和错误路径都释放资源；不因中途return漏掉清理。 */
    if (stmt != NULL) {
        rc = sqlite3_finalize(stmt);
        if (rc != SQLITE_OK) exit_status = 1;
    }
    if (db != NULL) {
        rc = sqlite3_close(db);
        if (rc != SQLITE_OK) {
            fprintf(stderr, "close: %s\n", sqlite3_errstr(rc));
            exit_status = 1;
        }
    }
    return exit_status;
}
