# Исходники ядра (без Qt). Подключается в WordleServer.pro командой include(core.pri).

INCLUDEPATH += $$PWD/src

HEADERS += \
    $$PWD/src/core/Config.h \
    $$PWD/src/core/Utf8.h \
    $$PWD/src/core/Json.h \
    $$PWD/src/core/Dictionary.h \
    $$PWD/src/core/WordleEngine.h \
    $$PWD/src/core/Game.h \
    $$PWD/src/core/GameService.h \
    $$PWD/src/http/HttpMessage.h \
    $$PWD/src/http/HttpParser.h \
    $$PWD/src/http/Router.h \
    $$PWD/src/api/Dto.h \
    $$PWD/src/api/ApiRoutes.h \
    $$PWD/src/app/WordleBackend.h

SOURCES += \
    $$PWD/src/core/Utf8.cpp \
    $$PWD/src/core/Json.cpp \
    $$PWD/src/core/Dictionary.cpp \
    $$PWD/src/core/WordleEngine.cpp \
    $$PWD/src/core/Game.cpp \
    $$PWD/src/core/GameService.cpp \
    $$PWD/src/http/HttpMessage.cpp \
    $$PWD/src/http/HttpParser.cpp \
    $$PWD/src/http/Router.cpp \
    $$PWD/src/api/Dto.cpp \
    $$PWD/src/api/ApiRoutes.cpp \
    $$PWD/src/app/WordleBackend.cpp
