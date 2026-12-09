#include "groupwindow.h"

#include <QPushButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QSizePolicy>
#include <QLayoutItem>
#include <QTimer>
#include <QResizeEvent>

#include "../ui/videoform.h"
#include "../ui/toolform.h"

// ---------------------------------------------------------------------------
// DeviceCell：左侧投屏 + 右侧原生工具栏
// ---------------------------------------------------------------------------
DeviceCell::DeviceCell(const QString &serial, const QString &label, int index, QWidget *parent)
    : QWidget(parent), m_serial(serial), m_label(label), m_index(index)
{
    m_root = new QVBoxLayout(this);
    m_root->setContentsMargins(4, 4, 4, 4);
    m_root->setSpacing(0);

    // 横向排布：投屏画面（含叠加标签）在左，原生侧边工具栏在右
    m_videoRow = new QHBoxLayout();
    m_videoRow->setContentsMargins(0, 0, 0, 0);
    m_videoRow->setSpacing(2);
    m_root->addLayout(m_videoRow, 1);

    // 画面容器：视频作为子控件，信息标签浮在其上方
    m_videoHost = new QWidget(this);
    auto *hostLayout = new QVBoxLayout(m_videoHost);
    hostLayout->setContentsMargins(0, 0, 0, 0);
    hostLayout->setSpacing(0);
    m_videoRow->addWidget(m_videoHost, 1);

    // 半透明信息浮层：编号 + 设备名 + IP（不拦截鼠标，避免影响投屏操作）
    m_titleLabel = new QLabel(m_videoHost);
    m_titleLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_titleLabel->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    m_titleLabel->setWordWrap(true);

    QString deviceName = m_label.section('\n', 0, 0);
    QString ip = serial.section(':', 0, 0);
    if (deviceName.isEmpty()) {
        deviceName = tr("Device");
    }
    m_titleLabel->setText(
        QString("<div style='color:#ffffff;'>"
                "<span style='font-size:26px;font-weight:bold;'>%1</span><br>"
                "<span style='font-size:17px;font-weight:bold;'>%2</span><br>"
                "<span style='font-size:13px;'>%3</span>"
                "</div>")
            .arg(QString("%1").arg(m_index + 1, 2, 10, QChar('0')), deviceName.toHtmlEscaped(), ip.toHtmlEscaped()));
    m_titleLabel->setStyleSheet(
        "background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 rgba(0,0,0,150), stop:1 rgba(0,0,0,0));"
        "padding: 4px 10px 14px 10px; border-radius: 6px;");

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    updateStyle();
}

void DeviceCell::setVideoForm(VideoForm *form)
{
    m_videoForm = form;
    if (!form) {
        return;
    }
    // 投屏画面占满容器（信息浮层已作为同容器子控件叠在上方）
    QVBoxLayout *hostLayout = qobject_cast<QVBoxLayout *>(m_videoHost->layout());
    if (hostLayout) {
        hostLayout->addWidget(form, 1);
    }
    m_titleLabel->raise();

    // 原生的侧边工具栏（返回/主页/菜单/电源/音量等，均带 tooltip）
    ToolForm *tool = form->embeddedToolForm();
    if (tool) {
        tool->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_videoRow->addWidget(tool, 0, Qt::AlignTop);
    }
}

void DeviceCell::setActive(bool active)
{
    if (m_active == active) {
        return;
    }
    m_active = active;
    updateStyle();
}

void DeviceCell::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_videoHost && m_titleLabel) {
        // 浮层宽度贴合画面容器，高度自适应内容
        m_titleLabel->setGeometry(0, 0, m_videoHost->width(), m_titleLabel->sizeHint().height());
        m_titleLabel->raise();
    }
}

void DeviceCell::updateStyle()
{
    if (m_active) {
        setStyleSheet("DeviceCell { border: 2px solid #4fc3f7; background: #232323; border-radius: 10px; }");
    } else {
        setStyleSheet("DeviceCell { border: 2px solid #000000; background: #1e1e1e; border-radius: 10px; }");
    }
}

// ---------------------------------------------------------------------------
// GroupWindow
// ---------------------------------------------------------------------------
GroupWindow &GroupWindow::instance()
{
    static GroupWindow inst;
    return inst;
}

GroupWindow::GroupWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(tr("Group Control Wall"));
    resize(1360, 720);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(0);

    // 所有设备横向排在一行，均匀占满窗口宽度
    m_page = new QWidget(this);
    m_rowLayout = new QHBoxLayout(m_page);
    m_rowLayout->setContentsMargins(0, 0, 0, 0);
    m_rowLayout->setSpacing(6);
    root->addWidget(m_page, 1);

    // 原生工具栏的 group control 按钮切换主控后，边框高亮自动跟随
    auto *refreshTimer = new QTimer(this);
    connect(refreshTimer, &QTimer::timeout, this, &GroupWindow::onDeviceHostChanged);
    refreshTimer->start(400);
}

qsc::IDevice *GroupWindow::device(const QString &serial)
{
    return qsc::IDeviceManage::getInstance().getDevice(serial);
}

bool GroupWindow::contains(const QString &serial) const
{
    return m_cells.contains(serial);
}

void GroupWindow::addDevice(const QString &serial, const QString &label, VideoForm *form)
{
    if (!form || m_cells.contains(serial)) {
        return;
    }

    if (!m_order.contains(serial)) {
        m_order.append(serial);
    }
    const int index = m_order.indexOf(serial);
    DeviceCell *cell = new DeviceCell(serial, label, index, m_page);
    cell->setVideoForm(form);
    m_cells.insert(serial, cell);
    rebuildLayout();
    applyHostState();
}

void GroupWindow::removeDevice(const QString &serial)
{
    DeviceCell *cell = m_cells.value(serial, nullptr);
    if (!cell) {
        return;
    }
    m_rowLayout->removeWidget(cell);
    m_cells.remove(serial);
    m_order.removeAll(serial);
    cell->deleteLater();
    rebuildLayout();
}

void GroupWindow::rebuildLayout()
{
    // 先移除所有 cell（不销毁），再按一行横向重新排布，均分宽度
    for (DeviceCell *cell : m_cells) {
        m_rowLayout->removeWidget(cell);
    }
    for (int i = 0; i < m_order.size(); ++i) {
        const QString serial = m_order.at(i);
        DeviceCell *cell = m_cells.value(serial, nullptr);
        if (!cell) {
            continue;
        }
        m_rowLayout->addWidget(cell, 1);
    }
}

void GroupWindow::applyHostState()
{
    for (auto it = m_cells.constBegin(); it != m_cells.constEnd(); ++it) {
        DeviceCell *cell = it.value();
        VideoForm *form = cell ? cell->videoForm() : nullptr;
        cell->setActive(form && form->isHost());
    }
}

void GroupWindow::onDeviceHostChanged()
{
    applyHostState();
}
