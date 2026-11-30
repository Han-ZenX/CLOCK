#include "mainwindow.h"
#include "ui_mainwindow.h"
#pragma execution_character_set("UTF-8")

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QDateTime>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QMessageBox>
#include <QApplication>
#include <QMenuBar>
#include <QAction>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    m_bConnected = false;

    setAcceptDrops(true);

    InitUI();

    setWindowTitle("LMK5B12204 配置烧录工具");
    resize(760,520);

    Log("就绪。将 TICS Pro 导出的 HexRegisterValues.txt 拖入窗口即可自动连接并烧录。");
}

MainWindow::~MainWindow()
{
    if(m_bConnected)
    {
        GetI2C()->UnInitI2C();
    }

    delete ui;
}

void MainWindow::InitUI()
{
    QWidget *pCentral = new QWidget(this);

    //设备栏
    QGroupBox *pDevBox = new QGroupBox("设备连接",pCentral);

    m_pCmbSpeed = new QComboBox(pDevBox);
    m_pCmbSpeed->addItem("10K",I2C_SPEED_10K);
    m_pCmbSpeed->addItem("50K",I2C_SPEED_50K);
    m_pCmbSpeed->addItem("100K",I2C_SPEED_100K);
    m_pCmbSpeed->addItem("400K",I2C_SPEED_400K);
    m_pCmbSpeed->setCurrentIndex(2); //默认 100K

    m_pEditSlaveAddr = new QLineEdit("0x64",pDevBox); //7位地址，GPIO1=低
    m_pEditSlaveAddr->setMaximumWidth(70);

    m_pBtnConnect = new QPushButton("连接设备",pDevBox);
    m_pBtnDisconnect = new QPushButton("断开",pDevBox);
    m_pBtnCheck = new QPushButton("检测芯片",pDevBox);
    m_pBtnEeprom = new QPushButton("烧写 EEPROM",pDevBox);
    m_pBtnStatus = new QPushButton("读取状态",pDevBox);

    m_pLabState = new QLabel("未连接",pDevBox);

    QHBoxLayout *pDevLay = new QHBoxLayout(pDevBox);
    pDevLay->addWidget(new QLabel("I2C 速率:",pDevBox));
    pDevLay->addWidget(m_pCmbSpeed);
    pDevLay->addWidget(new QLabel("从机地址(7位):",pDevBox));
    pDevLay->addWidget(m_pEditSlaveAddr);
    pDevLay->addWidget(m_pBtnConnect);
    pDevLay->addWidget(m_pBtnDisconnect);
    pDevLay->addWidget(m_pBtnCheck);
    pDevLay->addWidget(m_pBtnEeprom);
    pDevLay->addWidget(m_pBtnStatus);
    pDevLay->addStretch();
    pDevLay->addWidget(m_pLabState);

    //拖入提示区
    m_pLabDrop = new QLabel("将 HexRegisterValues.txt 拖到此处烧录 LMK5B12204",pCentral);
    m_pLabDrop->setAlignment(Qt::AlignCenter);
    m_pLabDrop->setMinimumHeight(110);
    m_pLabDrop->setStyleSheet("border:2px dashed #888;color:#555;font-size:16px;");

    //日志
    m_pEditLog = new QTextEdit(pCentral);
    m_pEditLog->setReadOnly(true);

    QGroupBox *pLogBox = new QGroupBox("操作日志",pCentral);
    QVBoxLayout *pLogLay = new QVBoxLayout(pLogBox);
    pLogLay->addWidget(m_pEditLog);

    QVBoxLayout *pMainLay = new QVBoxLayout(pCentral);
    pMainLay->addWidget(pDevBox);
    pMainLay->addWidget(m_pLabDrop);
    pMainLay->addWidget(pLogBox,1);

    setCentralWidget(pCentral);

    connect(m_pBtnConnect,SIGNAL(clicked()),this,SLOT(OnConnect()));
    connect(m_pBtnDisconnect,SIGNAL(clicked()),this,SLOT(OnDisconnect()));
    connect(m_pBtnCheck,SIGNAL(clicked()),this,SLOT(OnCheckChip()));
    connect(m_pBtnEeprom,SIGNAL(clicked()),this,SLOT(OnProgramEeprom()));
    connect(m_pBtnStatus,SIGNAL(clicked()),this,SLOT(OnReadStatus()));

    //关于
    QAction *pActAbout = menuBar()->addAction("关于");
    connect(pActAbout,SIGNAL(triggered()),this,SLOT(OnAbout()));

    SetConnectedState(false);
}

void MainWindow::OnAbout()
{
    QMessageBox::about(this,"关于",
                       QString("LMK5B12204 配置烧录工具\n\n版本号: V%1").arg(APP_VERSION));
}

void MainWindow::Log(const QString &strText)
{
    m_pEditLog->append(QString("[%1] %2")
                       .arg(QDateTime::currentDateTime().toString("hh:mm:ss.zzz"))
                       .arg(strText));
}

void MainWindow::SetConnectedState(bool bConnected)
{
    m_bConnected = bConnected;

    m_pBtnConnect->setEnabled(!bConnected);
    m_pBtnDisconnect->setEnabled(bConnected);
    m_pBtnCheck->setEnabled(bConnected);
    m_pBtnEeprom->setEnabled(bConnected);
    m_pBtnStatus->setEnabled(bConnected);
    m_pCmbSpeed->setEnabled(!bConnected);
    m_pEditSlaveAddr->setEnabled(!bConnected);

    if(bConnected)
    {
        m_pLabState->setText("已连接");
        m_pLabState->setStyleSheet("color:#1e5c3a;font-weight:bold;");
    }
    else
    {
        m_pLabState->setText("未连接");
        m_pLabState->setStyleSheet("color:#c0392b;font-weight:bold;");
    }
}

bool MainWindow::ConnectDevice()
{
    bool bOk = false;
    uint16_t nAddr = m_pEditSlaveAddr->text().trimmed().toUShort(&bOk,0);

    if(!bOk || nAddr>0x7F)
    {
        Log("从机地址格式错误，应为 7 位地址，如 0x64。");
        return false;
    }

    GetI2C()->SetSlaveAddr((uint8_t)nAddr);

    enI2C_SPPED Speed = (enI2C_SPPED)m_pCmbSpeed->currentData().toInt();

    if(!GetI2C()->InitI2C(Speed))
    {
        Log("设备打开失败。");
        SetConnectedState(false);
        return false;
    }

    SetConnectedState(true);

    Log(QString("设备已连接，7位从机地址 0x%1，速率 %2。")
        .arg(nAddr,2,16,QChar('0')).toUpper().arg(m_pCmbSpeed->currentText()));

    return true;
}

void MainWindow::OnConnect()
{
    ConnectDevice();
}

void MainWindow::OnDisconnect()
{
    GetI2C()->UnInitI2C();

    SetConnectedState(false);

    Log("设备已断开。");
}

void MainWindow::OnCheckChip()
{
    if(!m_bConnected)
    {
        Log("请先连接设备。");
        return;
    }

    Log("开始芯片完好检测（ID 读取比对 + 可写寄存器读写测试）...");

    QApplication::setOverrideCursor(Qt::WaitCursor);

    QStringList Report;
    bool bOk = GetI2C()->CheckChip(Report);

    QApplication::restoreOverrideCursor();

    for(int n=0;n<Report.size();n++)
    {
        Log("  " + Report[n]);
    }

    if(bOk)
    {
        Log("检测结论：全部通过，通信正常，器件 ID 与寄存器读写均正常。");
    }
    else
    {
        Log("检测结论：存在失败项。ID 不符或总线无应答多为连线、从机地址、上拉或供电问题；也可能是芯片异常，请结合上面的失败项排查。");
    }
}

void MainWindow::OnReadStatus()
{
    if(!m_bConnected)
    {
        Log("请先连接设备。");
        return;
    }

    QStringList Report;
    bool bOk = GetI2C()->ReadStatus(Report);

    for(int n=0;n<Report.size();n++)
    {
        Log(Report[n]);
    }

    if(!bOk)
    {
        Log("读取状态失败，请检查连线与从机地址。");
    }
}

void MainWindow::OnProgramEeprom()
{
    if(!m_bConnected)
    {
        Log("请先连接设备。");
        return;
    }

    QString strMsg = "EEPROM 最多只能烧写 100 次，次数不可恢复。"
                     "将把当前活动寄存器的配置烧进 EEPROM，下次冷启动自动加载。"
                     "请先拖入配置文件写好寄存器，并确认芯片工作正常。确认继续？";

    if(QMessageBox::warning(this,"烧写 EEPROM",strMsg,
                            QMessageBox::Yes|QMessageBox::No,
                            QMessageBox::No)!=QMessageBox::Yes)
    {
        Log("已取消烧写 EEPROM。");
        return;
    }

    Log("开始烧写 EEPROM...");

    QApplication::setOverrideCursor(Qt::WaitCursor);

    QStringList Report;
    bool bOk = GetI2C()->ProgramEeprom(Report);

    QApplication::restoreOverrideCursor();

    for(int n=0;n<Report.size();n++)
    {
        Log("  " + Report[n]);
    }

    if(bOk)
    {
        Log("EEPROM 烧写完成。请给板子断电再上电，用【检测芯片】确认冷启动后配置仍在。");
    }
    else
    {
        Log("EEPROM 烧写未成功，请查看上面的失败项。注意冷启动要从 EEPROM 加载，HW_SW_CTRL 须接 0（EEPROM + I2C 模式）。");
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if(event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    QList<QUrl> Urls = event->mimeData()->urls();

    if(Urls.isEmpty())
        return;

    ProgramFile(Urls.first().toLocalFile());
}

void MainWindow::ProgramFile(const QString &strPath)
{
    Log(QString("收到文件：%1").arg(strPath));

    QVector<stRegItem> VecReg;
    QString strErr;

    if(!I2C::ParseHexFile(strPath,VecReg,strErr))
    {
        Log("解析失败：" + strErr);
        return;
    }

    Log(QString("解析成功，共 %1 个寄存器。").arg(VecReg.size()));

    if(!m_bConnected && !ConnectDevice())
        return;

    QApplication::setOverrideCursor(Qt::WaitCursor);

    int nWritten = 0;
    QStringList MismatchList;
    bool bOk = GetI2C()->ProgramConfig(VecReg,nWritten,MismatchList,strErr);

    QApplication::restoreOverrideCursor();

    if(!bOk)
    {
        Log(QString("烧录中断（已写入 %1 个）：%2").arg(nWritten).arg(strErr));
        return;
    }

    Log(QString("已写入 %1 个寄存器（跳过 R157、R164 与 R353 之后的寄存器，R12 按掩码），并完成软复位。").arg(nWritten));

    if(MismatchList.isEmpty())
    {
        Log("回读校验全部一致，烧录完成。");
    }
    else
    {
        Log(QString("回读校验发现 %1 处不一致：").arg(MismatchList.size()));

        for(int n=0;n<MismatchList.size();n++)
        {
            Log("  " + MismatchList[n]);
        }
    }
}
