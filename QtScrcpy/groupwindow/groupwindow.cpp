#include "groupwindow.h"

#include <QPushButton>
#include <QCheckBox>
#include <QLabel>
#include <QStackedWidget>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QSizePolicy>
#include <QLayoutItem>

#include "../ui/videoform.h"

// ---------------------------------------------------------------------------
// DeviceCell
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

    m_videoContainer = new QVBoxLayout();
    m_videoContainer->setContentsMargins(0, 0, 0, 0);
    m_root->addLayout(m_videoContainer, 1);

    // 每台设备各自的底部导航栏
    QHBoxLayout *nav = new QHBoxLayout();
    nav->setContentsMargins(0, 0, 0, 0);
    nav->setSpacing(2);
    auto addBtn = [this, nav](const QString &text, void (DeviceCell::*slot)()) {
        QPushButton *btn = new QPushButton(text, this);
        btn->setObjectName(text);
        btn->setMinimumHeight(28);
        connect(btn, &QPushButton::clicked, this, slot);
        nav->addWidget(btn);
    };
    addBtn(tr("Back"), &DeviceCell::onBack);
    addBtn(tr("Home"), &DeviceCell::onHome);
    addBtn(tr("Menu"), &DeviceCell::onMenu);
    addBtn(tr("Recent"), &DeviceCell::onAppSwitch);
    addBtn(tr("Power"), &DeviceCell::onPower);
    addBtn(tr("Vol+"), &DeviceCell::onVolumeUp);
    addBtn(tr("Vol-"), &DeviceCell::onVolumeDown);
    addBtn(tr("Snap"), &DeviceCell::onScreenshot);
    m_root->addLayout(nav);

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    updateStyle();
}

qsc::IDevice *DeviceCell::device()
{
    return qsc::IDeviceManage::getInstance().getDevice(m_serial);
}

void DeviceCell::setVideoForm(VideoForm *form)
{
    m_videoForm = form;
    if (m_videoForm) {
        m_videoContainer->addWidget(m_videoForm, 1);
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

void DeviceCell::onBack()      { if (auto d = device()) d->postGoBack(); }
void DeviceCell::onHome()      { if (auto d = device()) d->postGoHome(); }
void DeviceCell::onMenu()      { if (auto d = device()) d->postGoMenu(); }
void DeviceCell::onAppSwitch() { if (auto d = device()) d->postAppSwitch(); }
void DeviceCell::onPower()     { if (auto d = device()) d->postPower(); }
void DeviceCell::onVolumeUp()  { if (auto d = device()) d->postVolumeUp(); }
void DeviceCell::onVolumeDown(){ if (auto d = device()) d->postVolumeDown(); }
void DeviceCell::onScreenshot(){ if (auto d = device()) d->screenshot(); }
void DeviceCell::onFullScreen()
{
    GroupWindow::instance().showSingle(m_serial);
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
    resize(1280, 760);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(6);

    m_stack = new QStackedWidget(this);

    // 唯一的多屏页面：所有设备单元都放在同一个宫格布局中。
    // “单机大屏”通过隐藏其它单元实现，避免跨容器 reparent 带来的风险。
    m_gridPage = new QWidget(m_stack);
    m_gridLayout = new QGridLayout(m_gridPage);
    m_gridLayout->setContentsMargins(0, 0, 0, 0);
    m_gridLayout->setSpacing(6);
    m_stack->addWidget(m_gridPage);
    m_stack->setCurrentWidget(m_gridPage);

    root->addWidget(m_stack, 1);

    // 底部全局导航栏
    QHBoxLayout *bottom = new QHBoxLayout();
    bottom->setContentsMargins(0, 0, 0, 0);
    bottom->setSpacing(6);

    m_gridBtn = new QPushButton(tr("Grid"), this);
    m_gridBtn->setCheckable(true);
    m_gridBtn->setChecked(true);
    m_singleBtn = new QPushButton(tr("Single"), this);
    m_singleBtn->setCheckable(true);
    connect(m_gridBtn, &QPushButton::clicked, this, &GroupWindow::onModeGrid);
    connect(m_singleBtn, &QPushButton::clicked, this, &GroupWindow::onModeSingle);
    bottom->addWidget(m_gridBtn);
    bottom->addWidget(m_singleBtn);

    m_navLayout = new QHBoxLayout();
    m_navLayout->setSpacing(4);
    bottom->addLayout(m_navLayout, 1);

    m_syncCheck = new QCheckBox(tr("Group Sync"), this);
    connect(m_syncCheck, &QCheckBox::toggled, this, &GroupWindow::onSyncToggled);
    bottom->addWidget(m_syncCheck);

    QPushButton *backAll = new QPushButton(tr("All Back"), this);
    QPushButton *homeAll = new QPushButton(tr("All Home"), this);
    QPushButton *menuAll = new QPushButton(tr("All Menu"), this);
    QPushButton *powerAll = new QPushButton(tr("All Power"), this);
    connect(backAll, &QPushButton::clicked, this, &GroupWindow::onBroadcastBack);
    connect(homeAll, &QPushButton::clicked, this, &GroupWindow::onBroadcastHome);
    connect(menuAll, &QPushButton::clicked, this, &GroupWindow::onBroadcastMenu);
    connect(powerAll, &QPushButton::clicked, this, &GroupWindow::onBroadcastPower);
    bottom->addWidget(backAll);
    bottom->addWidget(homeAll);
    bottom->addWidget(menuAll);
    bottom->addWidget(powerAll);

    root->addLayout(bottom);
}

qsc::IDevice *GroupWindow::device(const QString &serial)
{
    return qsc::IDeviceManage::getInstance().getDevice(serial);
}

bool GroupWindow::contains(const QString &serial) const
{
    return m_cells.contains(serial);
}

QString GroupWindow::activeSerial() const
{
    return m_activeSerial;
}

void GroupWindow::addDevice(const QString &serial, const QString &label, VideoForm *form)
{
    if (!form || m_cells.contains(serial)) {
        return;
    }

    DeviceCell *cell = new DeviceCell(serial, label, m_gridPage);
    cell->setVideoForm(form);
    m_cells.insert(serial, cell);
    if (!m_order.contains(serial)) {
        m_order.append(serial);
    }
    if (m_activeSerial.isEmpty()) {
        m_activeSerial = serial;
    }

    rebuildGrid();
    refreshNavButtons();
    applyHostState();
}

void GroupWindow::removeDevice(const QString &serial)
{
    DeviceCell *cell = m_cells.value(serial, nullptr);
    if (!cell) {
        return;
    }
    m_gridLayout->removeWidget(cell);
    m_cells.remove(serial);
    m_order.removeAll(serial);
    cell->deleteLater();

    if (m_activeSerial == serial) {
        m_activeSerial = m_order.isEmpty() ? QString() : m_order.first();
    }
    rebuildGrid();
    refreshNavButtons();
}

void GroupWindow::rebuildGrid()
{
    // 先移除所有 cell（不销毁），再按 2 列重新排布
    for (DeviceCell *cell : m_cells) {
        m_gridLayout->removeWidget(cell);
    }
    int columns = m_order.size() <= 1 ? 1 : 2;
    for (int i = 0; i < m_order.size(); ++i) {
        const QString serial = m_order.at(i);
        DeviceCell *cell = m_cells.value(serial, nullptr);
        if (!cell) {
            continue;
        }
        m_gridLayout->addWidget(cell, i / columns, i % columns);
        bool visible = !m_singleView || serial == m_activeSerial;
        cell->setVisible(visible);
    }
}

void GroupWindow::refreshNavButtons()
{
    while (m_navLayout->count() > 0) {
        QLayoutItem *item = m_navLayout->takeAt(0);
        if (item->widget()) {
            item->widget()->deleteLater();
        }
        delete item;
    }

    for (int i = 0; i < m_order.size(); ++i) {
        const QString serial = m_order.at(i);
        DeviceCell *cell = m_cells.value(serial, nullptr);
        QPushButton *btn = new QPushButton(cell ? cell->label() : serial, this);
        btn->setObjectName(serial);
        btn->setProperty("serial", serial);
        btn->setCheckable(true);
        btn->setChecked(serial == m_activeSerial);
        connect(btn, &QPushButton::clicked, this, &GroupWindow::onNavButtonClicked);
        m_navLayout->addWidget(btn);
    }
}

void GroupWindow::applyHostState()
{
    for (auto it = m_cells.constBegin(); it != m_cells.constEnd(); ++it) {
        DeviceCell *cell = it.value();
        VideoForm *form = cell ? cell->videoForm() : nullptr;
        if (!form) {
            continue;
        }
        bool isHost = m_groupMode && (it.key() == m_activeSerial);
        form->setHost(isHost);
        cell->setActive(isHost);
    }
}

void GroupWindow::showGrid()
{
    m_singleView = false;
    m_gridBtn->setChecked(true);
    m_singleBtn->setChecked(false);
    rebuildGrid();
}

void GroupWindow::showSingle(const QString &serial)
{
    if (!m_cells.contains(serial)) {
        return;
    }
    m_activeSerial = serial;
    m_singleView = true;
    m_gridBtn->setChecked(false);
    m_singleBtn->setChecked(true);
    rebuildGrid();
    refreshNavButtons();
    applyHostState();
}

void GroupWindow::setGroupControl(bool enabled)
{
    m_groupMode = enabled;
    if (m_syncCheck) {
        m_syncCheck->setChecked(enabled);
    }
    applyHostState();
}

void GroupWindow::onNavButtonClicked()
{
    QPushButton *btn = qobject_cast<QPushButton *>(sender());
    if (!btn) {
        return;
    }
    showSingle(btn->property("serial").toString());
}

void GroupWindow::onModeGrid()
{
    showGrid();
}

void GroupWindow::onModeSingle()
{
    if (m_activeSerial.isEmpty()) {
        return;
    }
    showSingle(m_activeSerial);
}

void GroupWindow::onSyncToggled(bool checked)
{
    m_groupMode = checked;
    applyHostState();
}

void GroupWindow::onBroadcastBack()
{
    for (const QString &serial : m_order) {
        if (auto d = device(serial)) d->postGoBack();
    }
}

void GroupWindow::onBroadcastHome()
{
    for (const QString &serial : m_order) {
        if (auto d = device(serial)) d->postGoHome();
    }
}

void GroupWindow::onBroadcastMenu()
{
    for (const QString &serial : m_order) {
        if (auto d = device(serial)) d->postGoMenu();
    }
}

void GroupWindow::onBroadcastPower()
{
    for (const QString &serial : m_order) {
        if (auto d = device(serial)) d->postPower();
    }
}
