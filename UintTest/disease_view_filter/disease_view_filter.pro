QT += core gui widgets
CONFIG += console c++11 release
CONFIG -= debug app_bundle
TARGET = disease-view-filter-tests
INCLUDEPATH += ../../hnApplication ../../hnCommon
SOURCES += hnDiseaseViewFilterTests.cpp
LIBS += -L../../bin/Release-x64 -lhnApplication
