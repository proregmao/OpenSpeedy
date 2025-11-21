#ifndef CPUUTILS_H
#define CPUUTILS_H

#include <QString>
#include <QtGlobal>

#ifdef Q_OS_WIN
#include <windows.h>
#include <pdh.h>
#endif

class CpuUtils
{
   private:
#ifdef Q_OS_WIN
    PDH_HQUERY hQuery = NULL;
    PDH_HCOUNTER hCounter = NULL;
#else
    unsigned long long lastTotalUser = 0;
    unsigned long long lastTotalUserLow = 0;
    unsigned long long lastTotalSys = 0;
    unsigned long long lastTotalIdle = 0;
#endif
    bool initialized = false;

   public:
    CpuUtils();

    ~CpuUtils();

    bool init();

    double getUsage();

    QString getModel();
};

#endif  // CPUUTILS_H
