#ifndef TG_ALARM_H
#define TG_ALARM_H

/*
 * 上位机唯一接口：通知下位机（tg_forwarder）开始报警。
 *
 *   下位机收到后：TG 板蜂鸣器响 + CAN 扬声器播放报警音。
 *   之后什么时候不响，由下位机的实体消音按钮决定；音量由实体旋钮决定。
 *   上位机不需要、也没有办法再去控制。
 *
 * 返回：0 成功；-1 失败（原因打印到 stderr）
 *
 * 默认发往本机 127.0.0.1:9527。上位机和下位机不在同一台机器时，
 * 运行上位机前设置环境变量即可，代码不用改：
 *   TG_ALARM_HOST=192.168.1.100   下位机 IP
 *   TG_ALARM_PORT=9527            端口
 */

#ifdef __cplusplus
extern "C" {
#endif

int tg_alarm_start(void);

#ifdef __cplusplus
}
#endif

#endif /* TG_ALARM_H */
