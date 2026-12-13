"""TCP通道实验：只接收和回复，不写数据库，不发送业务ACK。"""
import socket
import sys


def read_line(sock):
    data = bytearray()
    while len(data) < 64:
        byte = sock.recv(1)
        if not byte:
            raise RuntimeError("连接在完整消息到达前关闭")
        if byte == b"\n":
            return bytes(data)
        data.extend(byte)
    raise RuntimeError("消息过长")


def main():
    # 默认9000；本机自动验证时允许传0，由系统分配空闲端口。
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 9000
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.bind(("127.0.0.1", port))
        listener.listen(1)
        listener.settimeout(120)
        print("listening: 127.0.0.1:%d" % listener.getsockname()[1], flush=True)
        conn, address = listener.accept()
        with conn:
            conn.settimeout(10)
            print("connected:", address, flush=True)
            message = read_line(conn)
            if message != b"HELLO":
                raise RuntimeError("不是本实验约定的HELLO消息")
            print("received:", message.decode("ascii"), flush=True)
            conn.sendall(b"RECEIVED\n")
            print("replied: RECEIVED (not a database ACK)", flush=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, RuntimeError, ValueError) as exc:
        print("server error:", exc, file=sys.stderr)
        sys.exit(1)
