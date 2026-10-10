QT += core gui testlib concurrent
CONFIG += console release no_batch
CONFIG -= app_bundle debug
TARGET = hn3dDiseaseBrowseTests
SOURCES += main.cpp ../../hnApplication/LittleFrameRenderPathBuilder.cpp
INCLUDEPATH += $$OUT_PWD
INCLUDEPATH += ../../3rd/SQLite/include
LIBS += $$PWD/../../3rd/SQLite/lib/sqlite3.lib
