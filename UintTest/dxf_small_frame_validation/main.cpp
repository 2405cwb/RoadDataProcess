#include "hnDxfInfoPreprocess.h"
#include <QApplication>
#include <QDir>
#include <iostream>

int main(int argc, char* argv[])
{
    std::cout << "starting" << std::endl;
    QApplication app(argc, argv);
    std::cout << "application ready" << std::endl;
    if (argc != 3) return 2;
    const QString input = QString::fromLocal8Bit(argv[1]);
    const QString output = QString::fromLocal8Bit(argv[2]);
    QDir().mkpath(output + "/" + QString::fromLocal8Bit("\xc9\xcf\xd0\xd0"));
    hnDxfInfoPreprocess preprocess;
    std::cout << "input=" << input.toUtf8().constData() << std::endl;
    const int result = preprocess.preprocess(false, QStringList(input), 141000, 141500,
        output, 3.75, 1);
    std::cout << "preprocess result=" << result << std::endl;
    return result == 0 ? 0 : 1;
}
