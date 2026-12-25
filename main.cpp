#include "mainwindow.h"
#include "core/lexer.h"
#include "core/Parser.h"

#include <QApplication>
#include <QByteArray>
#include <QDebug>
#include <QFile>
#include <QString>
#include <QStringList>

#ifndef PROJECT_DIR
#define PROJECT_DIR "."
#endif

// true  = печатать список токенов лексера
// false = только результат разбора
static const bool kPrintTokens = true;

static void checkFile(const QString &path)
{
    qDebug().noquote() << "=== " + path;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning().noquote() << "Не удалось открыть файл:" << path;
        return;
    }
    const QByteArray bytes = file.readAll();

    // 1. лексический анализ
    krz::Lexer lexer(bytes.toStdString());
    const std::vector<krz::Token> tokens = lexer.tokenize();

    if (kPrintTokens) {
        for (const krz::Token &t : tokens) {
            qDebug().noquote()
            << QString("%1:%2\t%3\t%4\t'%5'")
                    .arg(t.line)
                    .arg(t.column)
                    .arg(QString::fromUtf8(krz::categoryName(krz::categoryOf(t.type))))
                    .arg(QString::fromUtf8(krz::typeName(t.type)))
                    .arg(QString::fromStdString(t.text));
        }
    }

    if (!lexer.errors().empty()) {
        qDebug().noquote() << "Ошибки лексера:";
        for (const std::string &e : lexer.errors())
            qDebug().noquote() << QString("  ") + QString::fromStdString(e);
        return;   // с битыми токенами парсер запускать смысла нет
    }

    // 2. синтаксический анализ
    krz::Parser parser(tokens);
    if (parser.parse()) {
        qDebug().noquote() << "Синтаксис верный";
    } else {
        qDebug().noquote() << "Синтаксические ошибки:";
        for (const std::string &e : parser.errors())
            qDebug().noquote() << QString("  ") + QString::fromStdString(e);
    }
}

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // без аргументов проверяем programm.txt из папки проекта,
    // иначе проверяем все файлы, переданные в аргументах
    QStringList paths;
    for (int i = 1; i < argc; ++i)
        paths << QString::fromLocal8Bit(argv[i]);
    if (paths.isEmpty())
        paths << QString::fromUtf8(PROJECT_DIR) + "/programm.txt";

    for (const QString &p : paths)
        checkFile(p);

    // окна пока нет, поэтому цикл событий не нужен
    // (иначе программа не завершится сама)
    return 0;
}
