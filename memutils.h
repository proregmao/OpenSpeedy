#ifndef MEMUTILS_H
#define MEMUTILS_H
#include <QtGlobal>

#ifdef Q_OS_WIN
#include <windows.h>
#include <pdh.h>
#endif

class MemUtils
{
   private:
#ifdef Q_OS_WIN
    PDH_HQUERY hQuery = NULL;
    PDH_HCOUNTER hCounter = NULL;
#endif
    bool initialized = false;

   public:
    MemUtils();

    bool init();

    double getTotal();

    double getUsage();
};

#endif  // MEMUTILS_H
