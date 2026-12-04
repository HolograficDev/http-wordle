#pragma once
// Примитивное окно управления сервером: порт, кнопка Старт/Стоп, статистика, журнал.
// Окно собрано кодом (без .ui-файла), чтобы всё было видно в одном месте.

#include <QMainWindow>
#include <QTimer>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class TcpHttpServer;

namespace wordle::app { class WordleBackend; }

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(wordle::app::WordleBackend& backend, TcpHttpServer& server, QWidget* parent = nullptr);

public slots:
    void appendLog(const QString& text);

private slots:
    void onToggleClicked();
    void onTick();                       // раз в секунду: статистика + очистка старых игр
    void onConnectionCountChanged(int);

private:
    void updateUi();

    wordle::app::WordleBackend& backend_;
    TcpHttpServer& server_;

    QSpinBox* portEdit_;
    QPushButton* toggleButton_;
    QLabel* statusLabel_;
    QLabel* statsLabel_;
    QPlainTextEdit* logView_;
    QTimer tickTimer_;
};
