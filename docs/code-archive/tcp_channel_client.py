"""一次性通道探针：不读取或修改数据库。"""
import socket
import sys
from tcp_channel_server import read_line


def main():
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 9000
    with socket.create_connection(("127.0.0.1", port), timeout=10) as conn:
        conn.sendall(b"HELLO\n")
        print("sent: HELLO", flush=True)
        reply = read_line(conn)
        if reply != b"RECEIVED":
            raise RuntimeError("回复与通道实验约定不一致")
        print("reply:", reply.decode("ascii"), flush=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError, ValueError) as exc:
        print("client error:", exc, file=sys.stderr)
        sys.exit(1)
