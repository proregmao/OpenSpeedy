#ifndef SYSUTILS_H
#define SYSUTILS_H

#include <QString>
#include <QList>
#include <QSet>

#ifdef Q_OS_WIN
#include <windows.h>
#else
#include <cstdint>
#include <sys/types.h>
// Define Windows types for Linux compatibility
typedef uint32_t DWORD;
typedef size_t SIZE_T;
#ifndef MAX_PATH
#define MAX_PATH 260
#endif
// Priority constants mapping
#define HIGH_PRIORITY_CLASS 13
#define NORMAL_PRIORITY_CLASS 8
#define IDLE_PRIORITY_CLASS 4
#define REALTIME_PRIORITY_CLASS 24
#endif

struct ProcessInfo
{
    DWORD pid;
    DWORD parentPid;
    QString name;
    DWORD threadCount;
    bool is64Bit;
    DWORD priorityClass;
    SIZE_T memoryUsage;
};

class sysutils
{
public:
    // Get list of running processes
    static QList<ProcessInfo> getProcessList();
    
    // Get executable path for a process
    static QString getProcessPath(DWORD processId);
    
    // Check if process is protected (e.g. anti-cheat or system)
    static bool checkProcessProtection(DWORD processId);
    
    // Enable system privileges (Windows only, no-op on Linux usually)
    static bool enableAllPrivilege();
    
    // Get OS version string
    static QString getOSVersion();

#ifdef Q_OS_WIN
    static bool injectDll(DWORD processId, const std::wstring& dllPath);
    static bool unhookDll(DWORD processId, const std::wstring& dllPath);
    static bool checkDllExist(DWORD processId, const std::wstring& dllPath);
#else
    static bool injectDll(DWORD processId, const QString& dllPath);
    static bool unhookDll(DWORD processId, const QString& dllPath);
    static void changeSpeed(double factor);
#endif
};

#endif // SYSUTILS_H
