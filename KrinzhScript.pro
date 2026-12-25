QT       += core gui

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

DEFINES += PROJECT_DIR=\\\"$$PWD\\\"
DISTFILES += programm.txt

# чтобы MSVC правильно читал UTF-8 в исходниках (на MinGW не мешает)
msvc {
    QMAKE_CXXFLAGS += /utf-8
}

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    core/lexer.cpp \
    core/Parser.cpp \
    core/semantic.cpp

HEADERS += \
    mainwindow.h \
    core/token.h \
    core/lexer.h \
    core/Parser.h \
    core/semantic.h

FORMS += \
    mainwindow.ui

qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

DISTFILES +=
