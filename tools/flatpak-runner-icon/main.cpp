/****************************************************************************
**
** Copyright (C) 2026 Boris Solodki
**
** This file is part of Flatpak Runner, released under the BSD license
** (see LICENSE).
**
****************************************************************************/

// flatpak-runner-icon: writes a Flatpak application icon in the Sailfish
// launcher shape, for flatpak-runner's generated launchers and for
// hand-written ones.

#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>

#include <iostream>

#include "iconshaper.h"

int main(int argc, char *argv[])
{
  // Images only: no need to reach the compositor.
  qputenv("QT_QPA_PLATFORM", "minimal");
  QGuiApplication app(argc, argv);
  QCoreApplication::setApplicationName("flatpak-runner-icon");

  QCommandLineParser parser;
  parser.setApplicationDescription(
        "Writes a Flatpak application icon in the Sailfish launcher shape.\n\n"
        "SOURCE is a PNG or SVG file, or the id of an installed Flatpak "
        "application whose exported icon is used.");
  parser.addHelpOption();
  QCommandLineOption sizeOpt(QStringList() << "s" << "size",
                             "Width and height of the output, in pixels (default 256).",
                             "pixels", "256");
  QCommandLineOption colorOpt(QStringList() << "c" << "color",
                              "Plate colour, such as #ff7139. Default: the application's "
                              "AppStream branding colour, or one taken from the icon.",
                              "colour");
  QCommandLineOption appOpt(QStringList() << "a" << "app",
                            "Flatpak application id, for its branding colour when SOURCE is a file.",
                            "id");
  parser.addOption(sizeOpt);
  parser.addOption(colorOpt);
  parser.addOption(appOpt);
  parser.addPositionalArgument("SOURCE", "Icon file or Flatpak application id.");
  parser.addPositionalArgument("OUTPUT", "PNG file to write.");
  parser.process(app);

  const QStringList args = parser.positionalArguments();
  if (args.size() != 2)
    parser.showHelp(1);

  bool ok = false;
  const int size = parser.value(sizeOpt).toInt(&ok);
  if (!ok || size < 16 || size > 2048)
    {
      std::cerr << "Invalid size: " << qPrintable(parser.value(sizeOpt)) << std::endl;
      return 1;
    }

  const QStringList dirs = IconShaper::defaultFlatpakDirs();
  QString source = args[0];
  QString appId = parser.value(appOpt);
  if (!QFileInfo(source).isFile())
    {
      appId = source;
      source = IconShaper::findIcon(IconShaper::iconNameForApp(appId, dirs), dirs);
      if (source.isEmpty())
        {
          std::cerr << "No icon found for " << qPrintable(appId) << std::endl;
          return 1;
        }
    }

  QColor plate;
  if (parser.isSet(colorOpt))
    {
      plate = QColor(parser.value(colorOpt));
      if (!plate.isValid())
        {
          std::cerr << "Invalid colour: " << qPrintable(parser.value(colorOpt)) << std::endl;
          return 1;
        }
    }
  else if (!appId.isEmpty())
    plate = IconShaper::brandingColor(appId, dirs);

  const QImage icon = IconShaper::loadIcon(source, size);
  if (icon.isNull())
    {
      std::cerr << "Cannot read " << qPrintable(source) << std::endl;
      return 1;
    }

  const QString output = args[1];
  QDir().mkpath(QFileInfo(output).absolutePath());
  if (!IconShaper::shape(icon, size, plate).save(output, "PNG"))
    {
      std::cerr << "Cannot write " << qPrintable(output) << std::endl;
      return 1;
    }
  return 0;
}
