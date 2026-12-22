#include "mainwindow.h"
#include "core/lexer.h"

#include <QApplication>
#include <QDebug>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
#ifdef Q_OS_WIN
    qputenv("QT_QPA_PLATFORM", "windows:darkmode=0");
#endif
    QApplication a(argc, argv);
    a.setStyle(QStyleFactory::create("Fusion"));

    krz::Lexer lexer("celoe x = 5 + 3.14 <= drob !== staya;");
    for (const krz::Token &t : lexer.tokenize()){
        qDebug() << t.line << t.column << krz::typeName(t.type) << t.text.c_str();
    }
    MainWindow w;
    w.show();
    return a.exec();
}
