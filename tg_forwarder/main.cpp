// tg_forwarder：下位机常驻转发程序（跑在接着 ttyAMA1 / can0 的板子上）
//
//   上位机 tg_alarm_start()  --UDP "ALARM_START"-->  本程序
//       -> 232 蜂鸣器停(不响) + CAN 扬声器播放报警音
//   实体消音按钮（232 上报 7E 06 00 01）-> 蜂鸣器停 + 扬声器停
//   实体音量旋钮（232 上报 7E 06 01 xx）-> my_qserial 内部换算后下发 CAN 音量
//
// 用法：tg_forwarder [-p ttyAMA1] [-c can0] [-a 4] [-i 0x200] [-l 0.0.0.0] [-u 9527] [-f /etc/tg_forwarder.ini]

#include "my_qserial.h"
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QHostAddress>
#include <QNetworkDatagram>
#include <QUdpSocket>
#include <csignal>

static void on_signal(int) { QCoreApplication::quit(); }

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QCommandLineParser p;
    p.addHelpOption();
    QCommandLineOption optPort  ({"p", "port"},   "串口名",            "port",  "ttyAMA1");
    QCommandLineOption optCan   ({"c", "can"},    "CAN 接口",          "can",   "can0");
    QCommandLineOption optAudio ({"a", "audio"},  "报警音频号 1~255",  "audio", "4");
    QCommandLineOption optId    ({"i", "id"},     "CAN 发送帧 ID",     "id",    "0x200");
    QCommandLineOption optListen({"l", "listen"}, "UDP 监听地址",      "addr",  "0.0.0.0");
    QCommandLineOption optUdp   ({"u", "udp"},    "UDP 端口",          "udp",   "9527");
    QCommandLineOption optVol   ({"f", "volfile"},"音量持久化文件",    "file",  "/etc/tg_forwarder.ini");
    p.addOptions({optPort, optCan, optAudio, optId, optListen, optUdp, optVol});
    p.process(app);

    // 版本标识：用来确认板子上跑的是不是这一版
    qInfo().noquote() << "tg_forwarder build" << __DATE__ << __TIME__
                      << "| 报警: 蜂鸣器不响(发 23 06 03), 扬声器播 AW" + QString("%1").arg(p.value(optAudio).toUInt(nullptr, 0), 3, 10, QChar('0'));

    my_qserial dev;
    QObject::connect(&dev, &my_qserial::error, [](const QString &s) {
        qWarning().noquote() << "[error]" << s;
    });

    dev.setPortName(p.value(optPort));
    dev.setCanInterface(p.value(optCan));
    dev.setCanFrameId(p.value(optId).toUInt(nullptr, 0));
    dev.set_alarm_audio(static_cast<uint8_t>(p.value(optAudio).toUInt(nullptr, 0)));
    dev.setVolumeStorage(p.value(optVol));

    if (!dev.init()) {
        if (!dev.port->isOpen()) {
            qCritical() << "串口打开失败（是否有其它程序占用，比如 tiaoguang_test？），退出";
            return 1;
        }
        qWarning() << "CAN 初始化失败：蜂鸣器可用，扬声器暂不可用";
    }

    // 消音按钮：蜂鸣器 + 扬声器一起停（my_qserial 内部已停扬声器，这里补发蜂鸣器停，重复发无害）
    QObject::connect(&dev, &my_qserial::response, [&dev](QByteArray f) {
        qInfo().noquote() << "[232 rx]" << dev.toHexadecimal(f);
        if (f.size() >= 4 && uchar(f.at(2)) == 0x00 && uchar(f.at(3)) == 0x01) {
            qInfo() << "消音按钮 -> 停止报警";
            dev.alarm_stop();
        }
    });

    QUdpSocket udp;
    QHostAddress listenAddr(p.value(optListen));
    quint16 udpPort = static_cast<quint16>(p.value(optUdp).toUInt());
    if (!udp.bind(listenAddr, udpPort)) {
        qCritical().noquote() << "UDP 绑定失败" << p.value(optListen) << udpPort << udp.errorString();
        return 1;
    }

    QObject::connect(&udp, &QUdpSocket::readyRead, [&]() {
        while (udp.hasPendingDatagrams()) {
            QNetworkDatagram d = udp.receiveDatagram();
            QByteArray cmd = d.data().trimmed();
            QByteArray reply;
            if (cmd == "ALARM_START") {
                bool canOk = dev.alarm_start();
                reply = canOk ? "OK" : "ERR can send failed";
                qInfo().noquote() << "[udp]" << d.senderAddress().toString() << "ALARM_START ->" << reply;
            } else {
                reply = "ERR unknown command";
                qWarning().noquote() << "[udp] unknown:" << cmd;
            }
            udp.writeDatagram(reply, d.senderAddress(), d.senderPort());
        }
    });

    qInfo().noquote() << "tg_forwarder ready, udp" << p.value(optListen) + ":" + QString::number(udpPort);

    std::signal(SIGINT,  on_signal);
    std::signal(SIGTERM, on_signal);
    return app.exec();
}
