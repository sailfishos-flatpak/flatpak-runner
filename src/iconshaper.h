/****************************************************************************
**
** Copyright (C) 2026 Boris Solodki
**
** This file is part of Flatpak Runner, released under the BSD license
** (see LICENSE).
**
****************************************************************************/

#ifndef ICONSHAPER_H
#define ICONSHAPER_H

#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QString>
#include <QStringList>

// Wraps Flatpak application icons into the Sailfish launcher shape, the way
// Android App Support does for Android icons: a drop whose top-right corner
// is square and whose other three corners are fully rounded.
namespace IconShaper
{
  // Flatpak installations to look into: the user one, then the system one.
  QStringList defaultFlatpakDirs();

  // Outline of the launcher shape for a square canvas of the given size.
  QPainterPath shapePath(int size);

  // Loads a PNG or SVG icon, rendered to fit a size x size transparent
  // canvas. Returns a null image on failure.
  QImage loadIcon(const QString &file, int size);

  // Puts the icon into the launcher shape. Icons that already fill their
  // canvas are cut out directly; the others are drawn smaller on a plate of
  // the given colour, or of a colour taken from the icon when none is given.
  QImage shape(const QImage &icon, int size, const QColor &plate = QColor());

  // Name of the icon declared in the exported .desktop file of a Flatpak
  // application; the application id when there is none.
  QString iconNameForApp(const QString &appId, const QStringList &flatpakDirs);

  // Largest PNG, or else an SVG, exported under the given icon name.
  QString findIcon(const QString &iconName, const QStringList &flatpakDirs);

  // Primary branding colour from the application's AppStream metadata,
  // or an invalid colour when it declares none.
  QColor brandingColor(const QString &appId, const QStringList &flatpakDirs);
}

#endif // ICONSHAPER_H
