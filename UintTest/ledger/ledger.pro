QT += core gui
CONFIG += console c++11 release
CONFIG -= debug app_bundle
TARGET = ledger-tests
DEFINES += QXLSX_STATIC
INCLUDEPATH += $$PWD/../../hnRoadDataProcess $$PWD/../../QXlsx/header
SOURCES += $$PWD/hnLedgerTests.cpp $$PWD/../../hnRoadDataProcess/hnLedgerTable.cpp $$PWD/../../hnRoadDataProcess/hnLedgerSamples.cpp
LIBS += ../../bin/Release-x64/QXlsx.lib
