/* Copyright 2013-2021 MultiMC Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "PageDialog.h"

#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

#include "Application.h"
#include "settings/SettingsObject.h"

#include "ui/widgets/PageContainer.h"

PageDialog::PageDialog(BasePageProvider* pageProvider, QString defaultId, QWidget* parent) : QDialog(parent)
{
    setWindowTitle(pageProvider->dialogTitle());
    m_container = new PageContainer(pageProvider, std::move(defaultId), this);

    // Keep the wallpaper visible behind the page list and scroll area.
    setStyleSheet(QStringLiteral(
        "QListView, QTreeView, QTableView { background-color: rgba(255, 255, 255, 160); }"
        "QScrollArea, QScrollArea > QWidget#qt_scrollarea_viewport, QScrollArea > QWidget > QWidget { background: transparent; }"
        "QLabel#pageHeader { background-color: rgba(255, 255, 255, 160); border-radius: 4px; padding: 2px 8px; }"));

    auto* mainLayout = new QVBoxLayout(this);

    auto* focusStealer = new QPushButton(this);
    mainLayout->addWidget(focusStealer);
    focusStealer->setDefault(true);
    focusStealer->hide();

    mainLayout->addWidget(m_container);
    mainLayout->setSpacing(0);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    setLayout(mainLayout);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Help | QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("&OK"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("&Cancel"));
    buttons->button(QDialogButtonBox::Help)->setText(tr("Help"));
    buttons->setContentsMargins(0, 0, 6, 6);
    m_container->addButtons(buttons);

    connect(buttons->button(QDialogButtonBox::Ok), &QPushButton::clicked, this, &PageDialog::accept);
    connect(buttons->button(QDialogButtonBox::Cancel), &QPushButton::clicked, this, &PageDialog::reject);
    connect(buttons->button(QDialogButtonBox::Help), &QPushButton::clicked, m_container, &PageContainer::help);

    restoreGeometry(QByteArray::fromBase64(APPLICATION->settings()->get("PagedGeometry").toString().toUtf8()));
}

void PageDialog::paintEvent(QPaintEvent* event)
{
    QDialog::paintEvent(event);

    if (m_wallpaper.isNull()) {
        m_wallpaper.load(QStringLiteral(":/backgrounds/naruto-wallpaper"));
    }

    if (m_wallpaper.isNull() || size().isEmpty()) {
        return;
    }

    QPainter painter(this);

    const qreal dpr = devicePixelRatioF();
    const QSize targetSize = size() * dpr;
    if (m_scaledWallpaper.isNull() || m_scaledWallpaperSize != targetSize) {
        m_scaledWallpaper = m_wallpaper.scaled(targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        m_scaledWallpaper.setDevicePixelRatio(dpr);
        m_scaledWallpaperSize = targetSize;
    }

    const QSize wallpaperSize = m_scaledWallpaper.deviceIndependentSize().toSize();
    const QPoint offset((width() - wallpaperSize.width()) / 2, (height() - wallpaperSize.height()) / 2);
    painter.drawPixmap(offset, m_scaledWallpaper);
}

void PageDialog::accept()
{
    if (handleClose())
        QDialog::accept();
}

void PageDialog::closeEvent(QCloseEvent* event)
{
    if (handleClose())
        QDialog::closeEvent(event);
}

bool PageDialog::handleClose()
{
    qDebug() << "Paged dialog close requested";
    if (!m_container->prepareToClose())
        return false;

    qDebug() << "Paged dialog close approved";
    APPLICATION->settings()->set("PagedGeometry", QString::fromUtf8(saveGeometry().toBase64()));
    qDebug() << "Paged dialog geometry saved";

    emit applied();
    return true;
}
