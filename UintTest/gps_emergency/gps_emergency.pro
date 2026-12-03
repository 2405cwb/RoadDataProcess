QT += core gui widgets
CONFIG += console c++11 release
CONFIG -= debug app_bundle
TARGET = hnGpsEmergencyTests
SOURCES += hnGpsEmergencyTests.cpp ../../hnRoadDataProcess/hnGpsEmergencyRecoveryTool.cpp
INCLUDEPATH += $$OUT_PWD
LIBS += $$PWD/../../bin/Release-x64/hnQtCommon.lib
