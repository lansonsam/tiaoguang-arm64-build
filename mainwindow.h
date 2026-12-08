#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "my_qserial.h"


namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = 0);
    ~MainWindow();
private slots:
    void on_pushButton_zc_clicked();

    void on_pushButton_gj_clicked();

    void on_pushButton_gz_clicked();

    void on_pushButton_by_clicked();

    void on_pushButton_dy_clicked();

    void on_pushButton_buzz_clicked();

    void on_pushButton_play_clicked();

    void on_pushButton_stop_clicked();

    void showResponse( QByteArray s);

    void reset_all_led();

    void on_action_change_port();

private:
    Ui::MainWindow *ui;
    my_qserial *local_serial;

};

#endif // MAINWINDOW_H
