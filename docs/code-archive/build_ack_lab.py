from pathlib import Path
from contextlib import closing
import zipfile, subprocess, sys, socket, tempfile, sqlite3
root = Path(__file__).resolve().parent
out = root / 'ack-lab-reference'
out.mkdir(exist_ok=True)
server = '''import socket
import sqlite3
import sys

# 实验协议：DATA 消息ID 设备号 序号 温度整数 状态\\n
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
                    if b == b"\\n":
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
                conn.sendall(("ACK " + mid + "\\n").encode("ascii"))
                print("sent: ACK", mid, flush=True)

if __name__ == "__main__":
    try:
        main()
    except (OSError, sqlite3.Error, ValueError) as exc:
        print("receiver error:", exc, file=sys.stderr)
        sys.exit(1)
'''
client = (root / 'tcp_channel_client_reference.c').read_text(encoding='utf-8')
client = client.replace('"HELLO\\n"', '"DATA lab-001 1 3 -53 0\\n"')
client = client.replace('printf("sent: HELLO\\n");', 'printf("sent: DATA lab-001 1 3 -53 0\\n");')
client = client.replace('const char expected[] = "RECEIVED";', 'const char expected[] = "ACK lab-001";')
client = client.replace('/* Linux教学参考：TCP通道探针，不读写数据库，不处理业务ACK。 */', '/* 固定测试消息：核对匹配ACK，不修改网关本地记录状态。 */')
for name, content in {'ack_receiver.py':server, 'ack_client.c':client}.items():
    (out/name).write_text(content, encoding='utf-8', newline='\n')
# 真正运行接收端，用独立socket探针验证提交、重复、冲突。
with tempfile.TemporaryDirectory() as tmp:
    dbpath = str(Path(tmp)/'receiver.db')
    for message, expected_exit, expected_reply in [
        (b'DATA lab-001 1 3 -53 0\n',0,b'ACK lab-001\n'),
        (b'DATA lab-001 1 3 -53 0\n',0,b'ACK lab-001\n'),
        (b'DATA lab-001 1 3 253 0\n',1,b'')]:
        p = subprocess.Popen([sys.executable,str(out/'ack_receiver.py'),dbpath,'0'], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        line = p.stdout.readline()
        port = int(line.split(':')[1])
        with socket.create_connection(('127.0.0.1',port),timeout=5) as sock:
            sock.sendall(message)
            chunks = []
            while True:
                b = sock.recv(64)
                if not b: break
                chunks.append(b)
        stdout, stderr = p.communicate(timeout=10)
        reply = b''.join(chunks)
        assert p.returncode == expected_exit and reply == expected_reply, (stdout,stderr,reply)
        with closing(sqlite3.connect(dbpath)) as db:
            rows = db.execute('SELECT * FROM received').fetchall()
        assert rows == [('lab-001',1,3,-53,0)], rows
        print('PASS:', message.decode().strip(), 'reply=',repr(reply),'exit=',p.returncode,'rows=',rows)
with zipfile.ZipFile(root/'ack-lab-reference.zip','w',zipfile.ZIP_DEFLATED) as z:
    for name in ['ack_receiver.py','ack_client.c']:
        z.write(out/name,name)
with zipfile.ZipFile(root/'ack-lab-reference.zip') as z:
    assert z.testzip() is None
print('ZIP verified. Python receiver tested. Linux C client awaits Ubuntu build/run.')
