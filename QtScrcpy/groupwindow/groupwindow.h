#ifndef GROUPWINDOW_H
#define GROUPWINDOW_H

#include <QWidget>
#include <QHash>
#include <QVector>

#include "QtScrcpyCore.h"

class VideoForm;
class QHBoxLayout;
class QVBoxLayout;
class QLabel;
class QResizeEvent;

// 单台设备的显示单元：左侧投屏画面 + 右侧原生侧边工具栏（带 tooltip）。
// 主控状态由原生工具栏的 group control 按钮切换，边框高亮仅作提示。
class DeviceCell : public QWidget
{
    Q_OBJECT
public:
    explicit DeviceCell(const QString &serial, const QString &label, int index, QWidget *parent = nullptr);
    void setVideoForm(VideoForm *form);
    VideoForm *videoForm() const { return m_videoForm; }
    QString label() const { return m_label; }
    void setActive(bool active);

private:
    void updateStyle();
    void resizeEvent(QResizeEvent *event) override;

private:
    QString m_serial;
    QString m_label;
    int m_index = 0;
    VideoForm *m_videoForm = nullptr;
    QLabel *m_titleLabel = nullptr;   // 叠加在画面上的半透明信息标签（编号+名称+IP）
    QVBoxLayout *m_root = nullptr;
    QHBoxLayout *m_videoRow = nullptr;
    QWidget *m_videoHost = nullptr;   // 画面承载容器，标签浮在其上
    bool m_active = false;
};

// 群控大屏：一个主窗口内横向排开多台设备，共用原生侧边工具栏操作设备。
// 群控同步（操作广播）由每台设备工具栏上的 group control 按钮决定主控。
class GroupWindow : public QWidget
{
    Q_OBJECT
public:
    static GroupWindow &instance();

    // 由 Dialog 在设备连接成功后调用，把投屏画面嵌入本窗口
    void addDevice(const QString &serial, const QString &label, VideoForm *form);
    void removeDevice(const QString &serial);
    bool contains(const QString &serial) const;

private:
    explicit GroupWindow(QWidget *parent = nullptr);
    void rebuildLayout();
    void applyHostState();
    qsc::IDevice *device(const QString &serial);

private slots:
    void onDeviceHostChanged();

private:
    QWidget *m_page = nullptr;
    QHBoxLayout *m_rowLayout = nullptr;

    QHash<QString, DeviceCell *> m_cells;
    QVector<QString> m_order;
};

#endif // GROUPWINDOW_H
