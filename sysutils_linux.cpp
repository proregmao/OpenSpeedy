#include "sysutils.h"
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QProcess>
#include <QDebug>
#include <unistd.h>
#include <sys/utsname.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <semaphore.h>

QList<ProcessInfo> sysutils::getProcessList()
{
    QList<ProcessInfo> processList;
    QDir procDir("/proc");
    QStringList entries = procDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);

    for (const QString &entry : entries)
    {
        bool ok;
        DWORD pid = entry.toUInt(&ok);
        if (!ok) continue;

        ProcessInfo info;
        info.pid = pid;
        
        // Read /proc/[pid]/stat
        QFile statFile(QString("/proc/%1/stat").arg(pid));
        if (statFile.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            QString content = statFile.readAll();
            // Format: pid (name) state ppid ...
            // Name is in parentheses
            int firstParen = content.indexOf('(');
            int lastParen = content.lastIndexOf(')');
            
            if (firstParen != -1 && lastParen != -1)
            {
                info.name = content.mid(firstParen + 1, lastParen - firstParen - 1);
                QString rest = content.mid(lastParen + 2);
                QTextStream stream(&rest);
                QString state;
                stream >> state >> info.parentPid;
                
                // Skip to priority (item 18 in 1-based index, so skip 13 more items after ppid)
                // ppid is item 4.
                // 5: pgrp, 6: session, 7: tty_nr, 8: tpgid, 9: flags, 10: minflt, 11: cminflt, 12: majflt, 13: cmajflt, 14: utime, 15: stime, 16: cutime, 17: cstime, 18: priority
                for(int i=0; i<13; ++i) {
                    QString tmp;
                    stream >> tmp;
                }
                long priority;
                stream >> priority;
                info.priorityClass = (DWORD)priority; // This is nice value usually
            }
            statFile.close();
        }
        
        // Read /proc/[pid]/status for memory
        QFile statusFile(QString("/proc/%1/status").arg(pid));
        if (statusFile.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            while (!statusFile.atEnd())
            {
                QString line = statusFile.readLine();
                if (line.startsWith("VmRSS:"))
                {
                    QStringList parts = line.split(QRegExp("\\s+"), QString::SkipEmptyParts);
                    if (parts.size() >= 2)
                    {
                        // Value in kB
                        info.memoryUsage = parts[1].toULong() * 1024;
                    }
                }
                else if (line.startsWith("Threads:"))
                {
                     QStringList parts = line.split(QRegExp("\\s+"), QString::SkipEmptyParts);
                     if (parts.size() >= 2)
                     {
                         info.threadCount = parts[1].toUInt();
                     }
                }
            }
            statusFile.close();
        }
        
        // Check architecture (simple heuristic: check if exe is 64-bit)
        // For now assume system arch
        info.is64Bit = true; // TODO: Check ELF header of /proc/[pid]/exe
        
        processList.append(info);
    }
    return processList;
}

QString sysutils::getProcessPath(DWORD processId)
{
    char buf[MAX_PATH];
    QString linkPath = QString("/proc/%1/exe").arg(processId);
    ssize_t len = readlink(linkPath.toStdString().c_str(), buf, sizeof(buf)-1);
    if (len != -1)
    {
        buf[len] = '\0';
        return QString::fromUtf8(buf);
    }
    return QString();
}

bool sysutils::checkProcessProtection(DWORD processId)
{
    // On Linux, if we can't read /proc/[pid]/exe, we probably can't touch it
    QString linkPath = QString("/proc/%1/exe").arg(processId);
    QFile f(linkPath);
    if (!f.exists()) return true;
    // Also check user ownership? For now simple check.
    return false;
}

bool sysutils::enableAllPrivilege()
{
    // No-op on Linux, need to run as root
    return true;
}

QString sysutils::getOSVersion()
{
    struct utsname buffer;
    if (uname(&buffer) != 0) {
        return "Linux (Unknown)";
    }
    return QString("%1 %2").arg(buffer.sysname).arg(buffer.release);
}

bool sysutils::injectDll(DWORD processId, const QString& dllPath)
{
    // Use GDB to inject the shared library
    // Command: gdb -n -q -batch -ex "attach <PID>" -ex "call ((void*(*)(const char*, int))dlopen)(\"<DLLPATH>\", 1)" -ex "detach" -ex "quit"
    
    QString gdbCmd = "gdb";
    QStringList args;
    args << "-n" << "-q" << "-batch";
    args << "-ex" << QString("attach %1").arg(processId);
    // RTLD_LAZY = 1
    args << "-ex" << QString("call ((void*(*)(const char*, int))dlopen)(\"%1\", 1)").arg(dllPath);
    args << "-ex" << "detach";
    args << "-ex" << "quit";
    
    QProcess gdb;
    gdb.start(gdbCmd, args);
    if (!gdb.waitForStarted()) {
        qDebug() << "Failed to start GDB";
        return false;
    }
    
    if (!gdb.waitForFinished()) {
        qDebug() << "GDB timed out";
        return false;
    }
    
    if (gdb.exitCode() != 0) {
        qDebug() << "GDB failed with exit code" << gdb.exitCode();
        qDebug() << gdb.readAllStandardError();
        return false;
    }
    
    return true;
}

bool sysutils::unhookDll(DWORD processId, const QString& dllPath)
{
    qDebug() << "Unhooking not fully implemented for Linux yet (requires tracking dlopen handle)";
    return false;
}

void sysutils::changeSpeed(double factor)
{
    // Use shared memory to communicate speed factor
    const char* shm_name = "/openspeedy_speed_factor";
    int fd = shm_open(shm_name, O_CREAT | O_RDWR, 0666);
    if (fd == -1) {
        qDebug() << "Failed to open shared memory";
        return;
    }
    
    if (ftruncate(fd, sizeof(double)) == -1) {
        qDebug() << "Failed to truncate shared memory";
        close(fd);
        return;
    }
    
    void* ptr = mmap(0, sizeof(double), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        qDebug() << "Failed to mmap shared memory";
        close(fd);
        return;
    }
    
    double* shared_factor = (double*)ptr;
    *shared_factor = factor;
    
    munmap(ptr, sizeof(double));
    close(fd);
}
