from pathlib import Path
import subprocess, sys, socket, tempfile, sqlite3
from contextlib import closing
root = Path(__file__).resolve().parent
src = (root/'ack-lab-reference'/'ack_receiver.py').read_text(encoding='utf-8')
needle = '                conn.sendall(("ACK " + mid + "\\n").encode("ascii"))'
assert src.count(needle) == 1
src = src.replace(needle, '''                # 故障注入：数据已提交，但主动关闭连接，不发送ACK。
                if len(sys.argv) > 3 and sys.argv[3] == "drop-ack":
                    print("INJECT: committed, close WITHOUT ACK", flush=True)
                    return
''' + needle)
path = root/'ack_receiver_fault.py'
path.write_text(src, encoding='utf-8', newline='\n')
with tempfile.TemporaryDirectory() as tmp:
    dbpath = str(Path(tmp)/'test.db')
    for drop in [True, False]:
        args = [sys.executable,str(path),dbpath,'0'] + (['drop-ack'] if drop else [])
        p = subprocess.Popen(args,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
        port = int(p.stdout.readline().split(':')[1])
        with socket.create_connection(('127.0.0.1',port),timeout=5) as s:
            s.sendall(b'DATA fault-test-001 1 1 -53 0\n')
            reply = b''
            while True:
                block=s.recv(64)
                if not block: break
                reply+=block
        out,err=p.communicate(timeout=10)
        assert p.returncode==0,(out,err)
        assert reply==(b'' if drop else b'ACK fault-test-001\n'),reply
        with closing(sqlite3.connect(dbpath)) as db:
            rows=db.execute('SELECT * FROM received').fetchall()
        assert rows==[('fault-test-001',1,1,-53,0)],rows
        print('PASS', 'drop-ack' if drop else 'retry', repr(reply), rows)
        print(out)
print('Receiver injection/retry tested. C sender fault path awaits Ubuntu.')
