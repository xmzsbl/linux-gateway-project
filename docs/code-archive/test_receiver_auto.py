"""Test the real receiver using an isolated temporary database and OS ports."""
import subprocess
import sys
import socket
import sqlite3
import tempfile
import queue
import threading
from pathlib import Path

receiver = Path(__file__).resolve().with_name('ack_receiver_fault.py')

def exchange(db, message, drop=False):
    args = [sys.executable, '-u', str(receiver), str(db), '0']
    if drop:
        args.append('drop-ack')
    p = subprocess.Popen(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    lines = queue.Queue()
    def collect():
        for line in p.stdout:
            lines.put(line)
        lines.put(None)
    reader = threading.Thread(target=collect, daemon=True)
    reader.start()
    try:
        first = lines.get(timeout=10)
        if not first or not first.startswith('listening:'):
            raise AssertionError(f'receiver startup failed: {first}')
        port = int(first.split(':')[1])
        with socket.create_connection(('127.0.0.1', port), timeout=5) as conn:
            conn.settimeout(5)
            conn.sendall(message.encode('ascii') + b'\n')
            reply = bytearray()
            while not reply.endswith(b'\n'):
                chunk = conn.recv(128)
                if not chunk:
                    break
                reply.extend(chunk)
                if len(reply) > 128:
                    raise AssertionError('oversized reply')
        code = p.wait(timeout=10)
        reader.join(timeout=2)
        return bytes(reply), code
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()
        reader.join(timeout=2)
        p.stdout.close()

def rows(db):
    conn = sqlite3.connect(db)
    try:
        return conn.execute('SELECT * FROM received ORDER BY message_id').fetchall()
    finally:
        conn.close()

def main():
    if not receiver.is_file():
        raise FileNotFoundError(receiver)
    with tempfile.TemporaryDirectory(prefix='gateway-receiver-test-') as tmp:
        db = Path(tmp) / 'receiver.db'
        msg = 'DATA auto-001 1 3 -53 0'
        assert exchange(db, msg) == (b'ACK auto-001\n', 0)
        expected = [('auto-001', 1, 3, -53, 0)]
        assert rows(db) == expected
        print('PASS: commit before ACK; fields read back')
        assert exchange(db, msg) == (b'ACK auto-001\n', 0)
        assert rows(db) == expected
        print('PASS: duplicate ID and content stored once')
        reply, code = exchange(db, 'DATA auto-001 1 3 253 0')
        assert reply == b'' and code != 0
        assert rows(db) == expected
        print('PASS: conflicting content rejected; old record preserved')
        assert exchange(db, 'DATA auto-002 1 4 253 1', True) == (b'', 0)
        expected.append(('auto-002', 1, 4, 253, 1))
        assert rows(db) == expected
        print('PASS: dropped ACK still leaves committed record')
        assert exchange(db, 'DATA auto-002 1 4 253 1') == (b'ACK auto-002\n', 0)
        assert rows(db) == expected
        print('PASS: resend after lost ACK does not duplicate record')
    print('receiver tests: ALL PASS (project databases untouched)')

if __name__ == '__main__':
    main()
