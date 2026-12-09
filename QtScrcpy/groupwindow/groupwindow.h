#ifndef GROUPWINDOW_H
#define GROUPWINDOW_H

#include <QWidget>
#include <QHash>
#include <QVector>

#include "QtScrcpyCore.h"

class VideoForm;
class QStackedWidget;
class QGridLayout;
class QVBoxLayout;
class QHBoxLayout;
class QPushButton;
class QCheckBox;
class QLabel;

// 单台设备的显示单元：内嵌投屏画面 + 独立的底部导航栏
class DeviceCell : public QWidget
{
    Q_OBJECT
public:
    explicit DeviceCell(const QString &serial, const QString &label, QWidget *parent = nullptr);
    void setVideoForm(VideoForm *form);
    VideoForm *videoForm() const { return m_videoForm; }
    void setActive(bool active);
    QString label() const { return m_label; }

private slots:
    void onBack();
    void onHome();
    void onMenu();
    void onAppSwitch();
    void onPower();
    void onVolumeUp();
    void onVolumeDown();
    void onScreenshot();
    void onFullScreen();

private:
    void updateStyle();
    qsc::IDevice *device();

private:
    QString m_serial;
    QString m_label;
    VideoForm *m_videoForm = nullptr;
    QLabel *m_titleLabel = nullptr;
    QVBoxLayout *m_root = nullptr;
    QVBoxLayout *m_videoContainer = nullptr;
    bool m_active = false;
};

// 群控大屏：一个主窗口内同时显示多台设备，底部导航栏可切换主控设备，
// 支持“宫格同屏”与“单机大屏”两种视图，并可开启群控同步（操作广播到所有设备）。
class GroupWindow : public QWidget
{
    Q_OBJECT
public:
    static GroupWindow &instance();

    // 由 Dialog 在设备连接成功后调用，把投屏画面嵌入本窗口
    void addDevice(const QString &serial, const QString &label, VideoForm *form);
    void removeDevice(const QString &serial);
    bool contains(const QString &serial) const;
    QString activeSerial() const;

public slots:
    void showGrid();
    void showSingle(const QString &serial);
    void setGroupControl(bool enabled);

private slots:
    void onNavButtonClicked();
    void onModeGrid();
    void onModeSingle();
    void onSyncToggled(bool checked);
    void onBroadcastBack();
    void onBroadcastHome();
    void onBroadcastMenu();
    void onBroadcastPower();

private:
    explicit GroupWindow(QWidget *parent = nullptr);
    void rebuildGrid();
    void refreshNavButtons();
    void applyHostState();
    qsc::IDevice *device(const QString &serial);

private:
    QStackedWidget *m_stack = nullptr;
    QWidget *m_gridPage = nullptr;
    QGridLayout *m_gridLayout = nullptr;
    QHBoxLayout *m_navLayout = nullptr;
    QCheckBox *m_syncCheck = nullptr;
    QPushButton *m_gridBtn = nullptr;
    QPushButton *m_singleBtn = nullptr;

    QHash<QString, DeviceCell *> m_cells;
    QVector<QString> m_order;
    QString m_activeSerial;
    bool m_groupMode = false;
    bool m_singleView = false;
};

#endif // GROUPWINDOW_H
