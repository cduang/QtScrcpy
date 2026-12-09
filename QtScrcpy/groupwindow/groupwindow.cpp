#include "groupwindow.h"

#include <QPushButton>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QSizePolicy>
#include <QLayoutItem>
#include <QTimer>

#include "../ui/videoform.h"
#include "../ui/toolform.h"

// ---------------------------------------------------------------------------
// DeviceCell：左侧投屏 + 右侧原生工具栏
// ---------------------------------------------------------------------------
DeviceCell::DeviceCell(const QString &serial, const QString &label, QWidget *parent)
    : QWidget(parent), m_serial(serial), m_label(label)
{
    m_root = new QVBoxLayout(this);
    m_root->setContentsMargins(4, 4, 4, 4);
    m_root->setSpacing(4);

    m_titleLabel = new QLabel(m_label, this);
    m_titleLabel->setAlignment(Qt::AlignCenter);
    m_root->addWidget(m_titleLabel);

    // 横向排布：投屏画面在左，原生侧边工具栏在右
    m_videoRow = new QHBoxLayout();
    m_videoRow->setContentsMargins(0, 0, 0, 0);
    m_videoRow->setSpacing(2);
    m_root->addLayout(m_videoRow, 1);

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    updateStyle();
}

void DeviceCell::setVideoForm(VideoForm *form)
{
    m_videoForm = form;
    if (!form) {
        return;
    }
    // 投屏画面占满剩余宽度
    m_videoRow->addWidget(form, 1);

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

void DeviceCell::updateStyle()
{
    if (m_active) {
        setStyleSheet("DeviceCell { border: 2px solid #0078d4; background: #232323; border-radius: 6px; }");
    } else {
        setStyleSheet("DeviceCell { border: 1px solid #3c3c3c; background: #1e1e1e; border-radius: 6px; }");
    }
    if (m_titleLabel) {
        m_titleLabel->setStyleSheet(m_active ? "color: #4fc3f7; font-weight: bold;" : "color: #cccccc;");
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

    DeviceCell *cell = new DeviceCell(serial, label, m_page);
    cell->setVideoForm(form);
    m_cells.insert(serial, cell);
    if (!m_order.contains(serial)) {
        m_order.append(serial);
    }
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
