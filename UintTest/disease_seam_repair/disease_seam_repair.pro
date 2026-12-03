QT += core gui widgets network
CONFIG += console c++11 release
CONFIG -= debug app_bundle
TARGET = hnDiseaseSeamRepairTests
SOURCES += hnDiseaseSeamRepairTests.cpp ../../hnRoadDataProcess/hnDiseaseSeamRepair.cpp ../../hnRoadDataProcess/hnResultDbOperations.cpp
INCLUDEPATH += ../../3rd/SQLite/include $$OUT_PWD
LIBS += $$PWD/../../3rd/SQLite/lib/sqlite3.lib
