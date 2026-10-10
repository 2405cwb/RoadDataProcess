QT += core gui network
CONFIG += console c++11 release
CONFIG -= debug app_bundle
TARGET = open-settings-tests
DEFINES += BUILD_STATIC
INCLUDEPATH += $$PWD/../../hnRoadDataProcess $$PWD/../../hnCommon $$PWD/../../3rd/SQLite/include
SOURCES += $$PWD/hnOpenSettingsTests.cpp $$PWD/../../hnRoadDataProcess/hnOpenProjectSettingsService.cpp $$PWD/../../hnProject/hnLineCameraConfig.cpp
LIBS += ../../3rd/SQLite/lib/sqlite3.lib


