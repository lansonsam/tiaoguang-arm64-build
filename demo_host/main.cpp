// 上位机 demo
//
// 用法：demo_host [-p 串口] [-c CAN口] [-a 音频号] [-i CAN帧ID]
//   默认：ttyAMA1 / can0 / 0x01 / 0x200
//
// 启动后立即 alarm_start()（蜂鸣器响 + 扬声器播报警音频），然后进入事件循环。
// 之后：
//   - 实体「消音」按钮 -> my_qserial 自动停扬声器
//   - 实体「音量」旋钮 -> my_qserial 自动下发 CAN 音量
// 上位机什么都不用做，只需保持事件循环运行（转发靠 readyRead 驱动）。
//
// 标准输入命令（可选，调试用）：s = 再次报警   x = 停止报警   q = 退出

#include "my_qserial.h"
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QSocketNotifier>
#include <QTextStream>
#include <unistd.h>
#include <csignal>

static void on_signal(int) { QCoreApplication::quit(); }

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QCommandLineParser p;
    p.addHelpOption();
    QCommandLineOption optPort ({"p", "port"},  "串口名",       "port",  "ttyAMA1");
    QCommandLineOption optCan  ({"c", "can"},   "CAN 接口",     "can",   "can0");
    QCommandLineOption optAudio({"a", "audio"}, "报警音频号",   "audio", "1");
    QCommandLineOption optId   ({"i", "id"},    "CAN 发送帧ID", "id",    "0x200");
    p.addOptions({optPort, optCan, optAudio, optId});
    p.process(app);

    my_qserial dev;
    QObject::connect(&dev, &my_qserial::error, [](const QString &s) {
        qWarning().noquote() << "[error]" << s;
    });
    QObject::connect(&dev, &my_qserial::response, [&dev](QByteArray f) {
        qInfo().noquote() << "[232 rx]" << dev.toHexadecimal(f);
    });

    dev.setPortName(p.value(optPort));
    dev.setCanInterface(p.value(optCan));
    dev.setCanFrameId(p.value(optId).toUInt(nullptr, 0));
    dev.set_alarm_audio(static_cast<uint8_t>(p.value(optAudio).toUInt(nullptr, 0)));

    if (!dev.init()) {
        if (!dev.port->isOpen()) {
            qCritical() << "串口打开失败，退出";
            return 1;
        }
        qWarning() << "CAN 初始化失败：蜂鸣器可用，扬声器不可用";
    }

    qInfo() << "alarm_start ->" << dev.alarm_start();

    // stdin 调试命令
    QSocketNotifier stdinNotifier(STDIN_FILENO, QSocketNotifier::Read);
    QObject::connect(&stdinNotifier, &QSocketNotifier::activated, [&](int) {
        char c;
        ssize_t n = ::read(STDIN_FILENO, &c, 1);
        if (n <= 0) { stdinNotifier.setEnabled(false); return; }   // stdin 关闭：继续运行
        if (c == 's') qInfo() << "alarm_start ->" << dev.alarm_start();
        else if (c == 'x') qInfo() << "alarm_stop ->" << dev.alarm_stop();
        else if (c == 'q') app.quit();
    });

    std::signal(SIGINT,  on_signal);
    std::signal(SIGTERM, on_signal);

    return app.exec();
}
