// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Naruto Launcher - wallpaper theming
 *
 *  Single place that owns the artwork behind the UI, the opacity of every
 *  translucent surface drawn on top of it, and the palette/stylesheet that make
 *  stock Qt widgets blend with it instead of painting solid white.
 */

#pragma once

#include <QColor>
#include <QPalette>
#include <QPixmap>
#include <QString>

class QPainter;
class QWidget;

namespace Wallpaper {

/// Opacity (0-255) of the translucent white plates used by lists, inputs, buttons, menus...
int surfaceAlpha();

/// Applies the selected artwork (an empty path keeps the built-in one) and the opacity (0-255) of
/// the white mask drawn over it, then repaints every window.
void configure(const QString& imagePath, int maskOpacity);

/// rgba(255, 255, 255, alpha), defaults to surfaceAlpha().
QColor surface(int alpha = -1);

/// Registers the application wide filter that gives every top-level window the artwork
/// and makes popup windows translucent. Call once, right after QApplication exists.
void install();

/// Makes a single window draw the artwork behind its contents.
void attach(QWidget* window);

/// Cached, aspect-filling cover pixmap for a window of \a windowSize at \a dpr.
QPixmap pixmapFor(const QSize& windowSize, qreal dpr);

/// Top-left corner of \a pixmap when it is centred inside \a windowSize.
QPoint offsetFor(const QSize& windowSize, const QPixmap& pixmap);

/// Paints the artwork for \a window into \a painter (does nothing if it is not loaded).
void paintWindow(QWidget* window, QPainter& painter);

/// Copy of \a base with every background role made translucent.
QPalette palette(const QPalette& base);

/// Stylesheet rules that cannot be expressed through the palette alone.
QString styleSheet();

}  // namespace Wallpaper
