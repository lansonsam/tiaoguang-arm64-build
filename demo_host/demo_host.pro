# 上位机 demo：只调用 my_qserial 的 init() / alarm_start() / alarm_stop()
# 消音、音量由实体按钮经 my_qserial 内部自动转发给 CAN 扬声器
QT      += core serialport
QT      -= gui
CONFIG  += console c++11
CONFIG  -= app_bundle

TARGET   = demo_host
TEMPLATE = app

SOURCES += main.cpp

# 链接 sdk/ 编出来的静态库（头文件不放进 HEADERS，避免重复 moc）
MYQ_INC  = $$PWD/..
MYQ_LIB  = $$OUT_PWD/../sdk/lib
INCLUDEPATH += $$MYQ_INC
LIBS        += $$MYQ_LIB/libmy_qserial.a
PRE_TARGETDEPS += $$MYQ_LIB/libmy_qserial.a
