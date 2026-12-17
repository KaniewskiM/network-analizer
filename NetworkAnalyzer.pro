QT       += core gui network widgets

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

TARGET = NetworkAnalyzer
TEMPLATE = app

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    networkscanner.cpp \
    networkmapview.cpp

HEADERS += \
    mainwindow.h \
    networkscanner.h \
    networkmapview.h

# Link Windows-specific libraries for SendARP and WinSock
win32 {
    LIBS += -liphlpapi -lws2_32
}

RESOURCES += \
    resources.qrc
