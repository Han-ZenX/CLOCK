#ifndef I2C_H
#define I2C_H

#include "I2C_global.h"
#include <QString>
#include <QStringList>
#include <QVector>
#include <QLibrary>
#include <windows.h>
#include "jtool.h"

//jtool.dll 导出函数均为 __cdecl，导出名无修饰
typedef char*(__cdecl *H_DevicesScan)(int DevType, int* OutCnt);
typedef void*(__cdecl *H_DevOpen)(int DevType, char* Sn, int Id);
typedef BOOL(__cdecl *H_DevClose)(void* DevHandle);

typedef ErrorType(__cdecl *H_I2CWrite)(void* DevHandle, uint8_t slave_addr, REGADDR_TYPE reg_type, uint32_t reg_addr, uint16_t len, uint8_t* data);
typedef ErrorType(__cdecl *H_I2CRead)(void* DevHandle, uint8_t slave_addr, REGADDR_TYPE reg_type, uint32_t reg_addr, uint16_t len, uint8_t* buf);

typedef ErrorType(__cdecl *H_JI2CSetVcc)(void* DevHandle, uint8_t val);
typedef ErrorType(__cdecl *H_JI2CSetVio)(void* DevHandle, uint8_t val);
typedef ErrorType(__cdecl *H_JI2CSetSpeed)(void* DevHandle, uint8_t val);
typedef ErrorType(__cdecl *H_JI2CSetID)(void* DevHandle, uint16_t val);

//LMK5B12204 的 7 位从机地址为 11001xxb，GPIO1=低时 xx=00，即 0x64。
//jtool 要求传入含 R/W 位的 8 位形式（RTC 工程同此约定），因此内部左移 1 位后再传给 DLL
#define LMK5B12204_SLAVE_ADDR_7BIT 0x64

//手册 9.5.5 通用寄存器烧录流程用到的寄存器
enum enRegisterAddr{
    REG_RESET = 12,       //R12 器件复位/控制，bit7 为 RESET_SW
    REG_NVM_CTRL = 157,   //R157 NVM 控制位，不写
    REG_NVM_UNLK = 164,   //R164 NVM 解锁位，不写
    REG_LAST_WRITE = 352  //R353~R435 为内部测试/诊断寄存器，不写
};

#define REG_RESET_MASK 0xA7 //R12 的掩码，掩码位为 1 的位不修改
#define REG_RESET_SW 0x80   //R12[7] RESET_SW

//I2C速率选项枚举值，具体参考JI2C界面下拉框
enum enI2C_SPPED{
    I2C_SPEED_10K = 0,
    I2C_SPEED_50K,
    I2C_SPEED_100K,
    I2C_SPEED_400K
};

//HexRegisterValues.txt 中的一行：16位寄存器地址与8位数据
typedef struct stRegItem
{
    uint16_t m_nAddr;
    uint8_t m_nValue;
} stRegItem;

class I2C_EXPORT I2C
{
public:
    I2C();

    static I2C * Instance();

    bool loadDll();

    bool InitI2C(enI2C_SPPED SPPED_TYPE);

    void UnInitI2C();

    //传入 7 位从机地址
    void SetSlaveAddr(uint8_t Addr7Bit);

    //寄存器地址为 16 位，高字节在前
    bool ReadReg(uint16_t nRegAddr,uint8_t &nValue);

    bool WriteReg(uint16_t nRegAddr,uint8_t nValue);

    //解析 TICS Pro 导出的 HexRegisterValues.txt，每行格式 R编号<Tab>0x+4位地址+2位数据
    static bool ParseHexFile(const QString &strPath,QVector<stRegItem> &VecReg,QString &strErr);

    //按手册 9.5.5 烧录：R0~R352 由低到高写入（跳过 R157、R164，R12 按掩码），
    //随后 R12[7] 先写1再写0做软复位，最后回读比对。回读不一致的寄存器记入 MismatchList
    bool ProgramConfig(const QVector<stRegItem> &VecReg,int &nWritten,QStringList &MismatchList,QString &strErr);

    //芯片完好检测：1) 读 R0~R2 比对厂商/产品 ID，显示 R3 版本号与 R4~R7 序列号；2) 对可写寄存器 R81 写入 0x55、0xAA 并回读，最后恢复原值。
    //Report 逐项返回检测结果，全部通过返回 true
    bool CheckChip(QStringList &Report);

    //按手册 9.5.6.1 把当前活动寄存器配置烧进 EEPROM（最多 100 次，不可恢复）。
    //Report 逐步返回执行情况，全部成功返回 true
    bool ProgramEeprom(QStringList &Report);

    //读取 R13（PLL/XO 状态）与 R14（DPLL 状态）并逐位解释，Report 返回每一位的含义。
    //这些位为 1 表示对应的丢失或失锁事件，全部为 0 表示正常。读取成功返回 true
    bool ReadStatus(QStringList &Report);

private:
    H_DevicesScan DevicesScan;
    H_DevOpen DevOpen;
    H_DevClose DevClose;
    H_I2CWrite I2CWrite;
    H_I2CRead I2CRead;
    H_JI2CSetVcc JI2CSetVcc;
    H_JI2CSetVio JI2CSetVio;
    H_JI2CSetSpeed JI2CSetSpeed;
    H_JI2CSetID JI2CSetID;

    QLibrary *jtoolib;

    void *m_pHandle;

    uint8_t m_SlaveAddr;
};

inline I2C * GetI2C()
{
    return I2C::Instance();
}

#endif // I2C_H
