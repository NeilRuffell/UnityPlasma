#include <QApplication>
#include <QMainWindow>
#include <QMenuBar>
#include <QMenu>
#include <QLabel>
#include <QTimer>
#include <QDebug>
int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setDesktopFileName("org.unityplasma.menuprobe");
    QMainWindow window;
    window.setWindowTitle("UnityPlasma Menu Fixture A");
    window.resize(480,320);
    window.setCentralWidget(new QLabel("Disposable native menu fixture"));
    auto *bar=window.menuBar();
    bar->setNativeMenuBar(true);
    auto *file=bar->addMenu("ProbeFile");
    file->addAction("ProbeOpen", [&]{qInfo()<<"probe action invoked";});
    auto *edit=bar->addMenu("ProbeEdit");
    edit->addAction("ProbeCopy", [&]{qInfo()<<"probe copy invoked";});
    window.show();
    window.activateWindow();
    qInfo()<<"menu fixture shown; native"<<bar->isNativeMenuBar();
    QTimer::singleShot(5000,&app,[&]{
        window.setWindowTitle("UnityPlasma Menu Fixture B");
        edit->setTitle("ProbeView");
        qInfo()<<"menu fixture renamed"<<edit->title()<<edit->menuAction()->text();
    });
    QTimer::singleShot(10000,&app,[&]{
        // Separate structural change from property-only update.
        bar->removeAction(edit->menuAction());
        auto *tools=bar->addMenu("ProbeTools");
        tools->addAction("ProbeBuild", [&]{qInfo()<<"probe build invoked";});
        window.setWindowTitle("UnityPlasma Menu Fixture C");
        QStringList labels;
        for (auto *action : bar->actions()) labels.append(action->text());
        qInfo()<<"menu fixture rebuilt"<<labels;
    });
    QTimer::singleShot(17000,&app,[&]{window.close();qInfo()<<"menu fixture closed";app.quit();});
    return app.exec();
}
