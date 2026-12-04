# Проект для Qt Creator (Qt 5.15+ или Qt 6). Открыть этот файл: Файл -> Открыть файл или проект.
QT       += core gui network widgets

CONFIG   += c++17
TARGET    = WordleServer
TEMPLATE  = app

include(core.pri)

HEADERS += \
    src/net/HttpConnection.h \
    src/net/TcpHttpServer.h \
    src/ui/MainWindow.h

SOURCES += \
    src/main.cpp \
    src/net/HttpConnection.cpp \
    src/net/TcpHttpServer.cpp \
    src/ui/MainWindow.cpp

# После сборки копируем словарь рядом с исполняемым файлом
copywords.commands = $(COPY_DIR) $$shell_quote($$shell_path($$PWD/data)) $$shell_quote($$shell_path($$OUT_PWD/data))
first.depends = $(first) copywords
export(first.depends)
export(copywords.commands)
QMAKE_EXTRA_TARGETS += first copywords
