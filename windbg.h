#ifndef WINDBG_H
#define WINDBG_H

#include <QtGlobal>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dbghelp.h>
#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QString>
#pragma comment(lib, "dbghelp.lib")

inline LONG WINAPI createMiniDump(EXCEPTION_POINTERS* pException)
{
    QString dumpPath = QCoreApplication::applicationDirPath() + "/crash_dumps";
    QDir dir;
    if (!dir.exists(dumpPath))
    {
        dir.mkpath(dumpPath);
    }

    QString timestamp =
      QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss");
    QString dumpFile = dumpPath + QString("/crash_%1.dmp").arg(timestamp);

    HANDLE hFile = CreateFileW((LPCWSTR)dumpFile.utf16(), GENERIC_WRITE, 0,
                               NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);

    if (hFile != INVALID_HANDLE_VALUE)
    {
        MINIDUMP_EXCEPTION_INFORMATION mdei;
        mdei.ThreadId = GetCurrentThreadId();
        mdei.ExceptionPointers = pException;
        mdei.ClientPointers = FALSE;

        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hFile,
                          MiniDumpNormal, &mdei, NULL, NULL);

        CloseHandle(hFile);
        qDebug() << "Crash dump created:" << dumpFile;
    }

    return EXCEPTION_EXECUTE_HANDLER;
}
#else
// No-op on non-Windows platforms
inline void* createMiniDump(void*) { return nullptr; }
#endif

#endif  // WINDBG_H
