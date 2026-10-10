TEMPLATE = app
TARGET = hnIntegratedAssemblerTests
DESTDIR = $$OUT_PWD/release
QT += testlib svg
CONFIG += console testcase c++11 release no_batch
CONFIG -= debug app_bundle debug_and_release
include(../../hnImageStitcher/hnImageStitcher.pri)
SOURCES += hnAssemblerTests.cpp
