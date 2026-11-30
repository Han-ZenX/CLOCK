#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QTextEdit>
#include "i2c.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void OnConnect();
    void OnDisconnect();
    void OnCheckChip();
    void OnProgramEeprom();
    void OnReadStatus();
    void OnAbout();

private:
    void InitUI();
    void Log(const QString &strText);
    void SetConnectedState(bool bConnected);
    bool ConnectDevice();
    void ProgramFile(const QString &strPath);

    Ui::MainWindow *ui;

    QComboBox *m_pCmbSpeed;
    QLineEdit *m_pEditSlaveAddr;
    QPushButton *m_pBtnConnect;
    QPushButton *m_pBtnDisconnect;
    QPushButton *m_pBtnCheck;
    QPushButton *m_pBtnEeprom;
    QPushButton *m_pBtnStatus;
    QLabel *m_pLabState;
    QLabel *m_pLabDrop;
    QTextEdit *m_pEditLog;

    bool m_bConnected;
};
#endif // MAINWINDOW_H
