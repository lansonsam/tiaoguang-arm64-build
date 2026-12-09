# my_qserial 封装开发文档

> 适用于需要把 TG 下位机串口控制、CAN 语音播报器控制集成到自己程序里的 Qt/C++ 开发者。

## 1. 概述

`my_qserial` 是一个 QObject 封装类，内部同时管理两条设备通道：

| 通道 | 设备 | 用途 |
|---|---|---|
| USART / RS232 | TG 下位机（GD32） | 控制五路灯、蜂鸣器；接收按钮、调音、调光上报 |
| SocketCAN | AW-S24EC 语音播报器 | 播放/停止报警音频、设置音量 |

类内部还会**自动处理**两类报文：

- 收到调音帧（`7E 06 01 xx crc AA`）时，自动换算并下发 CAN 播报器音量；
- 收到消音按键帧（`7E 06 00 01 7a aa`）时，自动停止 CAN 播报器。

它**不负责**：

- 电脑音量（PCM/`pactl`）——由应用层处理；
- 任何界面逻辑；
- 下位机固件。

## 2. 依赖与环境

- Qt 5.12.8（麒麟 V10 arm64 验证通过），模块：`core`、`serialport`
- Linux SocketCAN（`linux/can.h`、`linux/can/raw.h`）
- 运行权限：
  - `/dev/ttyAMA1`：root 或 `dialout` 组；
  - CAN_RAW socket：root 或 `CAP_NET_RAW`

## 3. 文件

```text
my_qserial.h
my_qserial.cpp
```

源码不依赖 QtDBus，头文件里也不要再 include `<QtDBus>`。

## 4. 快速开始

```cpp
#include "my_qserial.h"
#include <QCoreApplication>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    my_qserial dev;

    // 可选：init() 之前覆盖默认配置
    dev.setPortName("ttyAMA1");
    dev.setBaudRate(QSerialPort::Baud115200);
    dev.setCanInterface("can0");
    dev.setCanFrameId(0x200);
    dev.set_alarm_audio(0x01);

    if (!dev.init()) {
        qWarning() << "init failed";
        return 1;
    }

    dev.set_normal_light(1);   // 正常灯亮
    dev.set_normal_light(0);   // 正常灯灭

    dev.alarm_start();         // 232 蜂鸣器响 + CAN 播放报警音频
    dev.alarm_stop();          // 232 蜂鸣器停 + CAN 停止播放

    return 0;
}
```

> 必须运行在有串口设备和 CAN 接口的麒麟板子上。PC 上没有 `linux/can.h` 或设备节点时无法使用。

## 5. 默认配置

构造函数里已经设好默认值，直接 `init()` 即可：

| 项 | 默认值 |
|---|---|
| 串口名 | `ttyAMA1` |
| 波特率 | `115200` |
| 数据位/停止位/校验 | 8 / 1 / 无 |
| 流控 | 无 |
| CAN 接口 | `can0` |
| CAN 发送帧 ID | `0x200`（标准帧） |
| 报警音频类型 | `0x01` |
| 扬声器音量档位 | `0x1C`（100%） |
| 播放状态 | 停止 |

## 6. 初始化

```cpp
bool init();
```

流程：

1. 打开串口，设置 8N1、无流控，连接 `readyRead`；
2. 串口打开成功后再初始化 CAN：
   - `socket(PF_CAN, SOCK_RAW, CAN_RAW)`
   - `SIOCGIFINDEX` 查接口
   - `bind`
   - 设置为非阻塞写

返回值：

- 串口打不开 → `false`，**不会**尝试 CAN；
- 串口成功、CAN 失败（接口不存在/无权限/未 up）→ 也返回 `false`，但串口仍然可用；
- 两者都成功 → `true`。

如果 CAN 初始化失败，调音/消音等内部 CAN 操作不会崩，只是不会真正发出报文。

### 修改配置

所有 `set*` 必须在 `init()` 之前调用：

```cpp
dev.setPortName("ttyAMA1");
dev.setBaudRate(QSerialPort::Baud115200);
dev.setCanInterface("can0");
dev.setCanFrameId(0x200);
dev.set_alarm_audio(0x03);
dev.init();
```

重新初始化串口（例如运行时换端口）：

```cpp
dev.close_port();
dev.setPortName("ttyAMA3");
dev.init();          // 注意：init() 会同时重连 CAN
```

## 7. 公共 API

### 7.1 配置

| 方法 | 说明 |
|---|---|
| `void setPortName(QString)` | 设置串口名，默认 `ttyAMA1` |
| `void setBaudRate(QSerialPort::BaudRate)` | 设置波特率枚举，如 `QSerialPort::Baud115200`；只支持 Qt 枚举中的标准档位 |
| `void setCanInterface(const QString &)` | CAN 接口名，默认 `can0` |
| `void setCanFrameId(uint32_t)` | 发送帧 ID；`<= 0x7FF` 按标准帧，`> 0x7FF` 自动按扩展帧 |
| `bool init()` | 串口 + CAN 一次性初始化 |

### 7.2 报警控制

| 方法 | 说明 |
|---|---|
| `bool alarm_start()` | 232 发送「蜂鸣器响」+ CAN 播放报警音频 |
| `bool alarm_stop()` | 232 发送「蜂鸣器停」+ CAN 停止播放 |
| `void set_alarm_audio(uint8_t folder)` | 设置报警音频，默认 `0x01`；传 `0` 不改变原值 |

`alarm_start()` / `alarm_stop()` 的返回值只反映 **CAN 发送结果**；232 蜂鸣器命令是尽力发送，不体现在返回值里。

### 7.3 灯光

```cpp
void set_normal_light(uint8_t b);   // 正常灯
void set_alarm_light(uint8_t b);    // 告警灯
void set_fault_light(uint8_t b);    // 故障灯
void set_backup_light(uint8_t b);   // 备用灯
void set_power_light(uint8_t b);    // 电源灯
```

`b = 1` 亮，`b = 0` 灭（其它非 1 值也按灭处理）。

### 7.4 蜂鸣器（手动）

```cpp
void send_buzz(int buzz_data);
```

| 参数 | 含义 |
|---|---|
| `0` | 蜂鸣器响 |
| `1` | 蜂鸣器停 |

注意：参数不是布尔状态，而是协议命令 `0x02` 上的偏移量。

### 7.5 其它

| 方法/成员 | 说明 |
|---|---|
| `void close_port()` | 关闭串口（不关闭 CAN） |
| `QString toHexadecimal(const QByteArray &)` | 字节转 `"7e 06 01 32 f6 aa"` 形式，调试用 |
| `QSerialPort *port` | 公开成员，可读 `portName()` / `isOpen()`；不建议外部直接改配置 |

### 7.6 信号

| 信号 | 说明 |
|---|---|
| `response(QByteArray)` | 收到一条完整的 232 帧（含帧头 `7E` 和帧尾 `AA`） |
| `error(QString)` | 串口/CAN 打开或写入失败 |
| `timeout(QString)` | 声明但未使用 |
| `thread_sig()` | 声明但未使用 |

## 8. 自动行为（无需调用）

### 8.1 调音自动同步扬声器

收到下位机帧：

```text
7E 06 01 <0-100> <crc> AA
```

`my_qserial` 内部：

```text
level = (percent * 0x1C + 50) / 100      // 0~100 -> 0x00~0x1C
```

然后用**当前播放的文件夹**发送：

```text
01 51 <folder> <level> 00 00 00 02
```

- 播放中调音量：不会停止播放；
- 已停止：帧内容为「停止 + 设音量」；
- CAN 未打开：只更新内部音量值，不发帧。

> 电脑音量不在这里处理，需要应用层另外调用 `pactl`。

### 8.2 消音自动停播

收到下位机帧：

```text
7E 06 00 01 <crc> AA        // 消音按钮
```

内部调用 `stop_speaker()`，向 CAN 发送：

```text
01 51 00 <level> 00 00 00 02
```

同时 `response` 信号照常发出，应用层可以同步界面。

> 复位按钮帧 `7E 06 00 00 ...` **不会**停扬声器，只由应用层处理界面复位。

## 9. 232 协议速查

参数：115200、8 数据位、1 停止位、无校验，固定 6 字节。

### PC → 下位机

```text
23 06 <cmd> <data> <crc> 0A
```

| cmd | 含义 |
|---|---|
| `00` | 灯亮 |
| `01` | 灯灭 |
| `02` | 蜂鸣器开 |
| `03` | 蜂鸣器关 |
| `0A` | 开机 |

灯编号：`0` 正常、`1` 告警、`2` 故障、`3` 备用、`4` 电源。

### 下位机 → PC

```text
7E 06 <type> <data> <crc> AA
```

| type | 含义 |
|---|---|
| `00` | 按钮：`00` 复位、`01` 消音 |
| `01` | 调音：0–100 |
| `02` | 调光：0–100 |

CRC 覆盖 `长度 + 类型 + 数据` 三个字节（表驱动 CRC8，多项式 X⁸+X²+X+1）。接收端会**校验** CRC，不匹配的帧丢弃。

## 10. CAN 协议速查（AW-CAN）

- 标准帧，默认发送 ID `0x200`，8 字节数据帧；
- 播报器回复 ID 默认 `0x201`（本封装只发不收）。

上位机发送：

```text
01 51 <folder> <level> 00 00 00 02
```

- `folder`：`0x00` 停止，`0x01~0xFF` 对应 AW001~AW255；
- `level`：`0x00~0x1C`（29 档）。

| 操作 | CAN 帧 |
|---|---|
| 报警启动（音频 0x01，音量 0x1C） | `01 51 01 1C 00 00 00 02` |
| 报警停止 | `01 51 00 1C 00 00 00 02` |
| 音量 50%，停止状态 | `01 51 00 0E 00 00 00 02` |

## 11. 编译成库

### 11.1 静态库 `.a`

`my_qserial.pro`：

```pro
QT += core serialport

TEMPLATE = lib
CONFIG += staticlib
CONFIG -= shared
CONFIG -= app_bundle

TARGET = my_qserial
SOURCES += my_qserial.cpp
HEADERS += my_qserial.h

DESTDIR = $$PWD/lib
```

```bash
qmake my_qserial.pro
make -j$(nproc)
# 产物：lib/libmy_qserial.a
```

### 11.2 动态库 `.so`

```pro
QT += core serialport

TEMPLATE = lib
CONFIG += shared
CONFIG -= staticlib
CONFIG -= app_bundle

TARGET = my_qserial
VERSION = 1.0.0
SOURCES += my_qserial.cpp
HEADERS += my_qserial.h

DESTDIR = $$PWD/lib-so
```

产物：

```text
libmy_qserial.so.1.0.0
libmy_qserial.so.1 -> libmy_qserial.so.1.0.0
libmy_qserial.so   -> libmy_qserial.so.1.0.0
```

### 11.3 应用工程链接

```pro
QT += core serialport

INCLUDEPATH += /path/to/my_qserial_lib

# 静态库
LIBS += /path/to/my_qserial_lib/lib/libmy_qserial.a

# 或者动态库
# LIBS += -L/path/to/my_qserial_lib/lib-so -lmy_qserial
# QMAKE_RPATHDIR += /path/to/my_qserial_lib/lib-so
```

注意事项：

- 链接库时，应用工程的 `HEADERS` 里**不要**再放 `my_qserial.h`，否则 moc 会重复生成元对象；
- 头文件只保留一份；如果工程根目录和库目录各有一份，记得同步；
- 库和使用方必须使用同一个 Qt 版本、同一个编译器、同样的 Debug/Release；
- 静态库运行时不需要额外部署；动态库需要放进 `LD_LIBRARY_PATH` / `ldconfig` / rpath。

## 12. 部署检查

```bash
# CAN 必须 UP，且速率与播报器一致（默认 125 kbps）
ip -br link show can0
sudo ip link set can0 up type can bitrate 125000

# 串口权限：root 或 dialout 组
ls -l /dev/ttyAMA1

# 非 root 用 CAN：需要 CAP_NET_RAW
sudo setcap cap_net_raw+ep ./tiaoguang_test
```

## 13. 测试

### 13.1 看 CAN 报文

```bash
candump can0
```

### 13.2 常用测试帧（232，注入给上位机）

| 功能 | 报文 |
|---|---|
| 消音按钮（应自动停扬声器） | `7E 06 00 01 7A AA` |
| 复位按钮 | `7E 06 00 00 7D AA` |
| 音量 50% | `7E 06 01 32 F6 AA` |
| 音量 100% | `7E 06 01 64 53 AA` |
| 亮度 50% | `7E 06 02 32 C9 AA` |

预期 CAN 输出（消音）：

```text
can0  200   [8]  01 51 00 1C 00 00 00 02
```

### 13.3 注入注意

同一台机器上**用另一个进程写 `/dev/ttyAMA1`，上位机收不到**——串口写是发给对端的，不会回环到本机读队列。要模拟下位机上报，用：

- 虚拟串口对：`socat -d -d pty,raw,echo=0 pty,raw,echo=0`，上位机连一端，另一端写；
- 或者物理短接 TX/RX 做回环；
- 或者直接由下位机发送。

## 14. 已知限制

1. **CAN 音量只有 29 档**（`0x00~0x1C`），0–100 的百分比会被量化；
2. 接收端校验 CRC8，CRC 错误的帧会被丢弃（日志 `CRC error`）；
3. `init()` 是串口优先：串口失败时不会初始化 CAN；
4. `init_port()` 每次调用都会重新 `connect(readyRead)`，重复调用会重复连接，改端口时需要注意；
5. `alarm_start()` / `alarm_stop()` 的返回值只代表 CAN 发送结果，232 蜂鸣器命令没有回执；
6. 复位按键帧不会自动停止播报器，只有消音按键会；
7. `timeout`、`thread_sig` 信号未使用；
8. 类内部 `QThread` 没有启动，所有操作都在调用线程执行。

## 15. 典型调用时序

```text
new my_qserial
  ├─ setPortName / setBaudRate        （可选）
  ├─ setCanInterface / setCanFrameId （可选）
  ├─ set_alarm_audio                  （可选，默认 0x01）
  └─ init()
        ├─ 打开串口，连接 readyRead
        └─ 打开 SocketCAN

运行时：
  ├─ alarm_start() / alarm_stop()
  ├─ set_xxx_light(1/0)
  ├─ send_buzz(0/1)                   （手动蜂鸣器）
  └─ 收到 232 帧时自动处理调音/消音

结束：
  delete my_qserial → 关闭 CAN、串口
```
