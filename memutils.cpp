#include "memutils.h"
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>

MemUtils::MemUtils() {}

bool MemUtils::init()
{
#ifdef Q_OS_WIN
    if (PdhOpenQuery(NULL, NULL, &hQuery) != ERROR_SUCCESS) return false;

    if (PdhAddEnglishCounter(hQuery, L"\\Memory\\Available Bytes", NULL,
                             &hCounter) != ERROR_SUCCESS)
    {
        PdhCloseQuery(hQuery);
        return false;
    }

    PdhCollectQueryData(hQuery);
    initialized = true;
    return true;
#else
    initialized = true;
    return true;
#endif
}

double MemUtils::getTotal()
{
#ifdef Q_OS_WIN
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    GlobalMemoryStatusEx(&memInfo);
    return memInfo.ullTotalPhys / (1024.0 * 1024.0 * 1024.0);
#else
    QFile file("/proc/meminfo");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return 0;

    QTextStream in(&file);
    while (!in.atEnd())
    {
        QString line = in.readLine();
        if (line.startsWith("MemTotal:"))
        {
            QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            if (parts.size() > 1)
            {
                unsigned long long totalKB = parts[1].toULongLong();
                return totalKB / (1024.0 * 1024.0);
            }
        }
    }
    return 0;
#endif
}

double MemUtils::getUsage()
{
    if (!initialized) return -1;

#ifdef Q_OS_WIN
    if (PdhCollectQueryData(hQuery) != ERROR_SUCCESS) return -1;

    PDH_FMT_COUNTERVALUE available;
    if (PdhGetFormattedCounterValue(hCounter, PDH_FMT_DOUBLE, NULL,
                                    &available) != ERROR_SUCCESS)
        return -1;

    double totalMemory = getTotal() * 1024 * 1024 * 1024;
    double usageMemory = totalMemory - available.doubleValue;

    return usageMemory / (1024.0 * 1024.0 * 1024.0);
#else
    QFile file("/proc/meminfo");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return -1;

    unsigned long long totalKB = 0;
    unsigned long long availableKB = 0;

    QTextStream in(&file);
    while (!in.atEnd())
    {
        QString line = in.readLine();
        if (line.startsWith("MemTotal:"))
        {
            QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            if (parts.size() > 1) totalKB = parts[1].toULongLong();
        }
        else if (line.startsWith("MemAvailable:"))
        {
            QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            if (parts.size() > 1) availableKB = parts[1].toULongLong();
        }
    }

    if (totalKB == 0) return -1;

    unsigned long long usedKB = totalKB - availableKB;
    return usedKB / (1024.0 * 1024.0);
#endif
}
