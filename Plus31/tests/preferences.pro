# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-30
QT += core gui widgets
TEMPLATE = app
TARGET = preferences-test
CONFIG += console c++17
CONFIG -= app_bundle
win32-g++:QMAKE_CXXFLAGS += -include limits
HEADERS += ../plus31/preferences.h
SOURCES += preferences_test.cpp ../plus31/preferences.cpp
