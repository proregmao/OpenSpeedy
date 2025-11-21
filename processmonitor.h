#ifndef PROCESSMONITOR_H
#define PROCESSMONITOR_H

#include "sysutils.h"
#include <QLabel>
#include <QMap>
#include <QObject>
#include <QProcess>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <QTreeWidget>
#include <QtGlobal>

#ifdef Q_OS_WIN
#include <windows.h>
#include <tlhelp32.h>
#endif

#define CONFIG_TARGETNAMES_KEY "ProcessMonitor/TargetNames"

class ProcessMonitor : public QObject
{
    Q_OBJECT
   public:
    explicit ProcessMonitor(QSettings *settings,
                            QTreeWidget *treeWidget,
                            QLabel *treeStatusLabel,
                            QLabel *injector32StatusLabel,
                            QLabel *injector64StatusLabel,

                            QObject *parent = nullptr);
    ~ProcessMonitor();

    // 设置刷新间隔（毫秒）
    void setInterval(int msec);
    // 设置过滤
    void setFilter(QString processName);

    void changeSpeed(double factor);

   public slots:
    // 定时刷新槽函数
    void refresh();

    void start();

   private slots:
    void onItemChanged(QTreeWidgetItem *item, int column);

   private:
    QTreeWidget *m_treeWidget;
    QLabel *m_treeStatusLabel;
    QLabel *m_injector32StatusLabel;
    QLabel *m_injector64StatusLabel;
    QString m_filter;
    QTimer *m_timer = nullptr;
    QString m_dllPath;

#ifdef Q_OS_WIN
    QProcess *m_bridge32;
    QProcess *m_bridge64;
#endif

    QSettings *m_settings;

    // 图标缓存
    QHash<QString, QIcon> m_iconCache;

    // 存储进程ID到TreeWidgetItem的映射
#ifdef Q_OS_WIN
    QMap<DWORD, QTreeWidgetItem *> m_processItems;
#else
    QMap<unsigned long, QTreeWidgetItem *> m_processItems;
#endif

    // 存储需要加速的进程
    QSet<QString> m_targetNames;

    void init();

    void dump();

    void update(const QList<ProcessInfo> &processList);

#ifdef Q_OS_WIN
    void injectDll(DWORD processId, bool is64Bit);

    void unhookDll(DWORD processId, bool is64Bit);
#else
    void injectDll(unsigned long processId, bool is64Bit);

    void unhookDll(unsigned long processId, bool is64Bit);
#endif

#ifdef Q_OS_WIN
    void startBridge32();

    void startBridge64();

    void healthcheckBridge();

    void terminalBridge();
#endif

    // 获取进程图标
    static QIcon getProcessIcon(QString processPath);

    static QIcon getDefaultIcon(const QString &processName);

#ifdef Q_OS_WIN
    QIcon getProcessIconCached(DWORD proccessId);
#else
    QIcon getProcessIconCached(unsigned long proccessId);
#endif
};

#endif  // PROCESSMONITOR_H
