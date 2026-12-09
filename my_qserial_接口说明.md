# my_qserial 接口说明

> 本文档描述 `my_qserial` 对外提供的接口、参数、返回值、自动行为和调用约束。
> 适用对象：集成该封装的 Qt/C++ 开发者。

## 1. 基本信息

| 项 | 内容 |
|---|---|
| 类名 | `my_qserial` |
| 基类 | `QObject` |
| 头文件 | `my_qserial.h` |
| 源文件 | `my_qserial.cpp` |
| Qt 模块 | `core`、`serialport` |
| 系统能力 | Linux 串口、SocketCAN |

类内部维护两条设备通道：

- USART / RS232：与 TG 下位机通信（115200、8N1、6 字节帧）；
- SocketCAN：与 AW-S24EC 语音播报器通信（AW-CAN，默认 125 kbps）。

## 2. 接口总览

### 2.1 公共方法

| 方法 | 分类 |
|---|---|
| `my_qserial(QObject *parent = nullptr)` | 构造 |
| `~my_qserial()` | 析构 |
| `void setPortName(QString portName)` | 串口配置 |
| `void setBaudRate(QSerialPort::BaudRate baudRate)` | 串口配置 |
| `void setCanInterface(const QString &name)` | CAN 配置 |
| `void setCanFrameId(uint32_t id)` | CAN 配置 |
| `bool init()` | 初始化 |
| `bool alarm_start()` | 报警控制 |
| `bool alarm_stop()` | 报警控制 |
| `void set_alarm_audio(uint8_t folder)` | 报警配置 |
| `void set_normal_light(uint8_t b)` | 灯光 |
| `void set_alarm_light(uint8_t b)` | 灯光 |
| `void set_fault_light(uint8_t b)` | 灯光 |
| `void set_backup_light(uint8_t b)` | 灯光 |
| `void set_power_light(uint8_t b)` | 灯光 |
| `void send_buzz(int buzz_data)` | 蜂鸣器 |
| `void close_port()` | 关闭串口 |
| `QString toHexadecimal(const QByteArray &byteArray)` | 工具 |
| `QSerialPort *port` | 公共成员 |

### 2.2 信号

| 信号 | 说明 |
|---|---|
| `void response(QByteArray s)` | 收到完整 232 帧 |
| `void error(const QString &s)` | 串口/CAN 打开或写入失败 |
| `void timeout(const QString &s)` | 保留，未使用 |
| `void thread_sig()` | 保留，未使用 |

### 2.3 内部方法（private，不对外）

| 方法 | 说明 |
|---|---|
| `void init_port()` | 打开并配置串口 |
| `bool init_can()` | 创建并绑定 SocketCAN |
| `void close_can()` | 关闭 CAN socket |
| `void send_led(uint8_t led, uint8_t ctrl)` | 232 灯光帧发送 |
| `bool start_speaker(uint8_t folder)` | CAN 播放指定文件夹 |
| `bool stop_speaker()` | CAN 停止播放 |
| `bool send_speaker_frame()` | 组 AW-CAN 帧并发送 |
| `bool update_speaker_volume(int percent)` | 音量换算并下发 |

## 3. 接口详细说明

### 3.1 构造 / 析构

```cpp
explicit my_qserial(QObject *parent = nullptr);
~my_qserial();
```

构造函数完成默认配置，不打开设备：

| 项 | 默认值 |
|---|---|
| 串口名 | `ttyAMA1` |
| 波特率 | `QSerialPort::Baud115200` |
| CAN 接口 | `can0` |
| CAN 发送帧 ID | `0x200` |
| 报警音频类型 | `0x01` |
| 扬声器音量档位 | `0x1C` |
| 播放状态 | 停止 |

析构函数关闭 CAN、关闭并释放串口。

### 3.2 `setPortName`

```cpp
void setPortName(QString portName);
```

| 项 | 说明 |
|---|---|
| 参数 | 串口设备名，如 `ttyAMA1`、`ttyAMA3` |
| 默认值 | `ttyAMA1` |
| 返回 | 无 |
| 调用时机 | `init()` 之前 |

只保存到 `QSerialPort`，不负责打开。运行时改端口需要：

```cpp
close_port();
setPortName("ttyAMA3");
init();
```

### 3.3 `setBaudRate`

```cpp
void setBaudRate(QSerialPort::BaudRate baudRate);
```

| 项 | 说明 |
|---|---|
| 参数 | Qt 波特率枚举 |
| 默认值 | `QSerialPort::Baud115200` |
| 返回 | 无 |

支持的枚举：`Baud1200`、`Baud2400`、`Baud4800`、`Baud9600`、`Baud19200`、`Baud38400`、`Baud57600`、`Baud115200`。

设置失败会发出 `error` 信号。非标准波特率（如 250000、2000000）不在枚举范围内。

### 3.4 `setCanInterface`

```cpp
void setCanInterface(const QString &name);
```

| 项 | 说明 |
|---|---|
| 参数 | CAN 接口名，如 `can0`、`vcan0` |
| 默认值 | `can0` |
| 返回 | 无 |
| 调用时机 | `init()` 之前 |

接口名非法或不存在时，`init_can()` 失败并通过 `error` 信号报告。

### 3.5 `setCanFrameId`

```cpp
void setCanFrameId(uint32_t id);
```

| 项 | 说明 |
|---|---|
| 参数 | 播报器接收的发送帧 ID |
| 默认值 | `0x200` |
| 返回 | 无 |

`id <= 0x7FF` 按标准帧发送；`id > 0x7FF` 自动加 `CAN_EFF_FLAG`，按扩展帧发送。

### 3.6 `set_alarm_audio`

```cpp
void set_alarm_audio(uint8_t folder);
```

| 项 | 说明 |
|---|---|
| 参数 | 报警音频类型，`0x01~0xFF` |
| 默认值 | `0x01` |
| 返回 | 无 |

- 只保存，不立即播放；
- 下次 `alarm_start()` 使用该值；
- 传 `0` 不改变原值。

### 3.7 `init`

```cpp
bool init();
```

初始化顺序：

1. 打开串口并配置 8N1、无流控，连接 `readyRead`；
2. 串口成功后初始化 SocketCAN。

返回值：

| 场景 | 返回 |
|---|---|
| 串口打开成功、CAN 成功 | `true` |
| 串口打开失败 | `false`，不再初始化 CAN |
| 串口成功、CAN 失败 | `false`，串口仍可用 |

调用前应先完成所有 `set*` 配置。

### 3.8 `alarm_start`

```cpp
bool alarm_start();
```

行为：

1. 通过 RS232 发送「蜂鸣器响」：`23 06 02 00 57 0A`；
2. 通过 CAN 播放报警音频：

```text
01 51 <alarm_audio> <spk_level> 00 00 00 02
```

| 项 | 说明 |
|---|---|
| 返回 | CAN 发送结果；232 蜂鸣器命令无回执 |
| 音频来源 | `set_alarm_audio()` 保存的值，默认 `0x01` |
| 音量来源 | 当前音量档位，默认 `0x1C` |

### 3.9 `alarm_stop`

```cpp
bool alarm_stop();
```

行为：

1. 通过 RS232 发送「蜂鸣器停」：`23 06 03 00 42 0A`；
2. 通过 CAN 停止播放：

```text
01 51 00 <spk_level> 00 00 00 02
```

| 项 | 说明 |
|---|---|
| 返回 | CAN 发送结果 |

### 3.10 灯光接口

```cpp
void set_normal_light(uint8_t b);
void set_alarm_light(uint8_t b);
void set_fault_light(uint8_t b);
void set_backup_light(uint8_t b);
void set_power_light(uint8_t b);
```

| 项 | 说明 |
|---|---|
| 参数 | `b = 1` 灯亮；`b = 0` 灯灭 |
| 返回 | 无 |

对应 232 帧：

| 操作 | 报文 |
|---|---|
| 正常灯亮 / 灭 | `23 06 00 00 7D 0A` / `23 06 01 00 68 0A` |
| 告警灯亮 / 灭 | `23 06 00 01 7A 0A` / `23 06 01 01 6F 0A` |
| 故障灯亮 / 灭 | `23 06 00 02 73 0A` / `23 06 01 02 66 0A` |
| 备用灯亮 / 灭 | `23 06 00 03 74 0A` / `23 06 01 03 61 0A` |
| 电源灯亮 / 灭 | `23 06 00 04 61 0A` / `23 06 01 04 74 0A` |

### 3.11 `send_buzz`

```cpp
void send_buzz(int buzz_data);
```

| 参数 | 含义 | 报文 |
|---|---|---|
| `0` | 蜂鸣器响 | `23 06 02 00 57 0A` |
| `1` | 蜂鸣器停 | `23 06 03 00 42 0A` |

参数不是布尔状态，而是协议命令 `0x02` 上的偏移量。该方法只控制蜂鸣器，不影响 CAN 播报器。

### 3.12 `close_port`

```cpp
void close_port();
```

关闭串口，释放 `/dev/ttyAMA1` 及其锁文件。**不关闭 CAN**；CAN 在析构时关闭。

### 3.13 `toHexadecimal`

```cpp
QString toHexadecimal(const QByteArray &byteArray);
```

把字节数组转成空格分隔的小写十六进制字符串，例如：

```text
7E 06 01 32 F6 AA  ->  "7e 06 01 32 f6 aa"
```

仅用于日志调试。

### 3.14 公共成员 `port`

```cpp
QSerialPort *port;
```

可读取 `port->portName()`、`port->isOpen()`、`port->errorString()`。不建议外部直接修改配置，统一走 `set*` 接口。

### 3.15 信号

#### `response(QByteArray s)`

每收到一条完整的 232 帧就发出，内容包含帧头 `7E` 和帧尾 `AA`，长度 6 字节。

发出时机在内部自动处理之前，因此调音帧、消音帧也会照常触发该信号。

#### `error(const QString &s)`

串口打开失败、串口写入异常、CAN 创建/绑定/写入失败时发出。

#### `timeout` / `thread_sig`

已声明但当前版本未使用。

## 4. 内部自动行为

以下行为由 `my_qserial` 内部完成，调用方无需处理。

### 4.1 调音自动同步 CAN

收到帧：

```text
7E 06 01 <0-100> <crc> AA
```

内部换算：

```text
level = (percent * 0x1C + 50) / 100     // 0~100 -> 0x00~0x1C
```

用当前播放文件夹发送 CAN 音量帧：

```text
01 51 <spk_folder> <level> 00 00 00 02
```

- 播放中调音量不会停播；
- 已停止时发送「停止 + 设音量」；
- CAN 未打开时只更新内部音量值。

### 4.2 消音自动停播

收到帧：

```text
7E 06 00 01 <crc> AA
```

内部调用 `stop_speaker()`，发送：

```text
01 51 00 <spk_level> 00 00 00 02
```

复位帧 `7E 06 00 00` 不会停播报器。

## 5. 报文格式

### 5.1 RS232 基本参数

- 115200 bps
- 8 数据位
- 1 停止位
- 无校验
- 固定 6 字节帧

### 5.2 PC → 下位机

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

### 5.3 下位机 → PC

```text
7E 06 <type> <data> <crc> AA
```

| type | 含义 |
|---|---|
| `00` | 按钮：`00` 复位、`01` 消音 |
| `01` | 调音：0–100 |
| `02` | 调光：0–100 |

CRC 覆盖「长度 + 类型 + 数据」三个字节；接收端校验 CRC，不匹配的帧丢弃并打印 `CRC error`。

### 5.4 CAN（AW-CAN）

```text
01 51 <folder> <level> 00 00 00 02
```

| 字段 | 说明 |
|---|---|
| 帧 ID | 默认 `0x200`，可配置 |
| 帧类型 | 标准帧 / 扩展帧自动选择 |
| folder | `0x00` 停止；`0x01~0xFF` 对应 AW001~AW255 |
| level | `0x00~0x1C`，共 29 档 |

## 6. 返回值与错误处理

| 接口 | 返回值语义 |
|---|---|
| `init()` | 串口 + CAN 都成功才为 `true` |
| `alarm_start()` | CAN 发送结果；232 命令无回执 |
| `alarm_stop()` | CAN 发送结果 |
| 其余 `set*` / 灯光 / `send_buzz` | 无返回值，失败通过 `error` 信号报告 |

CAN 失败不会阻塞串口功能；串口失败会阻止 CAN 初始化。

## 7. 调用约束

1. 所有 `set*` 必须在 `init()` 之前调用；
2. 重复调用 `init_port()` 会重复连接 `readyRead`，改端口时注意；
3. 库和使用方必须使用同一 Qt 版本、同一编译器、同样的 Debug/Release；
4. 类内部 `QThread` 未启动，所有操作在调用线程执行；
5. 接收端按 `7E`、长度 6、CRC8、`AA` 判定一帧，CRC 错误的帧丢弃；
6. 音量只有 29 档，0–100 会被量化；
7. 复位按钮不会自动停止播报器，仅消音按钮会。

## 8. 运行环境

```bash
# 串口权限：root 或 dialout 组
ls -l /dev/ttyAMA1

# CAN 必须 UP，速率与播报器一致
ip -br link show can0
sudo ip link set can0 up type can bitrate 125000

# 非 root 访问 CAN_RAW
sudo setcap cap_net_raw+ep ./tiaoguang_test
```

## 9. 最小调用示例

```cpp
#include "my_qserial.h"

my_qserial dev;
dev.set_alarm_audio(0x03);
if (!dev.init()) {
    // 串口或 CAN 初始化失败
    return;
}

dev.set_normal_light(1);   // 正常灯亮
dev.alarm_start();         // 蜂鸣器响 + 播放 AW003
dev.alarm_stop();          // 蜂鸣器停 + 停止播放
dev.set_normal_light(0);   // 正常灯灭
```

## 10. 近期接口变更

| 变更 | 说明 |
|---|---|
| 新增 `alarm_start()` / `alarm_stop()` | 报警启动/停止，统一控制 232 蜂鸣器与 CAN 播报器 |
| 新增 `set_alarm_audio()` | 保存报警音频类型，默认 `0x01` |
| 移除公开 `start_speaker()` / `stop_speaker()` | 改为 private，只由报警接口内部使用 |
| 音量处理内部化 | 收到调音帧自动换算并下发 CAN，不再暴露音量接口 |
| 消音自动停播 | 收到消音按键帧自动停止 CAN 播报器 |
| 灯光接口 | 由通用 `send_led` 改为 5 个语义化 setter |
| 串口默认值 | `ttyAMA1`、115200，构造时写入 |
