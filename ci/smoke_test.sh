#!/bin/bash
# 端到端冒烟测试：socat 虚拟串口模拟 TG 板，vcan0（若可用）模拟 CAN 总线
set -u
B=$1   # 产物 bin 目录
cd /tmp
socat -d -d pty,raw,echo=0,link=/tmp/tty_fwd pty,raw,echo=0,link=/tmp/tty_tg 2>/dev/null &
sleep 1
CAN=vcan0
ip link show vcan0 >/dev/null 2>&1 || CAN=none
if [ "$CAN" != none ]; then candump -L vcan0 > /tmp/can.log 2>&1 & fi

# TG 板侧：把收到的 232 字节以 hex 记录下来
stty -F /tmp/tty_tg raw -echo
stdbuf -o0 od -An -tx1 -v -w1 < /tmp/tty_tg > /tmp/tg_rx.hex &
OD=$!
sleep 0.5

QT_FORCE_STDERR_LOGGING=1 $B/tg_forwarder -p /tmp/tty_fwd -c $CAN -f /tmp/tg_vol.ini > /tmp/fwd.log 2>&1 &
FWD=$!
sleep 1.5

fail=0
grep -q "初始音量: 50 %" /tmp/fwd.log && echo "PASS initial volume default 50%" || { echo "FAIL initial volume default"; fail=1; }
$B/demo_alarm; RC=$?; echo "demo_alarm exit=$RC (CAN=$CAN)"
if [ "$CAN" != none ] && [ $RC -ne 0 ]; then echo "FAIL demo_alarm"; fail=1; fi
sleep 0.5
# 模拟一个 CRC 错误的消音帧（正确 CRC 是 7A，这里给 00）：必须被丢弃，不能触发停止
RX_BEFORE=$(tr -d ' \n' < /tmp/tg_rx.hex)
printf '\x7e\x06\x00\x01\x00\xaa' > /tmp/tty_tg
sleep 0.8
RX_BAD=$(tr -d ' \n' < /tmp/tg_rx.hex)
# 模拟消音按钮
printf '\x7e\x06\x00\x01\x7a\xaa' > /tmp/tty_tg
sleep 0.8
# 模拟音量 50%
printf '\x7e\x06\x01\x32\xf6\xaa' > /tmp/tty_tg
sleep 0.8
# 音量调到 70%，应写入持久化文件
printf '\x7e\x06\x01\x46\xbd\xaa' > /tmp/tty_tg
sleep 0.8
grep -q "percent=70" /tmp/tg_vol.ini && echo "PASS volume stored to file" || { echo "FAIL volume store"; fail=1; }

kill $FWD; sleep 0.5
# 重启 forwarder：初始音量应是上次存的 70%
QT_FORCE_STDERR_LOGGING=1 $B/tg_forwarder -p /tmp/tty_fwd -c $CAN -f /tmp/tg_vol.ini > /tmp/fwd2.log 2>&1 &
FWD2=$!
sleep 1.5
kill $FWD2; sleep 0.3; kill $OD 2>/dev/null
grep -q "初始音量: 70 %" /tmp/fwd2.log && echo "PASS volume restored on restart (70%)" || { echo "FAIL volume restore"; fail=1; }

RX=$(tr -d ' \n' < /tmp/tg_rx.hex)
echo "== forwarder log ==";  cat /tmp/fwd.log
echo "== TG board received: $RX"
[[ $RX != *2306020057* ]] && echo "PASS buzzer NOT turned on"  || { echo "FAIL buzzer was turned on";  fail=1; }
[[ $RX == *2306030042* ]]                         && echo "PASS buzzer off (mute)" || { echo "FAIL buzzer off"; fail=1; }
[[ "$RX_BAD" == "$RX_BEFORE" ]] && grep -q "CRC error" /tmp/fwd.log && echo "PASS bad-CRC frame dropped" || { echo "FAIL bad-CRC frame not dropped"; fail=1; }
grep -q "ALARM_START" /tmp/fwd.log && echo "PASS udp received" || { echo "FAIL udp"; fail=1; }
if [ "$CAN" != none ]; then
  sleep 0.3; echo "== CAN =="; cat /tmp/can.log
  grep -q "200#0151041C00000002" /tmp/can.log && echo "PASS CAN play AW004"   || { echo "FAIL CAN play"; fail=1; }
  grep -q "200#0151001C00000002" /tmp/can.log && echo "PASS CAN stop (mute)"  || { echo "FAIL CAN stop"; fail=1; }
  grep -qE "200#015100(0E|13)00000002" /tmp/can.log && echo "PASS CAN volume frames"   || { echo "FAIL CAN volume"; fail=1; }
else
  echo "SKIP CAN checks (vcan not available)"
fi
exit $fail
