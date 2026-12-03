QT += core gui widgets
CONFIG += console c++11 release
CONFIG -= debug app_bundle
TARGET = hnFirstFrameDiseaseTests
SOURCES += hnFirstFrameDiseaseTests.cpp
INCLUDEPATH += $$PWD/../../3rd/SQLite/include $$PWD/../../hnCommon
LIBS += -L$$PWD/../../bin/Release-x64 -lhnDataTable -lhnCommon
INCLUDEPATH += $$PWD/../../hnQtCommon
