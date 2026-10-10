QT += core gui widgets concurrent
DEFINES += IMAGEASSEMBLER_STATIC
INCLUDEPATH += $$PWD/../3rd/opencv3.2.0/include
LIBS += -L$$PWD/../3rd/opencv3.2.0/lib
CONFIG(debug, debug|release): LIBS += -lopencv_world320d
else: LIBS += -lopencv_world320
HEADERS += $$PWD/assembler/hnAssemblyBrightness.h
SOURCES += $$PWD/assembler/hnAssemblyBrightness.cpp
HEADERS += $$PWD/ui/hnAssemblyBrightnessWidget.h
SOURCES += $$PWD/ui/hnAssemblyBrightnessWidget.cpp
INCLUDEPATH += $$PWD/assembler $$PWD/ui
HEADERS += $$PWD/assembler/hnImageAssembler.h \
    $$PWD/assembler/hnAssemblyIO.h \
    $$PWD/assembler/hnAssemblyReplaceService.h \
    $$PWD/assembler/hnAssemblyTiming.h \
    $$PWD/ui/hnAssemblyThread.h \
    $$PWD/ui/hnAssemblyReport.h \
    $$PWD/ui/hnImageStitchingDialog.h \
    $$PWD/ui/hnAssemblyHostGuard.h
SOURCES += $$PWD/assembler/hnImageAssembler.cpp \
    $$PWD/assembler/hnAssemblyIO.cpp \
    $$PWD/assembler/hnAssemblyReplaceService.cpp \
    $$PWD/assembler/hnAssemblyPerformance.cpp \
    $$PWD/ui/hnAssemblyThread.cpp \
    $$PWD/ui/hnAssemblyReport.cpp \
    $$PWD/ui/hnImageStitchingDialog.cpp \
    $$PWD/ui/hnAssemblyHostGuard.cpp
