# my_qserial 转发器类库（静态库）
# 232(TG 板: 灯/蜂鸣器/消音按钮/音量旋钮) <-> CAN(AW-S24EC 扬声器)
QT      += core serialport
QT      -= gui

TEMPLATE = lib
CONFIG  += staticlib c++11
CONFIG  -= shared app_bundle

TARGET   = my_qserial
SOURCES += ../my_qserial.cpp
HEADERS += ../my_qserial.h

DESTDIR  = $$OUT_PWD/lib
