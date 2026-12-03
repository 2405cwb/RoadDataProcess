QT += core gui widgets testlib
CONFIG += console c++11 release
CONFIG -= debug app_bundle
TARGET = hnAutomaticMergeTests
SOURCES += hnAutomaticMergeTests.cpp ../../hnRoadDataProcess/hnMergeLittleFrameThresholdDlg.cpp
HEADERS += ../../hnRoadDataProcess/hnMergeLittleFrameThresholdDlg.h
FORMS += ../../hnRoadDataProcess/hnMergeLittleFrameThresholdDlg.ui
