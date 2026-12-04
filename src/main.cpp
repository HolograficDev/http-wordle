#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QMessageBox>

#include "app/WordleBackend.h"
#include "net/TcpHttpServer.h"
#include "ui/MainWindow.h"

// Ищем words.txt: сначала рядом с программой (data/words.txt), потом на уровень выше
// (удобно при сборке в отдельной папке build-..., как делает Qt Creator).
static QString findWordsFile() {
    const QString base = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        base + "/data/words.txt",
        base + "/words.txt",
        base + "/../data/words.txt",
        base + "/../wordle-server/data/words.txt",
        base + "/../../data/words.txt",
        QDir::currentPath() + "/data/words.txt",
    };
    for (const QString& path : candidates)
        if (QFile::exists(path)) return QDir::cleanPath(path);
    return QString();
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    wordle::app::WordleBackend backend;
    TcpHttpServer server(backend);
    MainWindow window(backend, server);

    // Всё, что пишет backend (запросы, словарь), попадает в журнал окна.
    backend.setLogger([&window](const std::string& line) {
        window.appendLog(QString::fromStdString(line));
    });

    const QString wordsPath = findWordsFile();
    if (wordsPath.isEmpty()) {
        QMessageBox::warning(&window, QStringLiteral("Словарь не найден"),
            QStringLiteral("Файл data/words.txt не найден.\n"
                           "Скопируйте папку data рядом с исполняемым файлом сервера."));
    } else {
        QFile f(wordsPath);
        if (f.open(QIODevice::ReadOnly)) {
            const QByteArray bytes = f.readAll();
            window.appendLog(QStringLiteral("Файл словаря: ") + wordsPath);
            backend.loadDictionary(std::string(bytes.constData(), static_cast<size_t>(bytes.size())));
        }
    }

    window.show();
    return app.exec();
}
