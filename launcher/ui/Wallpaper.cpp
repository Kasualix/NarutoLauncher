// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Naruto Launcher - wallpaper theming
 */

#include "Wallpaper.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QHash>
#include <QPainter>
#include <QWidget>

namespace {

/// Opacity of the white plates drawn on top of the artwork.
constexpr int kDefaultSurfaceAlpha = 160;
/// Opacity of the card behind the contents of a dialog, taken at the default plate opacity.
constexpr int kDefaultDialogAlpha = 90;
/// Number of scaled copies kept around, one per distinct window size.
constexpr int kCacheEntries = 6;

/// User choices, both of them are set through configure().
QString g_imagePath;
int g_surfaceAlpha = kDefaultSurfaceAlpha;

/// The artwork currently in use. A QPixmap cannot exist before the application does, so it is
/// created on first paint rather than at namespace scope.
struct Artwork {
    QPixmap pixmap;
    bool loaded = false;
};

Artwork& artwork()
{
    static Artwork data;
    return data;
}

void forgetArtwork()
{
    artwork().loaded = false;
    artwork().pixmap = QPixmap();
}

/// Loads the artwork once; the built-in resource is used when nothing is selected or the
/// selected file cannot be read.
QPixmap& source()
{
    Artwork& data = artwork();
    if (!data.loaded) {
        data.loaded = true;
        if (!g_imagePath.isEmpty()) {
            data.pixmap.load(g_imagePath);
        }
        if (data.pixmap.isNull()) {
            data.pixmap.load(QStringLiteral(":/backgrounds/naruto-wallpaper"));
        }
    }
    return data.pixmap;
}

/// Scaled copies are only valid for one artwork.
QHash<QString, QPixmap>& scaledCache()
{
    static QHash<QString, QPixmap> cache;
    return cache;
}

/// The dialog card is a weaker version of the same mask, so it follows the plate opacity.
int dialogAlpha()
{
    return qRound(g_surfaceAlpha * double(kDefaultDialogAlpha) / kDefaultSurfaceAlpha);
}

bool isWallpaperWindow(const QWidget* widget)
{
    if (!widget->isWindow()) {
        return false;
    }
    // Qt::Dialog and Qt::Tool share a bit, so the type has to be compared, not masked.
    const auto type = widget->windowFlags() & Qt::WindowType_Mask;
    return type != Qt::Popup && type != Qt::Tool && type != Qt::ToolTip && type != Qt::SplashScreen;
}

bool isPopup(const QWidget* widget)
{
    if (!widget->isWindow()) {
        return false;
    }
    const auto type = widget->windowFlags() & Qt::WindowType_Mask;
    return type == Qt::Popup || type == Qt::ToolTip;
}

class Filter : public QObject {
   public:
    using QObject::QObject;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (!watched->isWidgetType()) {
            return false;
        }

        auto* widget = static_cast<QWidget*>(watched);

        switch (event->type()) {
            case QEvent::Polish:
                if (isPopup(widget)) {
                    makePopupTranslucent(widget);
                } else if (isWallpaperWindow(widget)) {
                    // Polish happens before the window is shown, so the very first frame
                    // already goes through the filter below.
                    Wallpaper::attach(widget);
                }
                break;
            case QEvent::Show:
                if (isWallpaperWindow(widget)) {
                    Wallpaper::attach(widget);
                }
                break;
            case QEvent::Paint:
                if (widget->property("narutoWallpaper").toBool()) {
                    QPainter painter(widget);
                    Wallpaper::paintWindow(widget, painter);
                }
                break;
            default:
                break;
        }

        return false;
    }

   private:
    /// A menu, a combo box list or a tooltip is a separate native window: without these
    /// window flags the alpha of its background is simply discarded by Windows.
    static void makePopupTranslucent(QWidget* popup)
    {
        if (popup->property("narutoPopup").toBool()) {
            return;
        }
        popup->setProperty("narutoPopup", true);
        popup->setWindowFlags(popup->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
        popup->setAttribute(Qt::WA_TranslucentBackground, true);
        // The popup was sized before these flags and the stylesheet padding were applied,
        // so recompute its size or the content gets clipped.
        popup->adjustSize();
    }
};

/// The single filter instance shared by every window and by the application itself.
Filter* filter()
{
    static auto* instance = new Filter(qApp);
    return instance;
}

}  // namespace

namespace Wallpaper {

int surfaceAlpha()
{
    return g_surfaceAlpha;
}

void configure(const QString& imagePath, int maskOpacity)
{
    const int alpha = qBound(0, maskOpacity, 255);
    const bool imageChanged = imagePath != g_imagePath;

    g_imagePath = imagePath;
    g_surfaceAlpha = alpha;

    if (imageChanged) {
        forgetArtwork();
        scaledCache().clear();
    }

    for (auto* window : QApplication::topLevelWidgets()) {
        window->update();
    }
}

QColor surface(int alpha)
{
    return QColor(255, 255, 255, alpha < 0 ? g_surfaceAlpha : alpha);
}

void install()
{
    qApp->installEventFilter(filter());
}

void attach(QWidget* window)
{
    if (!window || window->property("narutoWallpaper").toBool()) {
        return;
    }

    // Dialogs and the instance window carry a light card, since their plain labels have no
    // surface of their own; the main window keeps the artwork unobstructed.
    const bool card = qobject_cast<QDialog*>(window) != nullptr || window->objectName() == QLatin1String("instanceWindow");

    window->setProperty("narutoWallpaper", true);
    window->setProperty("narutoCard", card);
    // The window must not paint a background of its own on top of the artwork, and
    // every repaint has to go through the filter, which starts by painting the artwork.
    window->setAttribute(Qt::WA_NoSystemBackground, true);
    window->setAttribute(Qt::WA_OpaquePaintEvent, true);
    window->installEventFilter(filter());
}

QPixmap pixmapFor(const QSize& windowSize, qreal dpr)
{
    const QPixmap& src = source();
    if (src.isNull() || windowSize.isEmpty()) {
        return {};
    }

    const QSize targetSize = windowSize * dpr;
    const QString key = QStringLiteral("%1x%2@%3").arg(targetSize.width()).arg(targetSize.height()).arg(dpr);

    QHash<QString, QPixmap>& cache = scaledCache();
    if (auto it = cache.constFind(key); it != cache.constEnd()) {
        return it.value();
    }

    QPixmap scaled = src.scaled(targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    scaled.setDevicePixelRatio(dpr);

    if (cache.size() >= kCacheEntries) {
        cache.erase(cache.begin());
    }
    cache.insert(key, scaled);
    return scaled;
}

QPoint offsetFor(const QSize& windowSize, const QPixmap& pixmap)
{
    const QSize size = pixmap.deviceIndependentSize().toSize();
    return QPoint((windowSize.width() - size.width()) / 2, (windowSize.height() - size.height()) / 2);
}

void paintWindow(QWidget* window, QPainter& painter)
{
    const QPixmap pixmap = pixmapFor(window->size(), window->devicePixelRatioF());
    if (pixmap.isNull()) {
        return;
    }
    painter.drawPixmap(offsetFor(window->size(), pixmap), pixmap);

    if (window->property("narutoCard").toBool()) {
        painter.fillRect(window->rect(), surface(dialogAlpha()));
    }
}

QPalette palette(const QPalette& base)
{
    QPalette result = base;

    for (auto group : { QPalette::Active, QPalette::Inactive, QPalette::Disabled }) {
        auto set = [&](QPalette::ColorRole role, int alpha) {
            QColor color = base.color(group, role);
            color.setAlpha(alpha);
            result.setColor(group, role, color);
        };

        // Containers stay transparent so the artwork reaches them; the widgets that really
        // need a plate (toolbars, menus, pages, dialogs) are listed in styleSheet().
        set(QPalette::Window, 0);
        set(QPalette::Base, g_surfaceAlpha);
        // Several lists alternate between Base and AlternateBase. Any difference in colour or
        // alpha between the two makes the rows look like plates of different opacity, so the
        // alternate rows use exactly the same translucent white as the normal ones.
        result.setColor(group, QPalette::AlternateBase, result.color(group, QPalette::Base));
        set(QPalette::Button, g_surfaceAlpha);
        // Tooltips keep the theme's dark colour, just slightly translucent.
        set(QPalette::ToolTipBase, qMin(255, g_surfaceAlpha + 40));
    }

    return result;
}

QString styleSheet()
{
    return QStringLiteral(
               // Containers do not paint a background of their own, so the bars that should be
               // readable get an explicit plate.
               "QToolBar, QStatusBar { background-color: rgba(255, 255, 255, %1); border: none; }"
               "QStatusBar::item { border: none; }"
               // Popup menus are separate translucent windows, they need their own surface.
               "QMenu { background-color: rgba(255, 255, 255, %1); border: 1px solid rgba(0, 0, 0, 45); padding: 4px; }"
               "QMenu::item:selected { background-color: rgba(0, 0, 0, 35); border-radius: 4px; }"
               "QMenu::separator { height: 1px; background: rgba(0, 0, 0, 45); margin: 4px 8px; }"
               // Fusion paints the tab widget pane with an opaque brush of its own and ignores the
               // palette alpha, so the pane has to be handed over to the stylesheet: with a rule in
               // place the style stops drawing the pane and the artwork shows through.
               "QTabWidget::pane { border: none; }"
               // Dialogs and the instance window get their card painted with the artwork,
               // so only the page header needs a rule here.
               "QLabel#pageHeader { background-color: rgba(255, 255, 255, %1); border-radius: 4px; padding: 2px 8px; }"
               // Item views alternate their row colour on top of the list background. A second
               // translucent layer makes every other row look like a brighter plate, so the
               // alternate rows are left transparent and all rows share one opacity.
               "QTreeView, QListView, QTableView { alternate-background-color: transparent; }"
               // The artwork must show through the instance grid untouched.
               "QWidget#centralWidget, QListView#instanceView { background: transparent; }"
               "QLineEdit#searchBar { background: transparent; border: 1px solid rgba(0, 0, 0, 60); border-radius: 3px; }")
        .arg(g_surfaceAlpha);
}

}  // namespace Wallpaper
