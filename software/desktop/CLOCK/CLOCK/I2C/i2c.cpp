#include "i2c.h"
#pragma execution_character_set("UTF-8")

#include <QFile>
#include <QMessageBox>
#include <cstdio>

template<typename T>
static bool ResolveFunc(QLibrary *pLib,const char *szName,T &pFunc)
{
    pFunc = (T)pLib->resolve(szName);

    if(!pFunc)
    {
        QMessageBox::information(NULL,"NO",QString("%1 is not OK!!!!").arg(szName));
        return false;
    }

    return true;
}

I2C::I2C()
{
    jtoolib = nullptr;
    m_pHandle = nullptr;
    m_SlaveAddr = LMK5B12204_SLAVE_ADDR_7BIT << 1;
}

I2C *I2C::Instance()
{
    static I2C i2c;
    return &i2c;
}

bool I2C::loadDll()
{
    if(jtoolib)
        return true;

    QLibrary *pLib = new QLibrary("jtool.dll");

    if(!pLib->load())
    {
        QMessageBox::information(NULL,"NO","DLL is not loaded!");
        delete pLib;
        return false;
    }

    if(!ResolveFunc(pLib,"DevicesScan",DevicesScan) ||
       !ResolveFunc(pLib,"DevOpen",DevOpen) ||
       !ResolveFunc(pLib,"DevClose",DevClose) ||
       !ResolveFunc(pLib,"I2CWrite",I2CWrite) ||
       !ResolveFunc(pLib,"I2CRead",I2CRead) ||
       !ResolveFunc(pLib,"JI2CSetVcc",JI2CSetVcc) ||
       !ResolveFunc(pLib,"JI2CSetVio",JI2CSetVio) ||
       !ResolveFunc(pLib,"JI2CSetSpeed",JI2CSetSpeed) ||
       !ResolveFunc(pLib,"JI2CSetID",JI2CSetID))
    {
        pLib->unload();
        delete pLib;
        return false;
    }

    jtoolib = pLib;

    return true;
}

bool I2C::InitI2C(enI2C_SPPED SPPED_TYPE)
{
    if(!loadDll())
        return false;

    int nCnt = 0;
    this->DevicesScan(dev_i2c,&nCnt); //返回指针在无设备时也非空，必须用数量判断

    if(nCnt<=0)
    {
        QMessageBox::warning(NULL,"NO","未发现JTOOL设备，请检查USB连接与驱动");
        return false;
    }

    m_pHandle = this->DevOpen(dev_i2c,nullptr,-1); //Sn 传 nullptr、Id 传 -1，自动选择设备

    if(!m_pHandle)
    {
        QMessageBox::warning(NULL,"NO","I2C设备打开失败，确认JI2C.exe是否占用设备");
        return false;
    }

    this->JI2CSetVcc(m_pHandle,1); //VCC选项枚举值（0 - 5v; 1 - "=VIO"; 2 - 关闭）
    this->JI2CSetVio(m_pHandle,0); //VIO选项枚举值（0 - 3.3v; 1 - 1.8v）
    this->JI2CSetSpeed(m_pHandle,SPPED_TYPE);
    this->JI2CSetID(m_pHandle,0);

    return true;
}

void I2C::UnInitI2C()
{
    if(m_pHandle)
    {
        this->DevClose(m_pHandle);
        m_pHandle = nullptr;
    }
}

void I2C::SetSlaveAddr(uint8_t Addr7Bit)
{
    m_SlaveAddr = (uint8_t)(Addr7Bit << 1);
}

bool I2C::ReadReg(uint16_t nRegAddr, uint8_t &nValue)
{
    if(!m_pHandle)
        return false;

    uint8_t Data = 0;

    ErrorType Err = this->I2CRead(m_pHandle,m_SlaveAddr,REGADDR_16Bit,nRegAddr,1,&Data);

    if(Err!=ErrNone)
    {
        printf("I2CRead Error: 0x%X ; Reg: R%d \n",Err,nRegAddr);
        return false;
    }

    nValue = Data;

    return true;
}

bool I2C::WriteReg(uint16_t nRegAddr, uint8_t nValue)
{
    if(!m_pHandle)
        return false;

    uint8_t Data = nValue;

    ErrorType Err = this->I2CWrite(m_pHandle,m_SlaveAddr,REGADDR_16Bit,nRegAddr,1,&Data);

    if(Err!=ErrNone)
    {
        printf("I2CWrite Error: 0x%X ; Reg: R%d \n",Err,nRegAddr);
        return false;
    }

    return true;
}

bool I2C::ParseHexFile(const QString &strPath, QVector<stRegItem> &VecReg, QString &strErr)
{
    VecReg.clear();

    QFile File(strPath);
    if(!File.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        strErr = QString("无法打开文件：%1").arg(strPath);
        return false;
    }

    int nLine = 0;

    while(!File.atEnd())
    {
        QString strLine = QString::fromLatin1(File.readLine()).trimmed();
        nLine++;

        if(strLine.isEmpty())
            continue;

        //格式：R编号<Tab>0x + 4位地址 + 2位数据
        QStringList Fields = strLine.split(QRegExp("\\s+"),QString::SkipEmptyParts);

        if(Fields.size()!=2 || !Fields[0].startsWith('R',Qt::CaseInsensitive) || !Fields[1].startsWith("0x",Qt::CaseInsensitive))
        {
            strErr = QString("第 %1 行格式错误：%2").arg(nLine).arg(strLine);
            return false;
        }

        bool bOk = false;
        uint32_t nNum = Fields[0].mid(1).toUInt(&bOk,10);
        if(!bOk)
        {
            strErr = QString("第 %1 行寄存器编号非法：%2").arg(nLine).arg(Fields[0]);
            return false;
        }

        QString strHex = Fields[1].mid(2);
        if(strHex.size()!=6)
        {
            strErr = QString("第 %1 行数据长度应为 6 位十六进制：%2").arg(nLine).arg(Fields[1]);
            return false;
        }

        uint32_t nValue24 = strHex.toUInt(&bOk,16);
        if(!bOk)
        {
            strErr = QString("第 %1 行十六进制非法：%2").arg(nLine).arg(Fields[1]);
            return false;
        }

        stRegItem Item;
        Item.m_nAddr = (uint16_t)(nValue24 >> 8);
        Item.m_nValue = (uint8_t)(nValue24 & 0xFF);

        //R 编号即寄存器地址，两者必须一致
        if(Item.m_nAddr!=nNum)
        {
            strErr = QString("第 %1 行编号 R%2 与地址 0x%3 不一致").arg(nLine).arg(nNum).arg(Item.m_nAddr,4,16,QChar('0'));
            return false;
        }

        VecReg.push_back(Item);
    }

    if(VecReg.isEmpty())
    {
        strErr = "文件中没有寄存器数据";
        return false;
    }

    return true;
}

bool I2C::ProgramConfig(const QVector<stRegItem> &VecReg, int &nWritten, QStringList &MismatchList, QString &strErr)
{
    nWritten = 0;
    MismatchList.clear();

    if(!m_pHandle)
    {
        strErr = "设备未连接";
        return false;
    }

    //手册 9.5.5 步骤2：由低到高写入 R0~R352，跳过 R157、R164，R12 按掩码处理
    QVector<stRegItem> VecWritten;

    for(int n=0;n<VecReg.size();n++)
    {
        uint16_t nAddr = VecReg[n].m_nAddr;
        uint8_t nValue = VecReg[n].m_nValue;

        if(nAddr>REG_LAST_WRITE || nAddr==REG_NVM_CTRL || nAddr==REG_NVM_UNLK)
            continue;

        if(nAddr==REG_RESET)
        {
            //掩码位为1的位不修改：先读回当前值，保留掩码位，其余位取文件值
            uint8_t nCur = 0;
            if(!ReadReg(REG_RESET,nCur))
            {
                strErr = "读取 R12 失败，请检查连线与从机地址";
                return false;
            }

            nValue = (uint8_t)((nCur & REG_RESET_MASK) | (nValue & ~REG_RESET_MASK));
        }

        if(!WriteReg(nAddr,nValue))
        {
            strErr = QString("写入 R%1 失败，请检查连线与从机地址").arg(nAddr);
            return false;
        }

        stRegItem Item;
        Item.m_nAddr = nAddr;
        Item.m_nValue = nValue;
        VecWritten.push_back(Item);

        nWritten++;
    }

    //步骤3、4：R12[7] 先写1再写0，软复位并启动 PLL。该操作不复位寄存器值
    uint8_t nReset = 0;
    if(!ReadReg(REG_RESET,nReset))
    {
        strErr = "软复位前读取 R12 失败";
        return false;
    }

    if(!WriteReg(REG_RESET,(uint8_t)(nReset | REG_RESET_SW)))
    {
        strErr = "软复位置位 R12[7] 失败";
        return false;
    }

    if(!WriteReg(REG_RESET,(uint8_t)(nReset & ~REG_RESET_SW)))
    {
        strErr = "软复位释放 R12[7] 失败";
        return false;
    }

    //回读比对。R12 的 bit7 已清零，与写入前一致，此处直接按 nReset 比较
    //只读、状态、中断标志与数据端口寄存器，回读值本来就不等于写入值，不参与比对
    static const uint16_t SkipAddr[] = {3,4,5,6,7,13,14,19,20,72,123,125,126,127,155,161,162,167};

    for(int n=0;n<VecWritten.size();n++)
    {
        bool bSkip = false;
        for(size_t k=0;k<sizeof(SkipAddr)/sizeof(SkipAddr[0]);k++)
        {
            if(VecWritten[n].m_nAddr==SkipAddr[k])
                bSkip = true;
        }

        if(bSkip)
            continue;

        uint8_t nRead = 0;
        uint8_t nExpect = VecWritten[n].m_nValue;
        uint8_t nMask = 0xFF;

        if(VecWritten[n].m_nAddr==80) //R80 bit7 为只读的 BAW 锁定状态，只比较低 7 位
            nMask = 0x7F;

        if(VecWritten[n].m_nAddr==REG_RESET)
            nExpect = (uint8_t)(nReset & ~REG_RESET_SW);

        if(!ReadReg(VecWritten[n].m_nAddr,nRead))
        {
            MismatchList << QString("R%1 回读失败").arg(VecWritten[n].m_nAddr);
            continue;
        }

        if((nRead & nMask)!=(nExpect & nMask))
        {
            MismatchList << QString("R%1 期望 0x%2 实际 0x%3")
                            .arg(VecWritten[n].m_nAddr)
                            .arg(nExpect,2,16,QChar('0')).toUpper()
                            .arg(nRead,2,16,QChar('0')).toUpper();
        }
    }

    return true;
}

bool I2C::CheckChip(QStringList &Report)
{
    Report.clear();

    if(!m_pHandle)
    {
        Report << "设备未连接";
        return false;
    }

    bool bAllOk = true;

    //项目1：读 R0~R7。R0/R1 厂商 ID(VNDRID=0x100B)、R2 产品 ID(PRODID=0x35) 对所有 LMK5B12204 相同，严格比对；
    //R3 为掩膜版本号，不同批次可能不同，只显示；R4~R7 为出厂烧录的 32 位序列号(PRTID)，每颗芯片都不同，只显示
    uint8_t Id[8] = {0};

    for(int n=0;n<8;n++)
    {
        if(!ReadReg((uint16_t)n,Id[n]))
        {
            Report << QString("[失败] R%1 读取失败，总线无应答，请检查连线、从机地址与上拉").arg(n);
            return false;
        }
    }

    static const uint8_t ExpectId[3] = {0x10,0x0B,0x35};
    static const char *IdName[3] = {"厂商ID高字节","厂商ID低字节","产品ID"};

    for(int n=0;n<3;n++)
    {
        if(Id[n]==ExpectId[n])
        {
            Report << QString("[通过] R%1 %2 = 0x%3").arg(n).arg(QString::fromUtf8(IdName[n]))
                      .arg(Id[n],2,16,QChar('0')).toUpper();
        }
        else
        {
            Report << QString("[失败] R%1 %2 期望 0x%3 实际 0x%4").arg(n).arg(QString::fromUtf8(IdName[n]))
                      .arg(ExpectId[n],2,16,QChar('0')).toUpper()
                      .arg(Id[n],2,16,QChar('0')).toUpper();
            bAllOk = false;
        }
    }

    Report << QString("[信息] R3 版本号 = 0x%1").arg(Id[3],2,16,QChar('0')).toUpper();

    uint32_t nSerial = ((uint32_t)Id[4]<<24) | ((uint32_t)Id[5]<<16) | ((uint32_t)Id[6]<<8) | Id[7];
    Report << QString("[信息] R4~R7 芯片序列号 = 0x%1").arg(nSerial,8,16,QChar('0')).toUpper();

    //项目2：可写寄存器读写测试。R81 是 BAW 锁定检测门限，只影响锁定状态判定，不直接影响输出。
    //先保存原值，依次写入 0x55、0xAA 并回读，结束后必须恢复原值
    uint8_t nOrig = 0;

    if(!ReadReg(81,nOrig))
    {
        Report << "[失败] R81 读取失败，跳过读写测试";
        return false;
    }

    static const uint8_t TestVal[2] = {0x55,0xAA};
    bool bRwOk = true;

    for(int n=0;n<2;n++)
    {
        uint8_t nRead = 0;

        if(!WriteReg(81,TestVal[n]) || !ReadReg(81,nRead))
        {
            Report << QString("[失败] R81 写入或回读 0x%1 时总线出错").arg(TestVal[n],2,16,QChar('0')).toUpper();
            bRwOk = false;
            break;
        }

        if(nRead!=TestVal[n])
        {
            Report << QString("[失败] R81 写入 0x%1 回读 0x%2")
                      .arg(TestVal[n],2,16,QChar('0')).toUpper()
                      .arg(nRead,2,16,QChar('0')).toUpper();
            bRwOk = false;
            break;
        }

        Report << QString("[通过] R81 写入 0x%1 回读一致").arg(TestVal[n],2,16,QChar('0')).toUpper();
    }

    //无论测试是否通过都恢复原值，并回读确认
    uint8_t nBack = 0;

    if(WriteReg(81,nOrig) && ReadReg(81,nBack) && nBack==nOrig)
    {
        Report << QString("[通过] R81 已恢复原值 0x%1").arg(nOrig,2,16,QChar('0')).toUpper();
    }
    else
    {
        Report << QString("[失败] R81 恢复原值 0x%1 失败，请重新烧录配置文件").arg(nOrig,2,16,QChar('0')).toUpper();
        bRwOk = false;
    }

    if(!bRwOk)
        bAllOk = false;

    return bAllOk;
}

bool I2C::ReadStatus(QStringList &Report)
{
    Report.clear();

    if(!m_pHandle)
    {
        Report << "设备未连接";
        return false;
    }

    uint8_t nR13 = 0;
    uint8_t nR14 = 0;

    if(!ReadReg(13,nR13) || !ReadReg(14,nR14))
    {
        Report << "[失败] 读取 R13 或 R14 失败，总线无应答";
        return false;
    }

    Report << QString("R13 = 0x%1，R14 = 0x%2")
              .arg(nR13,2,16,QChar('0')).toUpper()
              .arg(nR14,2,16,QChar('0')).toUpper();

    //R13：bit4、bit3、bit2、bit0 有效，1 表示异常
    static const struct { uint8_t m_nBit; const char *m_szName; } Reg13[] = {
        {4,"LOS_FDET_XO  XO 频率检测丢失"},
        {3,"LOL_PLL2     APLL2 未锁定"},
        {2,"LOL_PLL1     APLL1 未锁定"},
        {0,"LOS_XO       XO 源丢失"}
    };

    //R14：DPLL 状态，1 表示对应事件发生
    static const struct { uint8_t m_nBit; const char *m_szName; } Reg14[] = {
        {7,"LOPL_DPLL    DPLL 相位失锁"},
        {6,"LOFL_DPLL    DPLL 频率失锁"},
        {5,"HIST         调谐字历史更新"},
        {4,"HLDOVR       DPLL 保持状态"},
        {3,"REFSWITCH    参考切换"},
        {2,"LOR_MISSCLK  有效参考丢时钟"},
        {1,"LOR_FREQ     有效参考频率丢失"},
        {0,"LOR_AMP      有效参考幅度丢失"}
    };

    int nAbnormal = 0;

    for(size_t n=0;n<sizeof(Reg13)/sizeof(Reg13[0]);n++)
    {
        bool bSet = (nR13 >> Reg13[n].m_nBit) & 0x01;
        Report << QString("  R13[%1] %2 = %3").arg(Reg13[n].m_nBit).arg(QString::fromUtf8(Reg13[n].m_szName)).arg(bSet ? 1 : 0);
        if(bSet)
            nAbnormal++;
    }

    for(size_t n=0;n<sizeof(Reg14)/sizeof(Reg14[0]);n++)
    {
        bool bSet = (nR14 >> Reg14[n].m_nBit) & 0x01;
        Report << QString("  R14[%1] %2 = %3").arg(Reg14[n].m_nBit).arg(QString::fromUtf8(Reg14[n].m_szName)).arg(bSet ? 1 : 0);
        if(bSet)
            nAbnormal++;
    }

    Report << QString("共 %1 个状态位置 1").arg(nAbnormal);

    return true;
}

bool I2C::ProgramEeprom(QStringList &Report)
{
    Report.clear();

    if(!m_pHandle)
    {
        Report << "设备未连接";
        return false;
    }

    //步骤1：R157 写 0x40（REGCOMMIT，自清零），把当前活动寄存器提交到 SRAM
    if(!WriteReg(REG_NVM_CTRL,0x40))
    {
        Report << "[失败] R157 写入 0x40（提交到 SRAM）失败";
        return false;
    }

    Report << "[通过] 已把活动寄存器提交到 SRAM（R157=0x40）";

    //步骤2：R164 写 0xEA 解锁，紧接着 R157 写 0x03 擦写。两次写入之间不能插入其他事务
    if(!WriteReg(REG_NVM_UNLK,0xEA))
    {
        Report << "[失败] R164 写入 0xEA（解锁）失败";
        return false;
    }

    if(!WriteReg(REG_NVM_CTRL,0x03))
    {
        Report << "[失败] R157 写入 0x03（擦除并烧写）失败";
        WriteReg(REG_NVM_UNLK,0x00);
        return false;
    }

    Report << "[通过] 已发出擦除并烧写命令（R164=0xEA，R157=0x03），等待约 230 ms";

    //步骤3：轮询 R157[2] NVMBUSY，清零表示完成，最长等 2 秒
    bool bDone = false;

    for(int n=0;n<100;n++)
    {
        Sleep(20);

        uint8_t nStat = 0;

        if(ReadReg(REG_NVM_CTRL,nStat) && (nStat & 0x04)==0)
        {
            bDone = true;
            break;
        }
    }

    //步骤4：无论是否完成都重新上锁，防止误写
    bool bLock = WriteReg(REG_NVM_UNLK,0x00);

    if(!bDone)
    {
        Report << "[失败] 等待 NVMBUSY 清零超时（2 秒），EEPROM 烧写结果未知";
        return false;
    }

    Report << "[通过] NVMBUSY 已清零，EEPROM 烧写完成";

    if(bLock)
        Report << "[通过] R164 已写 0x00，EEPROM 重新上锁";
    else
        Report << "[警告] R164 写 0x00 上锁失败，EEPROM 可能仍处于解锁状态";

    return bLock;
}
