#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QInputDialog>
#include <QMessageBox>
#include <QMenu>
#include <QAction>
#include <QLineEdit>
#include <sys/types.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>


#define LED_ZC 0
#define LED_GJ 1
#define LED_GZ 2
#define LED_BY 3
#define LED_DY 4
#pragma pack(1)     // 设置为1字节对齐
static struct {
    char led_zc;
    char led_gj;
    char led_gz;
    char led_by;
    char led_dy;
    char buzz;
    char pwm;
    char volume;
}ui_data;
QStringList style_led_on={"QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: rgb(33, 133, 255);}",
                          "QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: yellow;}",
                          "QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: red;}",
                          "QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: #e967ff;}",
                          "QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: #18a760;}"

                         };

QStringList style_led_off={"QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: rgb(60, 89, 156);}",
"QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: #e8d015;}",
                           "QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color:#b30a15;}",
                           "QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: purple;}",
                           "QPushButton {color: black;border-radius:50px;border-style: solid;border-color: black;border-width: 2px;background-color: green;}"
                           };
MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    // 默认配置在 my_qserial 内部：ttyAMA1 @115200、can0、0x200
    local_serial = new my_qserial();

    if (!local_serial->init())
        qDebug() << "初始化失败（串口或 CAN）";

    reset_all_led();
    connect(this->local_serial, SIGNAL(response(QByteArray)),
                      this, SLOT(showResponse(QByteArray)));

    // 菜单栏：串口 -> 修改串口
    QMenu *serialMenu = menuBar()->addMenu("串口");
    QAction *changePortAction = serialMenu->addAction("修改串口");
    connect(changePortAction, &QAction::triggered,
            this, &MainWindow::on_action_change_port);

}

MainWindow::~MainWindow()
{
    delete local_serial;   // 关闭串口和 CAN
    delete ui;
}

void MainWindow::on_pushButton_zc_clicked()
{
    local_serial->set_normal_light(ui_data.led_zc == 0 ? 1 : 2);
    ui_data.led_zc = !ui_data.led_zc;
    ui->pushButton_zc->setText(ui_data.led_zc?"正常灯亮":"正常灯灭");
    if(ui_data.led_zc)
    {
        ui->pushButton_zc->setStyleSheet(style_led_on.at(LED_ZC));

    }
    else
    {
        ui->pushButton_zc->setStyleSheet(style_led_off.at(LED_ZC));

    }
}

void MainWindow::on_pushButton_gj_clicked()
{
    local_serial->set_alarm_light(ui_data.led_gj == 0 ? 1 : 2);
    ui_data.led_gj = !ui_data.led_gj;
    ui->pushButton_gj->setText(ui_data.led_gj?"告警灯亮":"告警灯灭");
    if(ui_data.led_gj)
    {
        ui->pushButton_gj->setStyleSheet(style_led_on.at(LED_GJ));

    }
    else
    {
        ui->pushButton_gj->setStyleSheet(style_led_off.at(LED_GJ));

    }

}

void MainWindow::on_pushButton_gz_clicked()
{
    local_serial->set_fault_light(ui_data.led_gz == 0 ? 1 : 2);
    ui_data.led_gz = !ui_data.led_gz;
    ui->pushButton_gz->setText(ui_data.led_gz?"故障灯亮":"故障灯灭");
    if(ui_data.led_gz)
    {
        ui->pushButton_gz->setStyleSheet(style_led_on.at(LED_GZ));

    }
    else
    {
        ui->pushButton_gz->setStyleSheet(style_led_off.at(LED_GZ));

    }
}

void MainWindow::on_pushButton_by_clicked()
{
    local_serial->set_backup_light(ui_data.led_by == 0 ? 1 : 2);
    ui_data.led_by = !ui_data.led_by;
    ui->pushButton_by->setText(ui_data.led_by?"备用灯亮":"备用灯灭");
    if(ui_data.led_by)
    {
        ui->pushButton_by->setStyleSheet(style_led_on.at(LED_BY));

    }
    else
    {
        ui->pushButton_by->setStyleSheet(style_led_off.at(LED_BY));

    }
}

void MainWindow::on_pushButton_dy_clicked()
{
    local_serial->set_power_light(ui_data.led_dy == 0 ? 1 : 2);
    ui_data.led_dy = !ui_data.led_dy;
    ui->pushButton_dy->setText(ui_data.led_dy?"电源灯亮":"电源灯灭");
    if(ui_data.led_dy)
    {
        ui->pushButton_dy->setStyleSheet(style_led_on.at(LED_DY));

    }
    else
    {
        ui->pushButton_dy->setStyleSheet(style_led_off.at(LED_DY));

    }
}

void MainWindow::on_pushButton_buzz_clicked()
{


    local_serial->send_buzz(ui_data.buzz);
    ui_data.buzz = !ui_data.buzz;
    ui->pushButton_buzz->setText(ui_data.buzz?"蜂鸣器响":"蜂鸣器不响");
    ui->pushButton_buzz->setStyleSheet(style_led_on.at(LED_GZ));

}

// 报警启动：保存音频类型，232 蜂鸣器响 + CAN 播放报警音频
void MainWindow::on_pushButton_play_clicked()
{
    int folder = ui->spinBox_folder->value();
    local_serial->set_alarm_audio(static_cast<uint8_t>(folder));
    bool canOk = local_serial->alarm_start();

    ui_data.buzz = 1;
    ui->pushButton_buzz->setText("蜂鸣器响");
    ui->pushButton_buzz->setStyleSheet(style_led_on.at(LED_GZ));

    if (!canOk)
        qDebug() << "报警启动：CAN 发送失败，音频:" << folder;
}

void MainWindow::on_pushButton_stop_clicked()
{
    bool canOk = local_serial->alarm_stop();

    ui_data.buzz = 0;
    ui->pushButton_buzz->setText("蜂鸣器不响");
    ui->pushButton_buzz->setStyleSheet(style_led_off.at(LED_GZ));

    if (!canOk)
        qDebug() << "报警停止：CAN 发送失败";
}

void MainWindow::reset_all_led()
{
    ui_data.led_zc = 1;
    ui_data.led_gj = 0;
    ui_data.led_gz = 0;
    ui_data.led_by = 0;
    ui_data.led_dy = 1;
    ui->pushButton_zc->setText(ui_data.led_zc?"正常灯亮":"正常灯灭");
    ui->pushButton_gj->setText(ui_data.led_gj?"告警灯亮":"告警灯灭");
    ui->pushButton_gz->setText(ui_data.led_gz?"故障灯亮":"故障灯灭");
    ui->pushButton_by->setText(ui_data.led_by?"备用灯亮":"备用灯灭");
    ui->pushButton_dy->setText(ui_data.led_dy?"电源灯亮":"电源灯灭");
    ui->pushButton_zc->setStyleSheet(style_led_on.at(LED_ZC));
    ui->pushButton_gj->setStyleSheet(style_led_off.at(LED_GJ));
    ui->pushButton_gz->setStyleSheet(style_led_off.at(LED_GZ));
    ui->pushButton_by->setStyleSheet(style_led_off.at(LED_BY));
    ui->pushButton_dy->setStyleSheet(style_led_on.at(LED_DY));

}
int do_system(char *cmd)
{
    int pid, status;
    char *argv[4];
    extern char **environ;

    if (NULL == cmd)
    {
        return -1;
    }
    pid = vfork();
    if (0 > pid)
    {
        return -1;
    }
    if (0 == pid)
    {
        argv[0] = "sh";
        argv[1] = "-c",
        argv[2] = cmd;
        argv[3] = NULL;
        execve("/bin/sh", argv, environ);
        exit(127);
    }
    while(1)
    {
        if (0 > waitpid(pid, &status, 0))
        {
            return ((EINTR != errno) ? (-1) : status);
        }
    }
    return 0;
}
// 扫描并设置所有声卡音量
void setAllSinksVolume(int volumePercent) {
    // 使用 popen 获取声卡列表
    FILE* fp = popen("pactl list short sinks | awk '{print $1}'", "r");
    if (!fp) {
        perror("Failed to get sink list");
        return;
    }

    // 读取所有声卡ID
    char buffer[16];
    std::vector<int> sinkIds;
    
    while (fgets(buffer, sizeof(buffer), fp)) {
        int sinkId = atoi(buffer);
        if (sinkId >= 0) {  // 有效ID检查
            sinkIds.push_back(sinkId);
        }
    }
    pclose(fp);

    // 如果没有找到声卡，尝试获取默认声卡
    if (sinkIds.empty()) {
        fp = popen("pactl get-default-sink", "r");
        if (fp && fgets(buffer, sizeof(buffer), fp)) {
            // 默认声卡可能是名称而不是ID，所以我们直接使用名称
            buffer[strcspn(buffer, "\n")] = 0; // 移除换行符
            char cmd[256];
            snprintf(cmd, sizeof(cmd), "pactl set-sink-volume %s %d%%", buffer, volumePercent);
            do_system(cmd);
        }
        if (fp) pclose(fp);
        return;
    }

    // 为每个声卡设置音量
    for (int sinkId : sinkIds) {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "pactl set-sink-volume %d %d%%", sinkId, volumePercent);
        do_system(cmd);
    }
}

void MainWindow::showResponse(QByteArray s)
{
    //char *ch;
    //ch = s.data();
    unsigned char *ch;
    ch = reinterpret_cast<unsigned char*>(s.data());
    QString str;

    qDebug() << "收到下位机数据: " << local_serial->toHexadecimal(s);


    switch (ch[2]) {
    case 0://btn
        if(ch[3] == 0x00)//fw
        {
            reset_all_led();
        }
        if(ch[3] == 0x01)//xy
        {
            ui_data.buzz = 0;
            ui->pushButton_buzz->setText("蜂鸣器不响");
            ui->pushButton_buzz->setStyleSheet(style_led_off.at(LED_GZ));

        }
        break;
    case 2://pwm
        ui->label_pwm->setText(QString::number(ch[3]));
        break;
    case 1://volume
        ui->label_volume->setText(QString::number(ch[3]));
        setAllSinksVolume(ch[3]);                  // 电脑音量（播报器音量已在 my_qserial 内部处理）
	/*
        str="pactl set-sink-volume 1 ";
        str.append(QString::number(ch[3]));
        str.append("%");
        do_system(const_cast<char*>(str.toStdString().c_str()));
	*/
        break;
    default:
        break;
    }

}

void MainWindow::on_action_change_port()
{
    bool ok = false;
    QString newPort = QInputDialog::getText(this,
                                            "修改串口",
                                            "端口名:",
                                            QLineEdit::Normal,
                                            local_serial->port->portName(),
                                            &ok);
    if (!ok || newPort.isEmpty())
        return;

    local_serial->close_port();
    local_serial->setPortName(newPort);
    local_serial->init();

    if (!local_serial->port->isOpen())
    {
        QMessageBox::warning(this, "修改串口",
                             QString("打开端口 %1 失败").arg(newPort));
    }
}

