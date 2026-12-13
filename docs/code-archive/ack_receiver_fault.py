import socket
import sqlite3
import sys

# 实验协议：DATA 消息ID 设备号 序号 温度整数 状态\n
# 只接一条消息，提交成功后回复ACK；不修改网关本地库。
def main():
    path = sys.argv[1] if len(sys.argv) > 1 else "receiver_lab.db"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 9000
    with sqlite3.connect(path, timeout=5) as db:
        db.execute("CREATE TABLE IF NOT EXISTS received (message_id TEXT PRIMARY KEY, device_id INTEGER NOT NULL, sequence INTEGER NOT NULL, temperature_tenths INTEGER NOT NULL, status INTEGER NOT NULL)")
        db.commit()
        with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
            listener.bind(("127.0.0.1", port))
            listener.listen(1)
            listener.settimeout(120)
            print("listening:", listener.getsockname()[1], flush=True)
            conn, _ = listener.accept()
            with conn:
                conn.settimeout(10)
                data = bytearray()
                while True:
                    b = conn.recv(1)
                    if not b:
                        raise ValueError("closed before newline")
                    if b == b"\n":
                        break
                    if len(data) >= 127:
                        raise ValueError("message too long")
                    data.extend(b)
                parts = data.decode("ascii").split()
                if len(parts) != 6 or parts[0] != "DATA":
                    raise ValueError("bad message")
                mid = parts[1]
                if not (1 <= len(mid) <= 40) or any(c not in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_" for c in mid):
                    raise ValueError("bad message id")
                values = tuple(int(x) for x in parts[2:])
                device, seq, temp, status = values
                if not (0 <= device <= 255 and 0 <= seq <= 65535 and -32768 <= temp <= 32767 and status in (0, 1)):
                    raise ValueError("bad fields")
                # 同一ID只能对应同一内容：重复确认不重复记账。
                db.execute("BEGIN IMMEDIATE")
                old = db.execute("SELECT device_id,sequence,temperature_tenths,status FROM received WHERE message_id=?", (mid,)).fetchone()
                if old is None:
                    db.execute("INSERT INTO received VALUES (?,?,?,?,?)", (mid, *values))
                elif old != values:
                    raise ValueError("message id conflict")
                db.commit()
                print("committed:", mid, "new" if old is None else "duplicate", flush=True)
                # 故障注入：数据已提交，但主动关闭连接，不发送ACK。
                if len(sys.argv) > 3 and sys.argv[3] == "drop-ack":
                    print("INJECT: committed, close WITHOUT ACK", flush=True)
                    return
                conn.sendall(("ACK " + mid + "\n").encode("ascii"))
                print("sent: ACK", mid, flush=True)

if __name__ == "__main__":
    try:
        main()
    except (OSError, sqlite3.Error, ValueError) as exc:
        print("receiver error:", exc, file=sys.stderr)
        sys.exit(1)
