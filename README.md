# Linux C 数据采集与可靠转发教学原型

使用 PTY 模拟设备，在 Linux 上完成 **字节流解析 → SQLite 本地保存 → TCP 转发 → 接收端提交 → ACK 确认**。重点是协议解析、持久化与故障恢复，不依赖硬件，也不是生产级网关。

## 数据流与模块

```text
pty_v1_sender.py（模拟设备）
  ↓ PTY字节流
pty_v1_storage_gateway.c
  ├─ v1_protocol.c/.h：拼帧、格式/CRC/状态检查
  └─ measurement_store.c/.h：每条合法测量入库
  ↓ gateway_storage_lab.db，pending
forward_retry.c（或 forward_once.c）
  ↓ TCP / 固定消息编号
ack_receiver_fault.py
  ↓ receiver_lab.db 提交成功、同号同内容去重
  └─ ACK → 本地对应记录改为 confirmed
```

接收和转发是独立程序。转发程序成功确认一条就退出，不会后台常驻或自动排空全部积压。设备 sequence 不是全局消息编号；重发必须沿用持久化的 message_id。

## 环境

目标：Ubuntu/Linux，GCC、make、Python 3、SQLite CLI 和 SQLite 开发库。若缺依赖，可自行确认后安装：

```bash
sudo apt update
sudo apt install build-essential python3 sqlite3 libsqlite3-dev
```

进入本仓库根目录执行后续命令。Windows 仅用于编辑/归档；PTY 和 POSIX 网络入口需要 Linux。

## 一键构建与现有自动测试

```bash
bash run_checks.sh
echo $?
```

覆盖旧协议与 V1 解析、待发送限额、接收端正常/重复/冲突/丢 ACK 故障。脚本还编译两个转发程序。测试使用临时或内存数据库，不修改演示数据库。成功输出 `ALL CHECKS PASSED`（这是输出，不是命令）。

**自动化不覆盖全部 PTY 和 C 转发器端到端故障路径**，这些路径在学习过程中手动验收。发布副本本次验证范围见 [验证报告](docs/发布验证.md)。

## 第一次运行：创建空数据库

仅对不存在的新文件运行；如果已有数据库，不要重复执行，不要删除原记录来“修复”报错。

```bash
sqlite3 -bail gateway_storage_lab.db < schema.sql
sqlite3 -bail gateway_storage_lab.db < pending_limit.sql
```

`schema.sql` 只创建表，不插入演示数据。`pending_limit.sql` 添加待发送上限规则。接收端数据库由接收端自动创建，消息编号映射表由转发程序创建。

## 手动演示

### 1. 采集并保存

终端 A：

```bash
python3 pty_v1_sender.py
```

记下本次 PTY 路径，先不要按回车。终端 B 使用 A 实际输出的路径（下面仅为示例）：

```bash
./pty_v1_storage_gateway /dev/pts/1 gateway_storage_lab.db
```

B 打开成功后，在 A 回车发送；B 处理完后再在 A 回车关闭模拟器。默认一条正温度、一条坏 CRC、一条负温度：应新增两条合法记录，坏 CRC 不入库。程序每运行一次都会追加新记录。

```bash
sqlite3 -readonly -header -column gateway_storage_lab.db "SELECT * FROM measurements;"
```

### 2. 转发一条记录

终端 A，等待显示 listening：

```bash
python3 ack_receiver_fault.py receiver_lab.db 9000
```

终端 B：

```bash
./forward_retry gateway_storage_lab.db
```

接收端处理一次连接后退出。发送端最多尝试 10 次，失败后等 2 秒。只运行一个发送进程。

### 3. 独立查账

```bash
sqlite3 -readonly -header -column gateway_storage_lab.db "SELECT m.id,o.message_id,m.delivery_state FROM measurements m LEFT JOIN gateway_outbox o ON o.measurement_id=m.id ORDER BY m.id;"
sqlite3 -readonly -header -column receiver_lab.db "SELECT * FROM received;"
```

按 message_id 和字段对应检查，不能只看成功日志。接收端提交成功后才能 ACK，网关收到匹配 ACK 后才能 confirmed。

## 故障复现

- **丢 ACK**：A 使用 `python3 ack_receiver_fault.py receiver_lab.db 9000 drop-ack`；B 转发后应保留 pending。A 正常启动后再发送同一记录，接收端去重再回 ACK。本地确认，远端仍只有一条。
- **断线重试**：先运行 B，在其重试耗尽之前启动 A；观察同一进程恢复。耗尽退出非零，未确认记录保留。
- **半帧超时**：在模拟器副本中将 `time.sleep(1)` 改成 `time.sleep(5)`，先到的 AA 超时，其余迟到不能补原帧；最后完整负温度帧仍能入库。
- **端口占用**：快速重启曾遇到 `Address already in use`。先用 `ss -ltnp 'sport = :9000'` 检查，不盲目终止未知进程。该问题未作为本次整理中的功能修复。

## 仓库布局与复习入口

- 根目录 `.c/.h`：可构建的共享模块、设备入口、解析测试及转发器。
- 根目录 `.py/.sql/.sh`：模拟器、接收端、自动测试、初始化和构建检查。
- [协议规格](docs/protocol_v1.md)：固定 V1 格式；实现与当前验收以 README/验证报告为准。
- `docs/code-archive/`：教学演进、参考源码及原始参考包，不参与根目录构建。不是全部独立可编译程序，不应递归编译所有 `.c`。
- [来源与贡献](docs/来源与贡献.md)：参考来源、发布整理改动和个人参与边界。

## 已知限制

- 教学原型；单设备、单发送进程、单条在途。不得修改已映射记录内容或删除复用主键，不支持并发发送器保证。
- 至少一次尝试发送配合接收端去重，不声称网络恰好一次投递。
- pending 上限为 1000，只拦 INSERT；满额拒绝新数据并可能造成新测量丢失，不是无损背压。不限制磁盘大小，已确认记录不自动清理，人工 UPDATE 可绕过规则。
- SQLite 已验证提交后重开及进程重启恢复，不代表任意断电、磁盘损坏或所有崩溃位置都已验收。
- V1 固定 12 字节，坏候选整段丢弃，不保证任意错位恢复。CRC 不是加密或身份认证。
- 无 TLS/鉴权/高并发保障；不要直接暴露到公网。PTY 不替代真实串口电气验证。
