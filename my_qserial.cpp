#include "my_qserial.h"
#include <QMutex>
#include <QSettings>

// SocketCAN（语音播报器）
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#include <cstring>
#include <linux/can.h>
#include <linux/can/raw.h>

#define SEND_START 0X23
#define LENGTH 6
#define LED_ON_CMD 0X00
#define LED_OFF_CMD 0X01
#define LED_NORMAL 0
#define LED_ALARM  1
#define LED_FAULT  2
#define LED_BACKUP 3
#define LED_POWER  4
#define LBUZZ_ON_CMD 0X02
#define SEND_END 0X0A
#define RECEIVE_START 0x7E
#define RECEIVE_END 0xAA
uint8_t crc_calc(const uint8_t *data, uint16_t len);   // 定义在文件后部
typedef enum
{
    RECEIVE_FRAME_START_STATUS,
    RECEIVE_FRAME_LENGTH_STATUS,
    RECEIVE_FRAME_DATA_STATUS,
    RECEIVE_FRAME_END_STATUS,
} receive_frame_status;
#pragma pack(1)     // 设置为1字节对齐
struct {
    char start;
    char length;
    char cmd;
    char data;
    char crc;
    char end;
}uart_data;

my_qserial::my_qserial(QObject *parent) : QObject(parent)
{
    my_thread = new QThread();
    port = new QSerialPort();
    //init_port();
    //this->moveToThread(my_thread);
    //port->moveToThread(my_thread);
    //my_thread->start();//开启多线程

    // 串口默认配置：ttyAMA1 @ 115200
    port->setPortName("ttyAMA1");
    port->setBaudRate(QSerialPort::Baud115200);

    // CAN 语音播报器默认配置
    can_fd = -1;
    can_frame_id = 0x200;
    can_interface = "can0";
    spk_folder = 0x00;      // 默认停止
    alarm_audio = 0x01;     // 报警音频类型，默认 0x01
    volume_store_path = QStringLiteral("/etc/tg_forwarder.ini");


    qDebug() << "in main thread";
}

my_qserial::~my_qserial()
{
    close_can();
    if (port) {
        if (port->isOpen())
            port->close();
        delete port;
        port = nullptr;
    }
    delete my_thread;
    my_thread = nullptr;
}


void my_qserial::init_port()
{
    qDebug() << "init port "<<port->portName()<<port->baudRate();
    //port->setBaudRate(QSerialPort::Baud38400);
    port->setDataBits(QSerialPort::Data8);
    port->setParity(QSerialPort::NoParity);
    port->setStopBits(QSerialPort::OneStop);
    port->setFlowControl(QSerialPort::NoFlowControl);
    //port->setRequestToSend(false);
    //port->setReadBufferSize(40960);

    if(port->open(QIODevice::ReadWrite))
    {
        qDebug() << "Port have been opened";
        port->setDataTerminalReady(true);
    }
    else
    {
       qDebug() << "open it failed";
       emit error(tr("Can't open %1, error code %2")
                  .arg(port->portName()).arg(port->error()));
    }
    port->clear();
    // UniqueConnection：改端口后再次 init() 不会重复连接
    connect(this->port,SIGNAL(readyRead()),this,SLOT(handle_data()),
            Qt::ConnectionType(Qt::DirectConnection | Qt::UniqueConnection));

    rx_status = RECEIVE_FRAME_START_STATUS;
}
int calculateCksum(const QByteArray &byteArray) {

    int checksum = 0;
    for (char byte : byteArray) {
        checksum ^= static_cast<unsigned char>(byte);
    }
    return checksum;
 }


void my_qserial::handle_data()
{
    // 1) 加锁只做拆帧；2) 解锁后再 emit / 自动处理。
    //    这样使用方在 response 槽里调用 set_xxx_light()/send_buzz()（它们也要加锁）不会死锁。
    QList<QByteArray> frames;

    mutex.lock();
    QByteArray rxdata = port->readAll();
    qDebug() << "rxdata received:" << toHexadecimal(rxdata);

    for (int i = 0; i < rxdata.length(); i++)
    {
        const uchar b = static_cast<uchar>(rxdata.at(i));   // 统一按无符号比较（x86 上 char 有符号）

        switch (rx_status)
        {
        case RECEIVE_FRAME_START_STATUS:
            if (b == RECEIVE_START)
            {
                responseData.clear();
                responseData += char(b);
                rx_status = RECEIVE_FRAME_LENGTH_STATUS;
            }
            break;

        case RECEIVE_FRAME_LENGTH_STATUS:
            length = b;
            if (length == LENGTH)               // 协议固定 6 字节
            {
                responseData += char(b);
                rx_status = RECEIVE_FRAME_DATA_STATUS;
            }
            else                                // 非法长度：丢弃，重新找帧头
            {
                responseData.clear();
                rx_status = (b == RECEIVE_START) ? RECEIVE_FRAME_LENGTH_STATUS
                                                 : RECEIVE_FRAME_START_STATUS;
                if (b == RECEIVE_START)
                    responseData += char(b);
            }
            break;

        case RECEIVE_FRAME_DATA_STATUS:
            responseData += char(b);
            if (static_cast<uint>(responseData.length()) >= length)
            {
                if (static_cast<uchar>(responseData.at(LENGTH - 1)) == RECEIVE_END)
                {
                    // CRC8 覆盖 长度+类型+数据 三个字节（与发送方向同一算法）
                    const uint8_t crc = crc_calc(reinterpret_cast<const uint8_t *>(responseData.constData()) + 1, 3);
                    if (crc == static_cast<uchar>(responseData.at(4)))
                        frames.append(responseData);
                    else
                        qWarning() << "CRC error, drop frame:" << toHexadecimal(responseData)
                                   << "expect crc" << QString::number(crc, 16);
                }
                responseData.clear();
                rx_status = RECEIVE_FRAME_START_STATUS;
                // 注意：不能 break 出 for 循环，同一次 readAll 里可能还有后续帧
            }
            break;

        default:
            responseData.clear();
            rx_status = RECEIVE_FRAME_START_STATUS;
            break;
        }
    }
    mutex.unlock();

    for (const QByteArray &frame : frames)
    {
        emit this->response(frame);
        switch (static_cast<uchar>(frame.at(2)))
        {
        case 0: // 按钮
            // 消音按键（data=0x01）：扬声器自动停止播放
            if (static_cast<uchar>(frame.at(3)) == 0x01)
                stop_speaker();
            break;
        case 1: // 音量：内部同步给 CAN 语音播报器（对外不暴露音量接口）
            update_speaker_volume(static_cast<uchar>(frame.at(3)));
            break;
        case 2: // 调光：只上报
        default:
            break;
        }
    }
}
QString  my_qserial::toHexadecimal(const QByteArray &byteArray)
{
    QString str;
    for(int i = 0; i< byteArray.length(); i++){
        QString byteStr = QString::number(static_cast<uchar>(byteArray[i]), 16);
        if(byteStr.length() == 1) byteStr = "0" + byteStr;
        if(!str.isEmpty()) str += " ";
        str += byteStr;
    }
    return str;
}



void  my_qserial::setPortName(QString portName)
{
   port->setPortName(portName);

    qDebug() << "set portname:" << QThread::currentThreadId();
}

void my_qserial::setBaudRate(QSerialPort::BaudRate baudRate)
{
    if (!port->setBaudRate(baudRate)) {
        emit error(tr("Can't set baud rate %1").arg(static_cast<int>(baudRate)));
        return;
    }

    qDebug() << "set baudrate:" << static_cast<int>(baudRate) << QThread::currentThreadId();
}


void my_qserial::close_port()
{
    if(port->isOpen())
    {
      qDebug() << "close port ";
      port->close();
    }
}
static const unsigned int crc8Table[256] =
{
    0x00, 0x07, 0x0E, 0x09, 0x1C, 0x1B, 0x12, 0x15, 0x38, 0x3F, 0x36, 0x31, 0x24, 0x23, 0x2A, 0x2D,
    0x70, 0x77, 0x7E, 0x79, 0x6C, 0x6B, 0x62, 0x65, 0x48, 0x4F, 0x46, 0x41, 0x54, 0x53, 0x5A, 0x5D,
    0xE0, 0xE7, 0xEE, 0xE9, 0xFC, 0xFB, 0xF2, 0xF5, 0xD8, 0xDF, 0xD6, 0xD1, 0xC4, 0xC3, 0xCA, 0xCD,
    0x90, 0x97, 0x9E, 0x99, 0x8C, 0x8B, 0x82, 0x85, 0xA8, 0xAF, 0xA6, 0xA1, 0xB4, 0xB3, 0xBA, 0xBD,
    0xC7, 0xC0, 0xC9, 0xCE, 0xDB, 0xDC, 0xD5, 0xD2, 0xFF, 0xF8, 0xF1, 0xF6, 0xE3, 0xE4, 0xED, 0xEA,
    0xB7, 0xB0, 0xB9, 0xBE, 0xAB, 0xAC, 0xA5, 0xA2, 0x8F, 0x88, 0x81, 0x86, 0x93, 0x94, 0x9D, 0x9A,
    0x27, 0x20, 0x29, 0x2E, 0x3B, 0x3C, 0x35, 0x32, 0x1F, 0x18, 0x11, 0x16, 0x03, 0x04, 0x0D, 0x0A,
    0x57, 0x50, 0x59, 0x5E, 0x4B, 0x4C, 0x45, 0x42, 0x6F, 0x68, 0x61, 0x66, 0x73, 0x74, 0x7D, 0x7A,
    0x89, 0x8E, 0x87, 0x80, 0x95, 0x92, 0x9B, 0x9C, 0xB1, 0xB6, 0xBF, 0xB8, 0xAD, 0xAA, 0xA3, 0xA4,
    0xF9, 0xFE, 0xF7, 0xF0, 0xE5, 0xE2, 0xEB, 0xEC, 0xC1, 0xC6, 0xCF, 0xC8, 0xDD, 0xDA, 0xD3, 0xD4,
    0x69, 0x6E, 0x67, 0x60, 0x75, 0x72, 0x7B, 0x7C, 0x51, 0x56, 0x5F, 0x58, 0x4D, 0x4A, 0x43, 0x44,
    0x19, 0x1E, 0x17, 0x10, 0x05, 0x02, 0x0B, 0x0C, 0x21, 0x26, 0x2F, 0x28, 0x3D, 0x3A, 0x33, 0x34,
    0x4E, 0x49, 0x40, 0x47, 0x52, 0x55, 0x5C, 0x5B, 0x76, 0x71, 0x78, 0x7F, 0x6A, 0x6D, 0x64, 0x63,
    0x3E, 0x39, 0x30, 0x37, 0x22, 0x25, 0x2C, 0x2B, 0x06, 0x01, 0x08, 0x0F, 0x1A, 0x1D, 0x14, 0x13,
    0xAE, 0xA9, 0xA0, 0xA7, 0xB2, 0xB5, 0xBC, 0xBB, 0x96, 0x91, 0x98, 0x9F, 0x8A, 0x8D, 0x84, 0x83,
    0xDE, 0xD9, 0xD0, 0xD7, 0xC2, 0xC5, 0xCC, 0xCB, 0xE6, 0xE1, 0xE8, 0xEF, 0xFA, 0xFD, 0xF4, 0xF3
};
uint8_t crc_calc(const uint8_t *data, uint16_t len)
{
    uint8_t crc8 = 0;
    while (len --)
    {
        crc8 = crc8 ^ (*data++);
        crc8 = crc8Table[crc8];
    }
    return crc8;
}

void my_qserial::send_led(uint8_t led,uint8_t ctrl)
{
    uart_data.start = SEND_START;
    uart_data.length = LENGTH;
    uart_data.cmd = ctrl;
    uart_data.data = led;
    uart_data.crc = crc_calc((uint8_t *)&uart_data+1, 3);
    uart_data.end = SEND_END;  
    if(!port->isOpen())
    {
        emit error(tr("%1  not open, error code %2")
                      .arg(port->portName()).arg(port->error()));
        return;     // 串口未打开不再写
    }
    //port->write(writebuf,writebuf.size());
    //disconnect(this->port,SIGNAL(readyRead()),this,SLOT(handle_data()));
    qInfo().noquote() << "[232 tx]" << toHexadecimal(QByteArray((const char *)&uart_data, sizeof(uart_data)));
    mutex.lock();
    port->write((char *)&uart_data, sizeof(uart_data));

    //port->write(writebuf,writebuf.size());
    port->flush();
    mutex.unlock();

}

// ---- 灯光控制：b = 1 灯亮，其它值（0）灯灭 ----
void my_qserial::set_normal_light(uint8_t b) { send_led(LED_NORMAL, b == 1 ? LED_ON_CMD : LED_OFF_CMD); }
void my_qserial::set_alarm_light(uint8_t b)  { send_led(LED_ALARM,  b == 1 ? LED_ON_CMD : LED_OFF_CMD); }
void my_qserial::set_fault_light(uint8_t b)  { send_led(LED_FAULT,  b == 1 ? LED_ON_CMD : LED_OFF_CMD); }
void my_qserial::set_backup_light(uint8_t b) { send_led(LED_BACKUP, b == 1 ? LED_ON_CMD : LED_OFF_CMD); }
void my_qserial::set_power_light(uint8_t b)  { send_led(LED_POWER,  b == 1 ? LED_ON_CMD : LED_OFF_CMD); }
void my_qserial::send_buzz(int buzz_data)
{
    uart_data.start = SEND_START;
    uart_data.length = LENGTH;
    uart_data.cmd = LBUZZ_ON_CMD+buzz_data;
    uart_data.data = 0;
    uart_data.crc = crc_calc((uint8_t *)&uart_data+1, 3);
    uart_data.end = SEND_END;
    if(!port->isOpen())
    {
        emit error(tr("%1  not open, error code %2")
                      .arg(port->portName()).arg(port->error()));
        return;     // 串口未打开不再写
    }
    //port->write(writebuf,writebuf.size());
    //disconnect(this->port,SIGNAL(readyRead()),this,SLOT(handle_data()));
    qInfo().noquote() << "[232 tx]" << toHexadecimal(QByteArray((const char *)&uart_data, sizeof(uart_data)));
    mutex.lock();
    port->write((char *)&uart_data, sizeof(uart_data));

    //port->write(writebuf,writebuf.size());
    port->flush();
    mutex.unlock();

}

// ==================== CAN 语音播报器（AW-S24EC，AW-CAN 协议） ====================
//
// 上位机发送帧（8 字节，默认标准帧 ID 0x200）：
//   01 51 <folder> <level> 00 00 00 02
//   folder: 0x00 停止播放，0x01~0xFF 对应 AW001~AW255
//   level : 0x00~0x1C（0~28，共 29 级）
// 播报器回复帧 ID 默认为 0x201，这里只发不收。

void my_qserial::setCanInterface(const QString &name)
{
    can_interface = name;
}

void my_qserial::setCanFrameId(uint32_t id)
{
    can_frame_id = id;
}

// 串口 + CAN 一次性初始化：串口打不开直接失败；串口正常再看 CAN
bool my_qserial::init()
{
    // 初始音量：读取上次调光板上报并存下来的音量；首次初始化默认 50%
    // 放在 init() 里而不是构造函数：此时 setVolumeStorage() 等配置已经完成
    {
        const int v = load_stored_volume();
        spk_level = static_cast<uint8_t>((v * 0x1C + 50) / 100);
        qInfo() << "初始音量:" << v << "% (level" << QString::number(spk_level, 16) + ")";
    }

    init_port();

    if (!port->isOpen())
        return false;

    return init_can();
}

bool my_qserial::init_can()
{
    close_can();

    QByteArray ifname = can_interface.toLocal8Bit();
    if (ifname.isEmpty() || ifname.size() >= IFNAMSIZ) {
        emit error(tr("Invalid CAN interface name: %1").arg(can_interface));
        return false;
    }

    can_fd = ::socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (can_fd < 0) {
        emit error(tr("Can't create CAN socket for %1: %2")
                   .arg(can_interface, QString::fromLocal8Bit(strerror(errno))));
        return false;
    }

    struct ifreq ifr;
    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname.constData(), IFNAMSIZ - 1);

    if (ioctl(can_fd, SIOCGIFINDEX, &ifr) < 0) {
        emit error(tr("Can't find CAN interface %1: %2")
                   .arg(can_interface, QString::fromLocal8Bit(strerror(errno))));
        close_can();
        return false;
    }

    struct sockaddr_can addr;
    memset(&addr, 0, sizeof(addr));
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;

    if (bind(can_fd, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) < 0) {
        emit error(tr("Can't bind CAN interface %1: %2")
                   .arg(can_interface, QString::fromLocal8Bit(strerror(errno))));
        close_can();
        return false;
    }

    // 非阻塞写：发送失败不能拖住界面
    int flags = fcntl(can_fd, F_GETFL, 0);
    if (flags >= 0)
        fcntl(can_fd, F_SETFL, flags | O_NONBLOCK);

    qDebug() << "CAN opened:" << can_interface
             << "frame id: 0x" << QString::number(can_frame_id, 16);
    return true;
}

void my_qserial::close_can()
{
    if (can_fd >= 0) {
        ::close(can_fd);
        can_fd = -1;
        qDebug() << "CAN closed";
    }
}

bool my_qserial::send_speaker_frame()
{
    if (can_fd < 0) {
        emit error(tr("CAN %1 not open").arg(can_interface));
        return false;
    }

    struct can_frame frame;
    memset(&frame, 0, sizeof(frame));

    // 标准帧/扩展帧按 ID 自动选择
    if (can_frame_id > 0x7FF)
        frame.can_id = (can_frame_id & CAN_EFF_MASK) | CAN_EFF_FLAG;
    else
        frame.can_id = can_frame_id & CAN_SFF_MASK;

    frame.can_dlc = 8;
    frame.data[0] = 0x01;        // 首码
    frame.data[1] = 0x51;        // 功能码：播放/停止
    frame.data[2] = spk_folder;  // 音乐文件夹编号
    frame.data[3] = spk_level;   // 音量 0x00~0x1C
    frame.data[4] = 0x00;        // 备用
    frame.data[5] = 0x00;        // 备用
    frame.data[6] = 0x00;        // 备用
    frame.data[7] = 0x02;        // 结束码

    ssize_t n = ::write(can_fd, &frame, sizeof(frame));
    if (n != static_cast<ssize_t>(sizeof(frame))) {
        emit error(tr("CAN write failed: %1")
                   .arg(QString::fromLocal8Bit(strerror(errno))));
        return false;
    }
    return true;
}

bool my_qserial::alarm_start()
{
    send_buzz(1);                       // 232: 发蜂鸣器停（报警时蜂鸣器不响，只播扬声器）
    return start_speaker(alarm_audio);  // CAN: 播放报警音频
}

bool my_qserial::alarm_stop()
{
    send_buzz(1);                       // 232: 蜂鸣器停
    return stop_speaker();              // CAN: 停止播放
}

void my_qserial::setVolumeStorage(const QString &path)
{
    if (!path.isEmpty())
        volume_store_path = path;
}

int my_qserial::load_stored_volume()
{
    QSettings st(volume_store_path, QSettings::IniFormat);
    bool ok = false;
    int v = st.value(QStringLiteral("volume/percent"), 50).toInt(&ok);
    if (!ok) v = 50;             // 第一次初始化：50%
    if (v < 0)   v = 0;
    if (v > 100) v = 100;
    return v;
}

void my_qserial::store_volume(int percent)
{
    QSettings st(volume_store_path, QSettings::IniFormat);
    st.setValue(QStringLiteral("volume/percent"), percent);
    st.sync();
    if (st.status() != QSettings::NoError)
        qWarning() << "音量保存失败:" << volume_store_path;
}

void my_qserial::set_alarm_audio(uint8_t folder)
{
    if (folder != 0)
        alarm_audio = folder;
}

bool my_qserial::start_speaker(uint8_t folder)
{
    spk_folder = folder;
    return send_speaker_frame();
}

bool my_qserial::stop_speaker()
{
    spk_folder = 0x00;
    return send_speaker_frame();
}

bool my_qserial::update_speaker_volume(int percent)
{
    if (percent < 0)   percent = 0;
    if (percent > 100) percent = 100;

    // 0~100 -> 0x00~0x1C（29 档），四舍五入，保证每一档都能取到
    int level = (percent * 0x1C + 50) / 100;
    if (level > 0x1C) level = 0x1C;

    spk_level = static_cast<uint8_t>(level);

    store_volume(percent);      // 记下最后一次调光板上报的音量

    // CAN 没打开时只记录音量，不反复报错
    if (can_fd < 0)
        return false;

    return send_speaker_frame();
}



