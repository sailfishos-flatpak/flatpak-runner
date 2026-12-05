# Command line tool that puts Flatpak icons into the Sailfish launcher shape.
# Needs only QtGui; SVG icons are read through Qt's SVG image format plugin.

TEMPLATE = app
TARGET = flatpak-runner-icon
QT = core gui
CONFIG += c++11

isEmpty(PREFIX) {
    PREFIX = /usr
}

INCLUDEPATH += ../../src

SOURCES += \
    main.cpp \
    ../../src/iconshaper.cpp

HEADERS += \
    ../../src/iconshaper.h

target.path = $$PREFIX/bin
INSTALLS += target
