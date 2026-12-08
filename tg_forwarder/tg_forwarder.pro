# 下位机常驻转发程序：232(TG 板) + CAN(扬声器) + UDP(接收上位机报警标志)
QT      += core serialport network
QT      -= gui
CONFIG  += console c++11
CONFIG  -= app_bundle

TARGET   = tg_forwarder
TEMPLATE = app

INCLUDEPATH += $$PWD/..
SOURCES += main.cpp ../my_qserial.cpp
HEADERS += ../my_qserial.h
