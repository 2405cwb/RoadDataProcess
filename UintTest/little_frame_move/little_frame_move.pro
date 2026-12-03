QT += core gui
CONFIG += console c++11 release
CONFIG -= debug app_bundle
TARGET = hnLittleFrameMoveTests
SOURCES += hnLittleFrameMoveTests.cpp ../../hnApplication/LittleFrameRenderPathBuilder.cpp
INCLUDEPATH += $$OUT_PWD

SOURCES += ../../TunnelViewerSDK/src/GridSelectionTool.cpp
INCLUDEPATH += ../../TunnelViewerSDK/include
