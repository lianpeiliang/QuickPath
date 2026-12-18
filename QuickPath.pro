QT += core gui widgets sql
CONFIG += c++17
msvc: QMAKE_CXXFLAGS += /utf-8
TEMPLATE = app
TARGET = QuickPath
INCLUDEPATH += src
SOURCES += src/main.cpp src/store.cpp src/window.cpp
HEADERS += src/store.h src/window.h
