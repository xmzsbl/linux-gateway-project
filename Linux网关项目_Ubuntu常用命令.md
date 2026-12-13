# Linux 网关项目：Ubuntu 常用命令速查

适用环境：Ubuntu 虚拟机、Bash 终端、C 语言入门开发。

> 本文是按当前学习阶段整理的参考资料，不代表你已掌握全部命令。除特别标注外，示例都在 **Ubuntu 终端**执行，而不是 Windows CMD。先理解当前要做的一项，不用一次背完。

## 1. 先认识终端与命令

你可能看到这样的提示符：

```text
user@ubuntu:~$
```

- `xiaomuzi`：当前用户。
- `gatewaylab`：计算机名。
- `~`：当前目录是用户主目录，本例为 `/home/xiaomuzi`。
- `$`：通常是普通用户提示符；`#` 通常表示 root。提示符可以定制，身份以 `whoami` 为准。
- **输入命令时不要抄提示符，只输入 `$` 后面的内容。**

命令通常由以下部分组成：

```text
命令名  选项  操作对象
```

例如：

```bash
df -h /
```

`df` 是命令，`-h` 是易读单位选项，`/` 是要检查的路径。它们之间必须有空格，不能写成 `df -h/`。

### 常见符号

| 符号 | 意义 | 示例 |
|---|---|---|
| `/` | 根目录；也是路径分隔符 | `/home/xiaomuzi` |
| `~` | 当前用户的主目录 | `~/gateway-lab` |
| `.` | 当前目录 | `./hello` |
| `..` | 上一级目录 | `cd ..` |
| `-` 开头的参数 | 通常是选项，不是文件名 | `ls -l` |
| `&&` | 前一条成功才执行后一条 | `gcc hello.c -o hello && ./hello` |
| `\n` | 在 `printf` 等上下文中表示换行 | `printf 'hello\n'` |

注意：Linux 区分大小写。`hello.c` 和 `Hello.c` 是不同文件；`dpkg-query -W` 中的 `W` 必须大写。

路径有空格时用引号包住，例如 `cd "my notes"`。`~` 建议像 `~/gateway-lab` 这样使用，不要写成 `"~/gateway-lab"`，双引号会阻止这里的波浪号展开。

## 2. 最先掌握的命令：位置、目录与文件

### `pwd`：我现在在哪？

```bash
pwd
```

显示当前目录的绝对路径。

例如，若输出 `/home/user/gateway-lab/env-check`，那么在这个目录执行 `nano hello.c` 并保存，会得到：

```text
/home/user/gateway-lab/env-check/hello.c
```

### `ls`：这里有哪些文件？

```bash
ls
ls -l
ls -a
ls -lh
ls ~/gateway-lab
```

| 用法 | 功能 |
|---|---|
| `ls` | 列出当前目录的非隐藏文件和目录 |
| `ls -l` | 显示权限、所有者、大小、时间等详细信息 |
| `ls -a` | 同时显示以 `.` 开头的隐藏项 |
| `ls -lh` | 详细显示，并将大小转成易读单位 |
| `ls 路径` | 查看指定目录，不会切换当前目录 |

### `cd`：切换当前目录

```bash
cd ~/gateway-lab/env-check
cd ..
cd ~
cd -
```

- 第一条：进入指定目录；目录必须已存在。
- `cd ..`：返回上一级。
- `cd ~` 或单独 `cd`：返回用户主目录。
- `cd -`：返回上一次所在的目录。

**`cd` 不会创建目录，也不会移动文件。**

### `mkdir`：创建目录

```bash
mkdir -p ~/gateway-lab/env-check
```

`-p` 表示需要时一并创建上级目录；目标目录已存在时不因这一点报错。

### `touch`：创建空文件或更新时间

```bash
touch notes.txt
```

文件不存在时创建空文件；已经存在时更新其时间戳，**不会清空内容**。

### `cp`：复制

```bash
cp hello.c hello_backup.c
cp hello.c ../hello_copy.c
cp -r env-check env-check-backup
```

- 第一条：复制一份源文件，原文件保留。
- 第二条：复制到上一级目录并改名。
- 第三条：递归复制目录；本例需在包含 `env-check` 的目录执行。

> 同名目标可能被覆盖。重要文件可使用 `cp -i 源文件 目标文件`，覆盖前询问。目标目录是否已存在会影响复制后的目录层级，操作前先查看。

### `mv`：重命名或移动

```bash
mv -i hello_backup.c hello_old.c
```

将文件改名，`-i` 在覆盖已有目标前询问。

```bash
mv -i hello_old.c ../
```

将文件移动到上一级目录；原位置不再保留该文件。

### `rm` 与 `rmdir`：删除（谨慎）

```bash
rm -i hello_old.c
rmdir empty-folder
```

- `rm -i`：删除文件前询问。
- `rmdir`：只删除空目录。

**命令行删除通常不会进入图形界面的回收站。初学阶段不使用 `sudo rm -rf`，删除前先用 `pwd` 和 `ls` 确认位置及目标。**

## 3. 编辑与查看文件

### `nano`：终端里的文本编辑器

```bash
nano hello.c
```

打开当前目录里的 `hello.c`。不存在时开始编辑新文件，保存后才创建到磁盘。

#### 基础编辑与保存

| 操作 | 快捷键／用法 |
|---|---|
| 输入文字 | 直接打字，在光标处插入 |
| 换行 | Enter |
| 移动光标 | 方向键 |
| 删除前一个字符 | Backspace |
| 删除光标处的字符 | Delete |
| 保存 | Ctrl + O，然后 Enter 确认文件名 |
| 退出 | Ctrl + X；如果有未保存修改，会询问是否保存 |
| 不保存此次修改并退出 | Ctrl + X → 在保存询问处按 N |
| 保存修改并退出 | Ctrl + O → Enter → Ctrl + X |
| 另存到其他文件 | Ctrl + O → 将提示中的文件名改成新路径或新名称 → Enter；若提示确认名称或覆盖，仔细核对后再确认 |
| 取消搜索、保存文件名等当前提示 | Ctrl + C；不是退出整个编辑器 |
| 查看帮助 | Ctrl + G；按帮助页底部提示返回 |

**注意：不保存退出只丢弃尚未保存的修改，不能撤回之前已写入磁盘的内容。**

#### 定位、搜索和替换

| 操作 | 快捷键／用法 |
|---|---|
| 当前行开头／末尾 | Ctrl + A / Ctrl + E |
| 向上／向下翻页 | Page Up / Page Down，或 Ctrl + Y / Ctrl + V |
| 文件开头／末尾 | Alt + \\ / Alt + / |
| 跳到指定行 | Ctrl + _，输入行号后 Enter；`_` 在常见键盘上需 Shift + - |
| 搜索文字 | Ctrl + W → 输入关键词 → Enter |
| 下一个匹配 | Alt + W |
| 搜索并替换 | Ctrl + \\ → 输入查找内容 → Enter → 输入替换内容 → Enter；按提示逐个确认，不要轻易选择全部替换 |
| 切换行号显示 | Alt + N |

也可以从终端这样打开并显示行号：

```bash
nano -l hello.c
```

**`nano -l` 中的 `l` 是小写字母 L，不是数字 1。** 已经进入 Nano 时，不必退出重开，按 Alt + N 就能切换行号显示。

##### 直接跳到某行、某列，不用逐行移动

在 Nano 中按 **Alt + G**，或 **Ctrl + _**（常见键盘上为 Ctrl + Shift + 主键盘减号键），在位置提示中输入：

- `10` → Enter：跳到第 10 行。
- `10,5` → Enter：跳到第 10 行、第 5 列，逗号要用英文逗号。

这里的数字是操作示例，换成文件中实际需要的位置；若组合键被系统拦截，以 Ctrl + G 帮助页中的当前绑定为准。

##### 不知道行号时，按关键词定位

例如查找 `printf`：

1. Ctrl + W。
2. 输入 `printf`，按 Enter，光标会跳到匹配位置。
3. 如果不是目标位置，按 Alt + W 查找下一个。

**改代码时，搜索函数名或独特文字通常比记行号方便。** 添加、删除代码后行号会变化，关键词仍可用于定位。

##### 定位后，直接增删改

- **增加**：在光标处直接输入文字；Enter 插入换行。
- **删除字符**：Backspace 删除光标前的字符；Delete 删除光标处的字符。
- **修改文字**：删除旧文字，再输入新文字；留意不要误删引号、括号和分号。
- **删除整行**：没有标记选区时按 Ctrl + K，通常会剪切整行。
- **删除一段**：Alt + A 开始标记 → 方向键扩展选区 → Ctrl + K 剪切。
- **改错了**：Alt + U 撤销。

例如，把下面代码里的 `Hello` 改成 `Welcome`：

```c
printf("Hello, Linux gateway!\n");
```

操作步骤：

1. Ctrl + W → 输入 `Hello` → Enter。
2. 确认光标落在目标文字的 `H` 上。
3. 用 Delete 删除 `Hello`，保留后面的逗号、引号及其他代码。
4. 输入 `Welcome`。
5. Ctrl + O → Enter 保存；需要返回终端时再按 Ctrl + X。

预期代码变为：

```c
printf("Welcome, Linux gateway!\n");
```

**速记：Alt + N 看行号，Alt + G 跳位置，Ctrl + W 搜代码，Alt + U 撤销。**

#### 剪切、复制、粘贴与撤销

| 操作 | 快捷键／用法 |
|---|---|
| 开始／结束标记选区 | Alt + A，然后用方向键扩展选区 |
| 剪切选区；无选区时通常剪切整行 | Ctrl + K |
| 复制选区；无选区时通常复制整行 | Alt + 6 |
| 粘贴 Nano 内部剪切缓冲区内容 | Ctrl + U |
| 撤销编辑 | Alt + U |
| 重做 | Alt + E |
| 粘贴从 Windows 或其他应用复制的文本 | Ubuntu 终端快捷键 Ctrl + Shift + V；跨主机需要 VMware 剪贴板共享正常 |
| 将文字复制到系统剪贴板 | 用鼠标在终端中选中文字，再按 Ctrl + Shift + C；这与 Nano 的标记选区不同 |

**两种剪贴板要分清：**
- `Ctrl + K` / `Alt + 6` → `Ctrl + U`：Nano 内部剪切缓冲区，不等于 Windows 剪贴板。
- `Ctrl + Shift + C` / `Ctrl + Shift + V`：终端与系统剪贴板。

#### 看懂底部提示

- `^O` 表示 **Ctrl + O**，不是输入字符 `^O`。
- `M-U` 表示 **Alt + U**；`M` 表示 Meta，常用 Alt 实现。
- 若某个 Alt 组合键被桌面或 VMware 截获，可先按一下 Esc、松开，再按对应字符，例如 Esc 后按 U 来尝试撤销。
- 快捷键可能因版本或个人配置改变，以编辑器底部提示和 Ctrl + G 帮助页为准。
- Nano 里的 **Ctrl + C 通常用于显示光标位置或取消当前提示**，不能把它当成普通终端中“终止前台程序”的操作。
- 不要用 Ctrl + Z 当作退出，它可能暂停编辑器而不是关闭。

#### 最小操作练习：修改一行代码

1. 在终端执行 `nano hello.c`。
2. 用方向键找到要改的位置，删除或输入文字。
3. 不小心改错：Alt + U 撤销。
4. Ctrl + O → Enter 保存。
5. Ctrl + X 退出，回到终端提示符后再输入编译命令。

**Nano 只编辑，不负责编译或运行。修改 C 源文件并保存后，需要重新编译，新的可执行文件才包含你的修改。**

### `cat`：显示较短文件的内容

```bash
cat hello.c
cat /etc/os-release
```

将文件内容打印到终端。不要用来查看 ISO、可执行文件等二进制文件。

### `less`：分页查看长文件

```bash
less notes.txt
```

- 方向键：移动。
- 空格：向下翻页。
- `/关键词` 再 Enter：搜索。
- `n`：下一个匹配。
- `q`：退出查看。

### `grep`：搜索文件中的文字

```bash
grep -n 'printf' hello.c
```

在 `hello.c` 中查找包含 `printf` 的行，`-n` 显示行号。这里适合搜索简单文字；复杂模式涉及正则表达式，之后再学。

### `find`：按名字寻找文件

```bash
find ~/gateway-lab -type f -name 'hello.c'
```

在项目目录下寻找名为 `hello.c` 的普通文件。`-type f` 表示普通文件；用 `-type d` 表示目录。

## 4. 编译与运行 C 程序

### `gcc`：把 C 源代码编译成可执行文件

```bash
gcc -Wall -Wextra -std=c11 hello.c -o hello
```

| 部分 | 含义 |
|---|---|
| `gcc` | C 编译器 |
| `-Wall -Wextra` | 开启常用警告，并不代表所有可能警告 |
| `-std=c11` | 使用 C11 标准 |
| `hello.c` | 输入源文件 |
| `-o hello` | 将输出可执行文件命名为 `hello` |

编译成功通常不显示文字；出现报错时先修正，不要直接运行可能残留的旧程序。

### `./hello`：运行当前目录下的程序

```bash
./hello
```

`./` 明确指定当前目录。Linux 通常不会自动在当前目录里寻找命令，因此只输入 `hello` 可能提示找不到命令。

```text
hello.c → 人能阅读、修改的源代码
hello   → 编译后生成的可执行文件
```

**修改 `hello.c` 后，需要重新编译才能让 `hello` 使用新代码。**

可以让编译成功后自动运行：

```bash
gcc -Wall -Wextra -std=c11 hello.c -o hello && ./hello
```

其中 `&&` 表示：编译成功，才运行程序，避免编译失败后误运行旧文件。

### 带调试信息编译

```bash
gcc -Wall -Wextra -std=c11 -g -O0 hello.c -o hello
```

- `-g`：生成调试信息。
- `-O0`：关闭优化，方便初学时对应源码观察。

### `gdb`：调试程序（后续按需学习）

```bash
gdb ./hello
```

进入 GDB 后使用以下命令，而不是在普通 Bash 提示符下输入：

| GDB 命令 | 功能 |
|---|---|
| `break main` | 在 `main` 设置断点 |
| `run` | 启动程序 |
| `next` | 单步执行，通常不进入被调用函数 |
| `step` | 单步执行，可进入有调试信息的函数 |
| `print 变量名` | 查看当前作用域内某个变量的值；替换成实际变量名 |
| `continue` | 继续运行 |
| `backtrace` | 查看调用栈 |
| `quit` | 退出 GDB |

### `make`：按 Makefile 执行构建规则

```bash
make
```

需要当前项目有适用的 Makefile，**不是装了 Make 就能在任意目录自动编译**。

```bash
make clean
```

只有 Makefile 定义了 `clean` 目标时才有意义；具体删除什么由项目规则决定，执行前看项目说明。

## 5. 系统与资源检查

| 命令 | 功能 | 如何看结果 |
|---|---|---|
| `whoami` | 当前用户 | 日常开发应是普通用户，不需要 root |
| `hostname` | 计算机名称 | 不等于用户名 |
| `lsb_release -a` | Ubuntu 发行版信息 | 查看 Description、Release |
| `uname -r` | Linux 内核版本 | 与 Ubuntu 发行版版本不是一个概念 |
| `free -h` | 内存和交换空间 | 重点看 `available/可用`，不能只看 `free/空闲` |
| `df -h /` | 根目录所在文件系统容量 | 看可用空间和使用比例 |
| `du -sh ~/gateway-lab` | 项目目录磁盘占用 | `-s` 汇总，`-h` 易读单位 |
| `clear` | 清理当前终端显示 | 不删除文件，也不卸载软件 |

`free -h` 中的缓存并非全都不可用，Linux 可以回收一部分缓存供程序使用。

## 6. 软件检查与安装

### `command -v`：检查命令能否在 PATH 中找到

```bash
command -v gcc
command -v python3
```

有路径输出说明找到了命令；没有输出只说明 PATH 中没找到，不绝对等于磁盘上不存在它。

### 查询版本

```bash
gcc --version
make --version
gdb --version
git --version
python3 --version
sqlite3 --version
```

### `dpkg-query`：查询软件包状态

```bash
dpkg-query -W libsqlite3-dev
```

查看已记录的软件包及版本。要更明确判断安装状态，用：

```bash
dpkg-query -W -f='${Package}: ${Status} ${Version}\n' libsqlite3-dev
```

完整安装状态通常包含 `install ok installed`。只列出名字不一定证明软件已经完整安装。

注意：`-W` 大写；`libsqlite3-dev` 是一个完整包名，中间不能加空格。

### `sudo`：临时以管理员身份执行

```bash
sudo apt update
```

`sudo` 不是所有命令都要加。创建自己的代码文件、编译、运行一般不需要它。输入密码时通常不会显示字符或星号，这是正常现象。

### `apt update`：刷新软件包索引

```bash
sudo apt update
```

获取“有哪些版本可安装”的目录信息，**不会把所有已安装软件升级一遍**。

### `apt install`：安装指定软件包及依赖

```bash
sudo apt install build-essential gdb git python3 sqlite3 libsqlite3-dev
```

| 包名 | 用途 |
|---|---|
| `build-essential` | GCC、Make 等基础构建依赖 |
| `gdb` | 调试程序 |
| `git` | 管理代码版本 |
| `python3` | 运行 Python 脚本，用于后续模拟设备等 |
| `sqlite3` | SQLite 命令行工具 |
| `libsqlite3-dev` | C 程序使用 SQLite 所需的开发文件 |

出现 `[Y/n]` 时先阅读安装、升级、删除列表，再决定是否输入 `y`。提示“有软件可升级”不表示当前操作失败。

安装软件会改变系统状态；不要因为遇到报错就随意使用第三方安装脚本、删除锁文件或关闭签名校验。

## 7. 网络基础检查

### 查看地址与路由

```bash
ip -br address
ip route
```

- 第一条：简要显示网卡及 IP 地址。
- 第二条：显示路由；`default via ...` 表示默认网关。

获得 IP、具有默认路由，不等于一定能访问互联网。

### 查询域名解析

```bash
getent hosts ubuntu.com
```

检查系统能否将域名解析为地址。

### 测试 ICMP 连通性

```bash
ping -c 4 ubuntu.com
```

发送有限次数的探测后退出。**ping 不通不必然代表断网**，目标或网络可能屏蔽 ICMP；网页能否打开需另行测试。

### 查看监听端口（后续网关实验使用）

```bash
ss -lnt
```

显示处于监听状态的 TCP 套接字：`-l` 监听，`-n` 数字格式，`-t` TCP。

## 8. VMware 复制粘贴排查

### Ubuntu 终端快捷键

| 操作 | Ubuntu 终端 | Windows 常见应用 |
|---|---|---|
| 复制选中文字 | Ctrl + Shift + C | Ctrl + C |
| 粘贴 | Ctrl + Shift + V | Ctrl + V |

Ubuntu 终端里的 Ctrl + C 通常是中断前台程序，不是复制。

#### 截图快捷键（Ubuntu 桌面级，也可以截终端）

以下适用于 Ubuntu 24.04 默认 GNOME 桌面；如果自定义过快捷键，以“设置 → 键盘 → 查看及自定义快捷键 → 截图”中的配置为准。

| 快捷键 | 功能 |
|---|---|
| Print Screen / PrtSc | 打开截图工具，可选择区域、窗口或整个屏幕 |
| Alt + PrtSc | 截取当前窗口 |
| Shift + PrtSc | 截取整个屏幕 |

推荐操作：按 **PrtSc → 选择“区域” → 框住终端内容 → 点击拍摄按钮**。

截图通常保存到主目录下的“图片 → 截图”（Pictures/Screenshots）文件夹，同时复制到 Ubuntu 剪贴板。剪贴板能否进一步传到 Windows，取决于 VMware 剪贴板共享是否正常。

注意：
- 笔记本可能需要配合 **Fn** 键，例如 Fn + PrtSc。
- 在 VMware 中，先点击 Ubuntu 画面，使键盘输入进入虚拟机。如果打开的是 Windows 截图工具，说明快捷键被主机接收了。
- **只是为了截图发给助手时，更方便的方法是 Windows 的 Win + Shift + S**：在 Windows 侧框选 Ubuntu 窗口，再回到聊天框粘贴。这不依赖虚拟机的剪贴板共享。
- Windows 的 Win + Shift + S 截取的是主机屏幕，不是 Ubuntu 内部截图快捷键；如按键被虚拟机捕获，先按 Ctrl + Alt 释放输入并切回 Windows 再操作。

### 只读检查

```bash
echo $XDG_SESSION_TYPE
dpkg-query -W open-vm-tools open-vm-tools-desktop
pgrep -af vmtoolsd
```

分别检查：桌面会话类型（Wayland/X11）、软件包记录、工具进程。

如果确认缺少工具，可安装：

```bash
sudo apt install open-vm-tools open-vm-tools-desktop
```

安装完成后保存未保存的文档，再重启新 Ubuntu：

```bash
sudo reboot
```

**这会重启执行命令的 Ubuntu，不是 Windows 主机。**

还需确认 VMware → 虚拟机设置 → 选项 → 客户机隔离 → “启用复制和粘贴”已勾选。

若工具完整、进程正常，但 Wayland 下仍不能共享剪贴板，可注销后在登录页选择“Ubuntu on Xorg”进行兼容性验证。不要同时乱改多项配置。

验收要分别测试 Windows → Ubuntu、Ubuntu → Windows；“工具已安装”不等于“复制粘贴已通过验证”。

## 9. 进程与停止程序

```bash
pgrep -af vmtoolsd
```

按进程命令行查找；显示 PID 和命令行。无输出表示本次未匹配到。

```bash
top
```

动态查看进程与资源占用，按 `q` 退出。

- **Ctrl + C**：向终端中的前台程序发出中断信号，通常可以停止它。
- **Ctrl + Z**：通常是暂停前台任务，不是结束。初学时不要将它当退出键。
- `kill PID`：向指定进程发送默认的终止信号；PID 要替换为确认过的实际数字。先确认进程身份，不使用“批量乱杀”或直接强制终止系统进程。

## 10. Git：先掌握只读查看

在已经初始化的 Git 仓库目录里使用：

```bash
git status
git diff
git log --oneline -5
```

| 命令 | 功能 |
|---|---|
| `git status` | 查看分支、修改、暂存和未跟踪文件 |
| `git diff` | 查看已跟踪文件的未暂存修改；不会展示未跟踪文件内容 |
| `git log --oneline -5` | 查看最近最多五条提交摘要 |

这些命令不会提交或推送。尚未建立仓库时，出现“不是 Git 仓库”不表示 Git 安装坏了。初始化、提交和发布在项目相应阶段单独学习。

## 11. SQLite：先认识工具，不提前做数据库设计

```bash
sqlite3 --version
```

查看命令行工具版本。

练习时可以使用内存数据库，不创建持久化数据库文件：

```bash
sqlite3 :memory:
```

在 `sqlite>` 提示符下输入：

```sql
SELECT 1;
```

应显示 `1`。退出输入：

```text
.quit
```

SQL 通常以分号结束；`.quit` 是 SQLite 命令行工具的内部命令，不需要分号。内存数据库退出后内容不会保留。

## 12. 遇到报错时先这样处理

| 现象 | 先检查什么 |
|---|---|
| `command not found` | 命令拼写、是否安装、PATH；运行当前目录程序是否漏了 `./` |
| `No such file or directory` | 用 `pwd` 和 `ls` 检查路径、大小写、文件是否保存 |
| `Permission denied` | 确认操作对象和权限，不要无条件加 `sudo` |
| `unknown option / 未知选项` | 选项大小写、空格、短横线是否正确 |
| `dpkg-query` 找不到包 | 包名是否连在一起；不能把 `libsqlite3-dev` 拆开 |
| 命令后出现 `>` 等待输入 | 可能引号、循环尚未结束；不知道怎么补齐时 Ctrl + C 取消后重输 |
| 编译没有输出 | 往往是成功，下一步检查并运行生成的程序 |
| 修改代码后运行结果不变 | 是否保存、是否重新编译、是否运行了旧路径中的程序 |

报错时保留“输入的完整命令 + 完整错误输出”，不要只截图最后一个词。先定位原因，不要连续尝试不理解的修复命令。

## 13. 最小 C 开发流程：从目录到运行

### 第一步：创建并进入练习目录

```bash
mkdir -p ~/gateway-lab/env-check
cd ~/gateway-lab/env-check
pwd
```

### 第二步：编辑文件

```bash
nano hello.c
```

在编辑器中输入：

```c
#include <stdio.h>

int main(void)
{
    printf("Hello, Linux gateway!\n");
    return 0;
}
```

按 Ctrl + O → Enter 保存，Ctrl + X 退出。

### 第三步：编译并运行

```bash
gcc -Wall -Wextra -std=c11 hello.c -o hello && ./hello
```

预期输出（示例，不代表已经在你的虚拟机实测）：

```text
Hello, Linux gateway!
```

### 第四步：自己解释

- `pwd` 显示什么？
- `hello.c` 与 `hello` 有什么区别？
- 为什么修改源文件后要重新编译？
- `./` 表示什么？

能操作、能解释之后，再往协议解析推进。

---

## 随手记住的最小集合

```text
pwd       看位置
ls        看文件
cd        换目录
mkdir     建目录
nano      写文件
gcc       编译 C
./hello   运行程序
Ctrl+C    中断前台程序
```

原则：先认识路径和当前目录，再操作文件；先读报错，再改环境；自己的代码尽量不用 sudo。
