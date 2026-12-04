#include "MainWindow.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

#include "../app/WordleBackend.h"
#include "../net/TcpHttpServer.h"

MainWindow::MainWindow(wordle::app::WordleBackend& backend, TcpHttpServer& server, QWidget* parent)
    : QMainWindow(parent), backend_(backend), server_(server) {
    setWindowTitle(QStringLiteral("WORDLE — сервер"));
    resize(640, 460);

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);

    // --- верхняя панель: порт и кнопка ---
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QStringLiteral("Порт:")));
    portEdit_ = new QSpinBox;
    portEdit_->setRange(1, 65535);
    portEdit_->setValue(8080);
    top->addWidget(portEdit_);
    toggleButton_ = new QPushButton;
    top->addWidget(toggleButton_);
    top->addStretch();
    statusLabel_ = new QLabel;
    top->addWidget(statusLabel_);
    root->addLayout(top);

    // --- статистика ---
    statsLabel_ = new QLabel;
    root->addWidget(statsLabel_);

    // --- журнал ---
    logView_ = new QPlainTextEdit;
    logView_->setReadOnly(true);
    logView_->setMaximumBlockCount(2000);  // старые строки автоматически удаляются
    root->addWidget(logView_, 1);

    setCentralWidget(central);

    connect(toggleButton_, &QPushButton::clicked, this, &MainWindow::onToggleClicked);
    connect(&server_, &TcpHttpServer::logMessage, this, &MainWindow::appendLog);
    connect(&server_, &TcpHttpServer::connectionCountChanged, this, &MainWindow::onConnectionCountChanged);
    connect(&tickTimer_, &QTimer::timeout, this, &MainWindow::onTick);
    tickTimer_.start(1000);

    updateUi();
}

void MainWindow::appendLog(const QString& text) {
    logView_->appendPlainText(QDateTime::currentDateTime().toString("HH:mm:ss  ") + text);
}

void MainWindow::onToggleClicked() {
    if (server_.isRunning()) {
        server_.stop();
    } else {
        QString error;
        if (!server_.start(static_cast<quint16>(portEdit_->value()), &error))
            appendLog(QStringLiteral("Не удалось запустить сервер: ") + error);
    }
    updateUi();
}

void MainWindow::onTick() {
    const size_t removed = backend_.games().purgeExpired();
    if (removed > 0)
        appendLog(QStringLiteral("Удалено устаревших игр: %1").arg(removed));
    updateUi();
}

void MainWindow::onConnectionCountChanged(int) {
    updateUi();
}

void MainWindow::updateUi() {
    const bool running = server_.isRunning();
    toggleButton_->setText(running ? QStringLiteral("Остановить") : QStringLiteral("Запустить"));
    portEdit_->setEnabled(!running);
    statusLabel_->setText(running
        ? QStringLiteral("● работает на порту %1").arg(server_.port())
        : QStringLiteral("○ остановлен"));

    const auto s = backend_.games().stats();
    statsLabel_->setText(QStringLiteral(
        "Подключений: %1   Запросов: %2   Активных игр: %3   Создано: %4   Побед: %5   Поражений: %6   Слов в словаре: %7")
        .arg(server_.connectionCount())
        .arg(backend_.requestsHandled())
        .arg(s.activeGames)
        .arg(s.totalCreated)
        .arg(s.totalWon)
        .arg(s.totalLost)
        .arg(s.dictionarySize));
}
