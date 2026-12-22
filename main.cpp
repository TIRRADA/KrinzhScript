#include "mainwindow.h"
#include "core/lexer.h"

#include <QApplication>
#include <QByteArray>
#include <QDebug>
#include <QFile>
#include <QString>

#ifndef PROJECT_DIR
#define PROJECT_DIR "."
#endif

static void runLexerOnFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        qWarning().noquote() << "Не удалось открыть файл:" << path;
        return;
    }
    const QByteArray bytes = file.readAll();

    krz::Lexer lexer(bytes.toStdString());
    const std::vector<krz::Token> tokens = lexer.tokenize();

    for (const krz::Token &t : tokens) {
        qDebug().noquote()
        << QString("%1:%2\t%3\t%4\t'%5'")
                .arg(t.line)
                .arg(t.column)
                .arg(QString::fromUtf8(krz::categoryName(krz::categoryOf(t.type))))
                .arg(QString::fromUtf8(krz::typeName(t.type)))
                .arg(QString::fromStdString(t.text));
    }

    if (!lexer.errors().empty()) {
        qDebug().noquote() << "\nОшибки лексера:";
        for (const std::string &e : lexer.errors()){
            qDebug().noquote() << QString("  ") + QString::fromStdString(e);
        }
    }
}

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QString path = QString::fromUtf8(PROJECT_DIR) + "/programm.txt";
    if (argc > 1){
        path = QString::fromLocal8Bit(argv[1]);
    }
    runLexerOnFile(path);

    return a.exec();
}
