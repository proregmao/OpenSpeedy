#include "cpuutils.h"
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>

#ifdef Q_OS_WIN
#include <intrin.h>
#endif

CpuUtils::CpuUtils() {}

bool CpuUtils::init()
{
#ifdef Q_OS_WIN
    // 创建查询
    if (PdhOpenQuery(NULL, NULL, &hQuery) != ERROR_SUCCESS) return false;

    if (PdhAddEnglishCounter(hQuery, L"\\Processor(_Total)\\% Processor Time",
                             NULL, &hCounter) != ERROR_SUCCESS)
    {
        PdhCloseQuery(hQuery);
        return false;
    }

    // 第一次采样
    PdhCollectQueryData(hQuery);
    initialized = true;
    return true;
#else
    initialized = true;
    return true;
#endif
}

double CpuUtils::getUsage()
{
    if (!initialized) return -1;

#ifdef Q_OS_WIN
    // 收集数据
    if (PdhCollectQueryData(hQuery) != ERROR_SUCCESS) return -1;

    PDH_FMT_COUNTERVALUE value;
    if (PdhGetFormattedCounterValue(hCounter, PDH_FMT_DOUBLE, NULL, &value) !=
        ERROR_SUCCESS)
        return -1;

    return value.doubleValue;
#else
    QFile file("/proc/stat");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return -1;

    QTextStream in(&file);
    QString line = in.readLine();
    if (!line.startsWith("cpu ")) return -1;

    QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    if (parts.size() < 5) return -1;

    unsigned long long user = parts[1].toULongLong();
    unsigned long long nice = parts[2].toULongLong();
    unsigned long long sys = parts[3].toULongLong();
    unsigned long long idle = parts[4].toULongLong();

    unsigned long long totalUser = user + nice;
    unsigned long long totalSys = sys;
    unsigned long long totalIdle = idle;

    double percent = 0.0;
    if (lastTotalUser != 0 || lastTotalSys != 0 || lastTotalIdle != 0)
    {
        unsigned long long diffUser = totalUser - lastTotalUser;
        unsigned long long diffSys = totalSys - lastTotalSys;
        unsigned long long diffIdle = totalIdle - lastTotalIdle;

        unsigned long long totalDiff = diffUser + diffSys + diffIdle;
        if (totalDiff > 0)
        {
            percent = (double)(diffUser + diffSys) / totalDiff * 100.0;
        }
    }

    lastTotalUser = totalUser;
    lastTotalSys = totalSys;
    lastTotalIdle = totalIdle;

    return percent;
#endif
}

QString CpuUtils::getModel()
{
#ifdef Q_OS_WIN
    int cpuInfo[4];
    char cpuBrand[48 + 1] = {0};

    // 获取CPU品牌字符串（需要调用3次CPUID）
    __cpuid(cpuInfo, 0x80000002);
    memcpy(cpuBrand, cpuInfo, sizeof(cpuInfo));

    __cpuid(cpuInfo, 0x80000003);
    memcpy(cpuBrand + 16, cpuInfo, sizeof(cpuInfo));

    __cpuid(cpuInfo, 0x80000004);
    memcpy(cpuBrand + 32, cpuInfo, sizeof(cpuInfo));

    QString result(cpuBrand);

    return result.trimmed();
#else
    QFile file("/proc/cpuinfo");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return "Unknown CPU";

    QTextStream in(&file);
    while (!in.atEnd())
    {
        QString line = in.readLine();
        if (line.startsWith("model name"))
        {
            QStringList parts = line.split(":");
            if (parts.size() > 1)
            {
                return parts[1].trimmed();
            }
        }
    }
    return "Unknown CPU";
#endif
}

CpuUtils::~CpuUtils()
{
#ifdef Q_OS_WIN
    if (hCounter) PdhRemoveCounter(hCounter);
    if (hQuery) PdhCloseQuery(hQuery);
#endif
}
