QT += core gui widgets
CONFIG += console c++11 release
CONFIG -= app_bundle debug
DEFINES += BUILD_STATIC
TARGET = hnSdkDeleteTests
SOURCES += main.cpp ../../hnApplication/hnSdkDiseaseGraphicsLayer.cpp
INCLUDEPATH += $$OUT_PWD
