# Linux C 数据采集与可靠转发实验

## 用途与当前状态
无硬件教学项目：模拟设备经 PTY 发送二进制测量帧，C 程序解析并保存到 SQLite；独立 C 转发程序发送待确认记录，Python 接收端提交数据库后返回对应 ACK。

当前是分阶段运行的实验程序，不是一个常驻、自动排空全部队列的生产服务。源码由教学参考辅助，用户已在 Ubuntu 运行并回交关键实验；不据此声称全部独立设计实现。

## 数据流和模块
```text
pty_v1_sender.py
  → PTY → pty_v1_storage_gateway.c
              ├─ v1_protocol.c/.h：拼帧、字段和CRC检查
              └─ measurement_store.c/.h：合法测量逐条入库
                       ↓ gateway_storage_lab.db（pending）
forward_once.c / forward_retry.c
  → TCP → ack_receiver_fault.py
              ↓ receiver_lab.db：提交与消息ID去重
              → 匹配ACK → 本地confirmed
```
一次read/recv不是一条完整消息。接收入口逐字节喂解析器，每完成一帧立即保存last，不能整批结束只保存最后一条。

## 环境与构建
已使用 VMware Ubuntu，GCC、make、Python 3、sqlite3、libsqlite3-dev。程序在同一 Ubuntu 内通过127.0.0.1通信。先进入所有源码所在目录：
```bash
cd ~/gateway_lab/test
bash run_checks.sh
```
脚本强制构建已有Makefile目标，另行编译forward_once与forward_retry，然后运行解析、待发送限额与接收端故障测试。任何步骤失败立即停止。编译会更新可执行文件；测试使用内存或临时数据库，不修改项目数据库。两个转发目标尚未整合进原Makefile，由脚本显式编译。

所需测试文件：test_pending_limit.py、pending_limit.sql、test_receiver_auto.py、ack_receiver_fault.py，以及现有解析测试源码和Makefile。此说明不是完整源码分发包；不能声称只有这份README即可重建。

## 已有数据库的手动演示
以下命令使用已建表的实验库，不负责首次初始化。运行会增加记录或修改发送状态。先退出相关程序并备份：
```bash
sqlite3 gateway_storage_lab.db ".backup gateway_demo_backup.db"
```
1. A运行`python3 pty_v1_sender.py`，记下实际PTY路径，暂不按回车。
2. B运行`./pty_v1_storage_gateway 实际PTY路径 gateway_storage_lab.db`。
3. A按回车发送，观察B解析与保存后，再在A按回车关闭。返回Shell后读取退出码。
4. A运行`python3 ack_receiver_fault.py receiver_lab.db 9000`，等待listening。
5. B运行`./forward_retry gateway_storage_lab.db`。成功确认一条后退出，不自动清空全部pending。
6. 独立查询两边数据库，以message_id和字段对应，不凭成功日志判断。
```bash
sqlite3 -readonly -header -column gateway_storage_lab.db "SELECT m.id,o.message_id,m.delivery_state FROM measurements m LEFT JOIN gateway_outbox o ON o.measurement_id=m.id ORDER BY m.id;"
sqlite3 -readonly -header -column receiver_lab.db "SELECT * FROM received;"
```
端口9000必须空闲；不擅自结束未知进程。接收端每次处理一条连接便退出，快速重启曾出现Address already in use；自动接收端测试改用系统分配端口，不代表正式监听问题已修复。

## 验收证据
用户Ubuntu已回交：V1解析回归；PTY正常入库/坏CRC拒绝/半帧超时后恢复；正常转发和匹配ACK；丢ACK后的同ID重发去重；重新启动发送程序后继续未确认记录；有限重试耗尽保持pending，以及同一进程重试后成功；pending限额测试和触发器安装读回；接收端自动故障测试通过。
统一run_checks.sh：用户已在Ubuntu回交完整运行日志，构建、解析回归、待发送限额和接收端故障测试均通过，最终ALL CHECKS PASSED，退出0。自动化不覆盖所有已手测功能，尤其PTY全链路、C转发器故障恢复尚非全自动。

## 数据安全与限制
- 应用层ACK在接收端提交成功后发送；send成功不是保存成功。
- 消息ID持久化，重发不换号；同ID同内容去重，同ID不同内容拒绝。设备sequence不是全局消息ID。
- 按至少一次尝试发送配合接收端去重，不宣称网络恰好一次投递。
- 单发送进程、每次一条在途；不修改已有测量内容，不删除复用本地主键，不并发运行多个转发器。
- forward_retry最多10次，失败间隔2秒；没有无限重试、后台常驻或全队列排空。
- 触发器只限制INSERT产生的pending积压为1000条。满额拒绝新写入、不删除旧记录；不限制数据库磁盘大小，也不防人工UPDATE绕过规则。已确认记录尚无归档清理机制。
- SQLite持久化已测正常退出后重开，不等于断电、磁盘满或进程任意位置崩溃都已验收。
- V1固定12字节，坏候选整段丢弃，不保证任意掉字节后的恢复。CRC不是加密或身份认证。
- 无TLS、鉴权、真实串口电气验证及高并发保障。PTY测试不替代实物串口验收。

## 结项与复习

用户在独立forward_retry_3.c及retry3_test.db中完成三次重试修改：输出1/3至3/3，前两次等待，耗尽退出1，符合预期。本轮作为教学原型结项，不追加生产化为结项门槛；个人概念复述曾需提示校准，复习入口为[我的复习总笔记](../Linux数据网关_复习总笔记.md)。

## 项目口述提示
我做的是Linux C数据网关实验：将分批收到的测量字节解析后持久化，再按稳定消息ID转发。接收端提交成功才回ACK，网关核对后改confirmed。我通过故障注入验证丢ACK重发不重复记账、连接失败自动重试、重启后继续待发送记录。当前为单进程/单条在途的教学原型，参考代码与本人测试调试贡献需如实区分。
