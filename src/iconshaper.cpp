/****************************************************************************
**
** Copyright (C) 2026 Boris Solodki
**
** This file is part of Flatpak Runner, released under the BSD license
** (see LICENSE).
**
****************************************************************************/

#include "iconshaper.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QTextStream>
#include <QXmlStreamReader>
#include <QtMath>

namespace
{
  // Share of the shape that must be opaque for an icon to count as filling
  // its canvas.
  const qreal FullBleedCoverage = 0.85;

  // Room given to icons drawn on a plate: the bounding box side and the
  // distance from its centre to the farthest opaque pixel, both relative to
  // the canvas size. The second one keeps square icons inside the round
  // part of the shape while letting round icons use more space.
  const qreal PlateBoxRatio = 0.70;
  const qreal PlateRadiusRatio = 0.42;

  const int OpaqueAlpha = 230;
  const int VisibleAlpha = 16;

  QImage toArgb(const QImage &image)
  {
    return image.format() == QImage::Format_ARGB32 ? image
                                                   : image.convertToFormat(QImage::Format_ARGB32);
  }

  QImage shapeMask(int size)
  {
    QImage mask(size, size, QImage::Format_ARGB32_Premultiplied);
    mask.fill(Qt::transparent);
    QPainter painter(&mask);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillPath(IconShaper::shapePath(size), Qt::white);
    return mask;
  }

  // Share of the shape covered by opaque pixels of the icon.
  qreal coverage(const QImage &icon, const QImage &mask)
  {
    qint64 inside = 0, opaque = 0;
    for (int y = 0; y < mask.height(); ++y)
      {
        const QRgb *m = reinterpret_cast<const QRgb *>(mask.constScanLine(y));
        const QRgb *p = reinterpret_cast<const QRgb *>(icon.constScanLine(y));
        for (int x = 0; x < mask.width(); ++x)
          {
            if (qAlpha(m[x]) < 128) continue;
            ++inside;
            if (qAlpha(p[x]) >= OpaqueAlpha) ++opaque;
          }
      }
    return inside ? qreal(opaque) / inside : 0;
  }

  // Average colour of the opaque pixels along the outer ring of the canvas:
  // the colour that continues the icon's own background into the corners it
  // leaves transparent.
  QColor edgeColor(const QImage &icon)
  {
    const qreal c = icon.width() / 2.0;
    const qreal rmin = 0.40 * icon.width(), rmax = 0.50 * icon.width();
    qint64 r = 0, g = 0, b = 0, n = 0;
    for (int y = 0; y < icon.height(); ++y)
      {
        const QRgb *p = reinterpret_cast<const QRgb *>(icon.constScanLine(y));
        for (int x = 0; x < icon.width(); ++x)
          {
            const qreal d = qSqrt((x + 0.5 - c) * (x + 0.5 - c) + (y + 0.5 - c) * (y + 0.5 - c));
            if (d < rmin || d > rmax || qAlpha(p[x]) < OpaqueAlpha) continue;
            r += qRed(p[x]); g += qGreen(p[x]); b += qBlue(p[x]); ++n;
          }
      }
    if (!n) return QColor(Qt::white);
    return QColor(int(r / n), int(g / n), int(b / n));
  }

  // Tint of the icon's dominant hue, used as plate behind icons that have no
  // background of their own: light behind most icons, dark behind light ones
  // (such as white symbols) so that they stay visible. Greyish icons get a
  // neutral plate.
  QColor plateColor(const QImage &icon)
  {
    const int Bins = 36;
    qreal weight[Bins] = {}, sat[Bins] = {};
    qreal total = 0, lightness = 0;
    for (int y = 0; y < icon.height(); ++y)
      {
        const QRgb *p = reinterpret_cast<const QRgb *>(icon.constScanLine(y));
        for (int x = 0; x < icon.width(); ++x)
          {
            if (qAlpha(p[x]) < OpaqueAlpha) continue;
            const QColor c(p[x]);
            total += 1;
            lightness += c.lightnessF();
            if (c.hslHue() < 0) continue;
            // Vivid pixels weigh more than dull or dark ones.
            const qreal w = c.hsvSaturationF() * c.valueF();
            const int bin = c.hslHue() * Bins / 360;
            weight[bin] += w;
            sat[bin] += w * c.hslSaturationF();
          }
      }

    const bool lightIcon = total > 0 && lightness / total > 0.75;
    const qreal plateLightness = lightIcon ? 0.25 : 0.88;

    int best = 0;
    for (int i = 1; i < Bins; ++i)
      if (weight[i] > weight[best]) best = i;

    // Too little colour in the icon: neutral plate.
    if (total <= 0 || weight[best] < 0.05 * total)
      return QColor::fromHslF(0, 0, lightIcon ? 0.22 : 0.95);

    const qreal hue = (best + 0.5) / Bins;
    const qreal s = qMin(sat[best] / weight[best], 0.75);
    return QColor::fromHslF(hue, s, plateLightness);
  }

  QRect visibleRect(const QImage &icon)
  {
    int left = icon.width(), top = icon.height(), right = -1, bottom = -1;
    for (int y = 0; y < icon.height(); ++y)
      {
        const QRgb *p = reinterpret_cast<const QRgb *>(icon.constScanLine(y));
        for (int x = 0; x < icon.width(); ++x)
          {
            if (qAlpha(p[x]) < VisibleAlpha) continue;
            left = qMin(left, x); right = qMax(right, x);
            top = qMin(top, y); bottom = qMax(bottom, y);
          }
      }
    if (right < 0) return QRect();
    return QRect(QPoint(left, top), QPoint(right, bottom));
  }

  // Distance from the centre of the rectangle to its farthest visible pixel.
  qreal visibleRadius(const QImage &icon, const QRect &rect)
  {
    const QPointF c = QRectF(rect).center();
    qreal r2 = 0;
    for (int y = rect.top(); y <= rect.bottom(); ++y)
      {
        const QRgb *p = reinterpret_cast<const QRgb *>(icon.constScanLine(y));
        for (int x = rect.left(); x <= rect.right(); ++x)
          {
            if (qAlpha(p[x]) < VisibleAlpha) continue;
            const qreal dx = x + 0.5 - c.x(), dy = y + 0.5 - c.y();
            r2 = qMax(r2, dx * dx + dy * dy);
          }
      }
    return qSqrt(r2);
  }

  QString readDesktopIcon(const QString &file)
  {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return QString();
    QTextStream in(&f);
    in.setCodec("UTF-8");
    bool entry = false;
    while (!in.atEnd())
      {
        const QString line = in.readLine().trimmed();
        if (line.startsWith('['))
          entry = (line == "[Desktop Entry]");
        else if (entry && line.startsWith("Icon="))
          return line.mid(5).trimmed();
      }
    return QString();
  }

  QColor readBranding(const QString &file)
  {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return QColor();
    QXmlStreamReader xml(&f);
    bool branding = false;
    QColor light, any;
    while (!xml.atEnd())
      {
        xml.readNext();
        if (xml.isStartElement() && xml.name() == "branding")
          branding = true;
        else if (xml.isEndElement() && xml.name() == "branding")
          branding = false;
        else if (branding && xml.isStartElement() && xml.name() == "color"
                 && xml.attributes().value("type") == "primary")
          {
            const QString scheme = xml.attributes().value("scheme_preference").toString();
            const QColor c(xml.readElementText().trimmed());
            if (!c.isValid()) continue;
            if (scheme.isEmpty() || scheme == "light") light = c;
            else if (!any.isValid()) any = c;
          }
      }
    return light.isValid() ? light : any;
  }
}

QStringList IconShaper::defaultFlatpakDirs()
{
  return QStringList()
      << QDir::homePath() + "/.local/share/flatpak"
      << "/var/lib/flatpak";
}

QPainterPath IconShaper::shapePath(int size)
{
  QPainterPath circle;
  circle.addEllipse(QRectF(0, 0, size, size));
  QPainterPath corner;
  corner.addRect(QRectF(size / 2.0, 0, size / 2.0, size / 2.0));
  return circle.united(corner).simplified();
}

QImage IconShaper::loadIcon(const QString &file, int size)
{
  QImageReader reader(file);
  const QSize native = reader.size();
  // Vector images are rendered straight at the target size.
  if (native.isValid() && (reader.format() == "svg" || reader.format() == "svgz"))
    reader.setScaledSize(native.scaled(size, size, Qt::KeepAspectRatio));

  QImage image = reader.read();
  if (image.isNull()) return QImage();
  if (image.width() != size && image.height() != size)
    image = image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);

  QImage canvas(size, size, QImage::Format_ARGB32_Premultiplied);
  canvas.fill(Qt::transparent);
  QPainter painter(&canvas);
  painter.drawImage((size - image.width()) / 2, (size - image.height()) / 2, image);
  painter.end();
  return canvas;
}

QImage IconShaper::shape(const QImage &icon, int size, const QColor &plate)
{
  const QImage src = toArgb(icon.width() == size && icon.height() == size
                            ? icon
                            : icon.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
  const QImage mask = shapeMask(size);

  QImage out(size, size, QImage::Format_ARGB32_Premultiplied);
  QPainter painter(&out);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setRenderHint(QPainter::SmoothPixmapTransform);

  if (coverage(src, mask) >= FullBleedCoverage)
    {
      // The icon has its own background: extend it into the corners it
      // leaves transparent and cut it out.
      out.fill(plate.isValid() ? plate : edgeColor(src));
      painter.drawImage(0, 0, src);
    }
  else
    {
      out.fill(plate.isValid() ? plate : plateColor(src));
      const QRect visible = visibleRect(src);
      if (visible.isValid())
        {
          const qreal box = qMax(visible.width(), visible.height());
          const qreal radius = qMax<qreal>(visibleRadius(src, visible), 1);
          const qreal scale = qMin(PlateBoxRatio * size / box, PlateRadiusRatio * size / radius);
          const QSizeF target = QSizeF(visible.size()) * scale;
          const QRectF to((size - target.width()) / 2, (size - target.height()) / 2,
                          target.width(), target.height());
          painter.drawImage(to, src, visible);
        }
    }

  painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
  painter.drawImage(0, 0, mask);
  painter.end();
  return out;
}

QString IconShaper::iconNameForApp(const QString &appId, const QStringList &flatpakDirs)
{
  for (const QString &dir : flatpakDirs)
    {
      const QString name = readDesktopIcon(dir + "/exports/share/applications/" + appId + ".desktop");
      if (!name.isEmpty()) return name;
    }
  return appId;
}

QString IconShaper::findIcon(const QString &iconName, const QStringList &flatpakDirs)
{
  if (QFileInfo(iconName).isAbsolute())
    return QFileInfo(iconName).isFile() ? iconName : QString();

  QString best, svg;
  int bestSize = 0;
  for (const QString &dir : flatpakDirs)
    {
      QDirIterator it(dir + "/exports/share/icons", QDir::Files, QDirIterator::Subdirectories);
      while (it.hasNext())
        {
          const QString path = it.next();
          const QFileInfo info(path);
          if (info.completeBaseName() != iconName) continue;
          const QString suffix = info.suffix().toLower();
          if (suffix == "png")
            {
              const QSize s = QImageReader(path).size();
              if (s.width() > bestSize)
                {
                  best = path;
                  bestSize = s.width();
                }
            }
          else if ((suffix == "svg" || suffix == "svgz") && svg.isEmpty())
            svg = path;
        }
    }
  // A vector icon beats a small bitmap.
  if (!svg.isEmpty() && bestSize < 256) return svg;
  return best.isEmpty() ? svg : best;
}

QColor IconShaper::brandingColor(const QString &appId, const QStringList &flatpakDirs)
{
  for (const QString &dir : flatpakDirs)
    {
      const QString share = dir + "/app/" + appId + "/current/active/files/share/";
      const QStringList candidates = QStringList()
          << share + "metainfo/" + appId + ".metainfo.xml"
          << share + "metainfo/" + appId + ".appdata.xml"
          << share + "appdata/" + appId + ".appdata.xml"
          << share + "appdata/" + appId + ".metainfo.xml";
      for (const QString &file : candidates)
        {
          const QColor c = readBranding(file);
          if (c.isValid()) return c;
        }
    }
  return QColor();
}
