# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-30. SD2SNES+ target using the Savestate2snes v0.9.1 main form.
QT += core gui widgets network websockets
CONFIG += c++17
TEMPLATE = app
TARGET = Savestate2snes-Plus31
DEFINES += PLUS31
INCLUDEPATH += . plus31
HEADERS += handlestuff.h plus31/bridge.h plus31/library.h
SOURCES += handlestuff.cpp plus31/library.cpp plus31/bridge.cpp
DISTFILES += plus31/pulses.inc plus31/direct.inc plus31/cpu/client.s plus31/cpu/client.cfg \
    plus31/cpu/assemble.py plus31/cpu/cpu04.py $$files($$PWD/plus31/cpu/*.inc)
contains(CONFIG, directprobe) {
    CONFIG += console
    TARGET = directprobe
    SOURCES += tests/directprobe.cpp
} else:contains(CONFIG, probe) {
    CONFIG += console
    TARGET = probe
    SOURCES += tests/probe.cpp
} else {
    HEADERS += savestatelistview.h savestate2snesw.h consoleswitcher.h \
               trainingtimer.h trainingconfigdialog.h plus31/monitor.h plus31/preferences.h
    SOURCES += savestatelistview.cpp savestate2snesw.cpp trainingtimer.cpp \
               trainingconfigdialog.cpp plus31/monitor.cpp plus31/preferences.cpp plus31/main.cpp
    FORMS += ../savestate2snesw.ui ../trainingtimer.ui ../trainingconfigdialog.ui ../usb2snesstatut.ui
    RESOURCES += plus31/plus31.qrc
    win32:RC_FILE = ../savestate2snes.rc
    win32:RC_INCLUDEPATH += $$PWD/..
    contains(CONFIG, guitest) {
        CONFIG += console
        QT += testlib
        DEFINES += PLUS31_GUI_TEST
        TARGET = gui-test
    }
}
win32-msvc*:QMAKE_CXXFLAGS += /utf-8
win32-g++:QMAKE_CXXFLAGS += -include limits
