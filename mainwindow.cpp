#include "./ui_mainwindow.h"
#include "mainwindow.h"
#include <QCloseEvent>
#include <QDateTime>
#include <QDebug>
#include <QMessageBox>
#include <QScreen>
#include <QStyle>
#include "sysutils.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

MainWindow::MainWindow(QWidget* parent)
  : QMainWindow(parent)
  , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    init();
}

MainWindow::~MainWindow()
{
#ifdef Q_OS_WIN
    QApplication::instance()->removeNativeEventFilter(this);
#endif
    m_thread->quit();
    m_thread->wait();
    delete m_settings;
    delete m_aboutDlg;
    delete m_preferenceDlg;
    delete m_processMonitor;
    delete m_cpu;
    delete m_mem;
    delete ui;
}

void
MainWindow::refresh()
{
    ui->cpuContent->setText(QString("<span style='color:blue'>%1%</span>")
                              .arg(m_cpu->getUsage(), 5, 'f', 1, ' '));

    double memUsage = m_mem->getUsage();
    double memTotal = m_mem->getTotal();
    ui->memContent->setText(
      QString("<span style='color:blue'>(%1G / %2G) %3%</span>")
        .arg(memUsage, 0, 'f', 1)
        .arg(memTotal, 0, 'f', 1)
        .arg(memUsage / memTotal * 100, 4, 'f', 1));
}

void
MainWindow::on_sliderCtrl_valueChanged(int value)
{
    double factor = speedFactor(value);

    m_processMonitor->changeSpeed(factor);

    if (factor >= 1.0)
    {
        ui->sliderCtrl->setToolTip(QString("%1倍").arg(factor, 0, 'f', 2));
        ui->sliderLabel->setText(QString("x %1倍").arg(factor, 0, 'f', 2));
    }
    else
    {
        ui->sliderCtrl->setToolTip(QString("%1倍").arg(factor, 0, 'f', 4));
        ui->sliderLabel->setText(QString("x %1倍").arg(factor, 0, 'f', 4));
    }
    m_settings->setValue(CONFIG_SLIDERVALUE_KEY, value);
    m_settings->sync();
}

void
MainWindow::on_processNameFilter_textChanged(const QString& text)
{
    m_processMonitor->setFilter(text);
}

void
MainWindow::iconActivated(QSystemTrayIcon::ActivationReason reason)
{
    {
        switch (reason)
        {
            case QSystemTrayIcon::Trigger: // 单击
                if (isVisible())
                    hide();
                else
                {
                    show();
                    showNormal();
                    activateWindow();
                }
                break;
            case QSystemTrayIcon::DoubleClick: // 双击
                show();
                showNormal();
                activateWindow();
                break;
            default:
                break;
        }
    }
}

void
MainWindow::createTray()
{
    // 创建系统托盘图标
    trayIcon = new QSystemTrayIcon(this);
#ifdef Q_OS_WIN
    trayIcon->setIcon(QIcon(":/icons/images/icon.ico"));
#else
    trayIcon->setIcon(QIcon(":/icons/images/logo.png"));
#endif
    trayIcon->setToolTip("OpenSpeedy");

    // 创建托盘菜单
    trayMenu = new QMenu(this);

    // 创建动作
    showAction = new QAction("显示", this);
    hideAction = new QAction("隐藏", this);
    quitAction = new QAction("退出", this);

    // 连接信号和槽
    connect(showAction,
            &QAction::triggered,
            this,
            [&]
            {
                showNormal();
                activateWindow();
            });
    connect(hideAction, &QAction::triggered, this, &MainWindow::hide);
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

    // 添加动作到菜单
    trayMenu->addAction(showAction);
    trayMenu->addAction(hideAction);
    trayMenu->addSeparator();
    trayMenu->addAction(quitAction);

    // 设置托盘图标的菜单
    trayIcon->setContextMenu(trayMenu);

    // 处理托盘图标的点击事件
    connect(
      trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::iconActivated);

    // 显示托盘图标
    trayIcon->show();
}

double
MainWindow::speedFactor(int sliderValue)
{
    double factor = 1.0;
    if (sliderValue > 0.0)
    {
        factor = 1.0 + (double)sliderValue / 100;
    }
    else if (sliderValue < 0.0)
    {
        factor = 1.0 + (double)sliderValue / 10000;
    }
    else
    {
        factor = 1.0;
    }

    return factor;
}

int
MainWindow::sliderValue(double speedFactor)
{
    int sliderValue = 0;
    if (speedFactor > 1.0)
    {
        sliderValue = (speedFactor - 1.0) * 100;
    }
    else if (speedFactor < 1.0)
    {
        sliderValue = (1.0 - speedFactor) * 10000;
    }
    else
    {
        sliderValue = 0;
    }

    return sliderValue;
}

void
MainWindow::recreateTray()
{
    qDebug() << "重绘托盘";
    adjustSize();
    delete trayMenu;
    delete trayIcon;
    delete showAction;
    delete hideAction;
    delete quitAction;
    createTray();
}

void
MainWindow::init()
{
    m_settings =
      new QSettings(QCoreApplication::applicationDirPath() + "/config.ini",
                    QSettings::IniFormat);

    m_aboutDlg = new AboutDialog();
#ifdef Q_OS_WIN
    m_preferenceDlg = new PreferenceDialog((HWND)winId(),
#else
    m_preferenceDlg = new PreferenceDialog(winId(),
#endif
                                           m_settings,
                                           ui->increaseSpeedLabel,
                                           ui->decreaseSpeedLabel,
                                           ui->resetSpeedLabel,
                                           nullptr);

#ifdef Q_OS_WIN
    // 安装本地事件过滤器以处理全局快捷键
    QApplication::instance()->installNativeEventFilter(this);
#endif

    m_processMonitor = new ProcessMonitor(m_settings,
                                          ui->processMonitorWidget,
                                          ui->processMonitorLabel,
                                          ui->injector32Status,
                                          ui->injector64Status,
                                          nullptr);
    m_thread = new QThread(this);

    connect(
      m_thread, &QThread::started, m_processMonitor, &ProcessMonitor::start);
    connect(
      m_thread, &QThread::finished, m_processMonitor, &QObject::deleteLater);
    connect(m_thread, &QThread::finished, m_thread, &QThread::deleteLater);
    connect(QGuiApplication::primaryScreen(),
            &QScreen::logicalDotsPerInchChanged,
            this,
            &MainWindow::recreateTray);
    m_thread->start();
    m_processMonitor->start();

    createTray();
    QApplication::setQuitOnLastWindowClosed(false);

    ui->osContent->setText(sysutils::getOSVersion());
    m_cpu = new CpuUtils();
    m_cpu->init();
    m_mem = new MemUtils();
    m_mem->init();
    m_timer = new QTimer();

    refresh();
    connect(m_timer, &QTimer::timeout, this, &MainWindow::refresh);
    m_timer->start(1000);

    /* 读取slider值 */
    int value = qBound(ui->sliderCtrl->minimum(),
                       m_settings->value(CONFIG_SLIDERVALUE_KEY, 0).toInt(),
                       ui->sliderCtrl->maximum());

    ui->sliderCtrl->setValue(value);

    /* 首选项菜单 */
    connect(ui->menuPreference,
            &QMenu::aboutToShow,
            [this]
            {
                ui->menuPreference->hide();
                QTimer::singleShot(50,
                                   [this]()
                                   {
                                       m_preferenceDlg->show();
                                       m_preferenceDlg->activateWindow();
                                       m_preferenceDlg->raise();
                                   });
            });

    /* 关于菜单 */
    connect(ui->menuAbout,
            &QMenu::aboutToShow,
            [this]
            {
                ui->menuAbout->hide();
                QTimer::singleShot(50,
                                   [this]()
                                   {
                                       m_aboutDlg->show();
                                       m_aboutDlg->activateWindow();
                                       m_aboutDlg->raise();
                                   });
            });
}

void
MainWindow::closeEvent(QCloseEvent* event)
{
    // 如果托盘图标可见，则隐藏窗口而不是关闭
    if (trayIcon->isVisible())
    {
        hide();

        // 阻止事件继续传播，防止应用关闭
        event->ignore();
    }
    else
    {
        // 如果没有托盘图标，则正常关闭
        event->accept();
    }
}

bool
MainWindow::nativeEventFilter(const QByteArray& eventType,
                              void* message,
                              long* result)
{
    Q_UNUSED(result)

#ifdef Q_OS_WIN
    if (eventType == "windows_generic_MSG" ||
        eventType == "windows_dispatcher_MSG")
    {
        MSG* msg = static_cast<MSG*>(message);

        if (msg->message == WM_HOTKEY)
        {
            static qint64 lastSoundTime = 0;
            qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
            bool canPlaySound = (currentTime - lastSoundTime > 100);
            int hotkeyId = msg->wParam;

            switch (hotkeyId)
            {
                case HOTKEY_INCREASE_SPEED:
                {
                    int currentValue = ui->sliderCtrl->value();
                    if (currentValue < ui->sliderCtrl->maximum())
                    {
                        if (canPlaySound)
                        {
                            Beep(400, 5);
                            lastSoundTime = currentTime;
                        }
                        ui->sliderCtrl->setValue(
                          currentValue + m_preferenceDlg->getIncreaseStep());
                        qDebug()
                          << "全局快捷键: 增加速度到"
                          << speedFactor(currentValue +
                                         m_preferenceDlg->getIncreaseStep());
                    }
                }
                break;

                case HOTKEY_DECREASE_SPEED:
                {
                    int currentValue = ui->sliderCtrl->value();
                    if (currentValue > ui->sliderCtrl->minimum())
                    {
                        if (canPlaySound)
                        {
                            Beep(400, 5);
                            lastSoundTime = currentTime;
                        }
                        ui->sliderCtrl->setValue(
                          currentValue - m_preferenceDlg->getDecreaseStep());
                        qDebug()
                          << "全局快捷键: 降低速度到"
                          << speedFactor(currentValue -
                                         m_preferenceDlg->getDecreaseStep());
                    }
                }
                break;

                case HOTKEY_RESET_SPEED:
                    if (canPlaySound)
                    {
                        Beep(1600, 5);
                        lastSoundTime = currentTime;
                    }
                    ui->sliderCtrl->setValue(0);
                    qDebug() << "全局快捷键: 重置速度";
                    break;
                case HOTKEY_SHIFT1:
                    if (canPlaySound)
                    {
                        Beep(1600, 5);
                        lastSoundTime = currentTime;
                    }
                    ui->sliderCtrl->setValue(
                      sliderValue(m_preferenceDlg->getShift1()));
                    break;
                case HOTKEY_SHIFT2:
                    if (canPlaySound)
                    {
                        Beep(1600, 5);
                        lastSoundTime = currentTime;
                    }
                    ui->sliderCtrl->setValue(
                      sliderValue(m_preferenceDlg->getShift2()));
                    break;
                case HOTKEY_SHIFT3:
                    if (canPlaySound)
                    {
                        Beep(1600, 5);
                        lastSoundTime = currentTime;
                    }
                    ui->sliderCtrl->setValue(
                      sliderValue(m_preferenceDlg->getShift3()));
                    break;
                case HOTKEY_SHIFT4:
                    if (canPlaySound)
                    {
                        Beep(1600, 5);
                        lastSoundTime = currentTime;
                    }
                    ui->sliderCtrl->setValue(
                      sliderValue(m_preferenceDlg->getShift4()));
                    break;
                case HOTKEY_SHIFT5:
                    if (canPlaySound)
                    {
                        Beep(1600, 5);
                        lastSoundTime = currentTime;
                    }
                    ui->sliderCtrl->setValue(
                      sliderValue(m_preferenceDlg->getShift5()));
                    break;
            }

            return true; // 事件已处理
        }
    }
#endif

    return false; // 让其他过滤器处理
}
