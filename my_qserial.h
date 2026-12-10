#ifndef MY_QSERIAL_H
#define MY_QSERIAL_H


#include <QObject>

#include <QThread>
#include <QString>
#include <QByteArray>
#include <QDebug>
#include <QTimer>
#include <QSerialPortInfo>
#include <QSerialPort>
#include <QMutex>
#include <cstdint>
class my_qserial : public QObject
{
    Q_OBJECT
public:
    explicit my_qserial(QObject *parent = nullptr);
    ~my_qserial();

    QSerialPort *port;
    /**
     * @brief 设置串口名称（默认 ttyAMA1）
     *
     * @param portName 串口名，如 ttyAMA1
     */
    void setPortName( QString portName );
    /**
     * @brief 设置串口波特率（默认 QSerialPort::Baud115200）
     *
     * @param baudRate 波特率枚举
     */
    void setBaudRate(QSerialPort::BaudRate baudRate);
    QString toHexadecimal(const QByteArray &byteArray);

    /**
     * @brief 初始化函数
     * @note 如果需要修改默认配置项请在初始化前配置完成
     * 
     * @return true 
     * @return false 
     */
    bool init();                                

    /**
     * @brief 修改can口
     * 
     * @param name can口 初始化默认can0
     */
    void setCanInterface(const QString &name);   
    /**
     * @brief 修改发送的帧ID 帧ID默认为0x200（播放器默认发送帧ID）
     * 
     * @param id 
     */
    void setCanFrameId(uint32_t id);            
    /**
     * @brief 报警启动：蜂鸣器响 + 扬声器开始播放
     * 
     * @return true 成功 false 失败
     */
    bool alarm_start();

    /**
     * @brief 报警停止： 蜂鸣器停 + 扬声器停止播放
     * 
     * @return true 成功 false 失败
     */
    bool alarm_stop();

    /**
     * @brief 设置扬声器报警音频类型 默认0x01
     * 
     * @param folder 音频类型 0x01~0xFF
     */
    void set_alarm_audio(uint8_t folder);

    /**
     * @brief 设置音量持久化文件路径（默认 /etc/tg_forwarder.ini）
     * @note 须在 init() 之前调用；文件里保存最后一次调光板上报的音量(0~100)
     * @param path ini 文件路径
     */
    void setVolumeStorage(const QString &path);

    /**
     * @param b 1 灯亮  0 灯灭
    */
    //正常灯控制
    void set_normal_light(uint8_t b);    
    //告警灯控制
    void set_alarm_light(uint8_t b); 
    //故障灯控制
    void set_fault_light(uint8_t b);    
    //备用灯控制
    void set_backup_light(uint8_t b);   
    //电源灯控制
    void set_power_light(uint8_t b);     

signals:
    void response( QByteArray s);
    void error(const QString &s);
    void timeout(const QString &s);

public slots:
    void handle_data();
    void close_port();
    void send_buzz(int buzz_data);


signals:
    void thread_sig();
private:
    void init_port();
    bool init_can();
    void close_can();
    void send_led(uint8_t led, uint8_t ctrl);
    bool start_speaker(uint8_t folder);
    bool stop_speaker();
    bool send_speaker_frame();
    bool update_speaker_volume(int percent);
    int  load_stored_volume();          // 读持久化音量(0~100)，首次默认 50
    void store_volume(int percent);     // 写持久化音量

private:
    QThread *my_thread;
    QMutex mutex;
    QByteArray responseData;
    uint length;
    uint rx_status;

    int can_fd;             // SocketCAN 描述符，-1 表示未打开
    uint32_t can_frame_id;  // 语音播报器发送帧 ID
    QString can_interface;  // CAN 接口名
    uint8_t spk_folder;     // 当前播放的文件夹（0x00 为停止）
    uint8_t spk_level;      // 当前音量档位 0x00~0x1C
    uint8_t alarm_audio;    // 报警音频类型，默认 0x01
    QString volume_store_path;  // 音量持久化文件

};
#endif // MY_QSERIAL_H
