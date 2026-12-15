#include <QApplication>
#include <QMainWindow>
#include <QMenuBar>
#include <QMenu>
#include <QLabel>
#include <QTimer>
#include <QDebug>
#include <QDBusConnection>
#include <QAction>
#include <QSystemTrayIcon>
#include <QPixmap>
#include <QPainter>
int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setDesktopFileName("org.unityplasma.menuprobe");
    if (app.arguments().contains("--indicators")) {
        app.setQuitOnLastWindowClosed(false);
        QPixmap pix(48,48); pix.fill(Qt::transparent);
        QPainter painter(&pix); painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(QColor("#e95420")); painter.setPen(Qt::NoPen);
        painter.drawEllipse(3,3,42,42); painter.end();
        QSystemTrayIcon tray{QIcon(pix)};
        tray.setToolTip("UnityPlasma Indicator Fixture");
        const bool controlsGate=qEnvironmentVariable("UNITYQT_TRAY_CONTROLS_GATE")=="1";
        QMenu context;
        if (controlsGate) {
            context.addAction("ProbeTrayAction",[]{qInfo()<<"fixture tray menu action invoked";});
            QObject::connect(&context,&QMenu::aboutToShow,[]{qInfo()<<"fixture tray menu aboutToShow";});
            tray.setContextMenu(&context);
        }
        bool updateScheduled=false;
        QObject::connect(&tray,&QSystemTrayIcon::activated,&app,[&](QSystemTrayIcon::ActivationReason reason){
            if (reason==QSystemTrayIcon::Trigger) {
                qInfo()<<"fixture tray activated Trigger";
                if (qEnvironmentVariable("UNITYQT_TRAY_SIGNAL_GATE")=="1" && !updateScheduled) {
                    updateScheduled=true;
                    QTimer::singleShot(1200,&app,[&]{
                        QPixmap updated(48,48); updated.fill(Qt::transparent);
                        QPainter p(&updated); p.setRenderHint(QPainter::Antialiasing);
                        p.setBrush(QColor("#26a69a")); p.setPen(Qt::NoPen);
                        p.drawEllipse(3,3,42,42);p.end();
                        tray.setIcon(QIcon(updated));
                        qInfo()<<"fixture tray icon changed";
                    });
                }
            } else if (reason==QSystemTrayIcon::MiddleClick) qInfo()<<"fixture tray activated MiddleClick";
            else qInfo()<<"fixture tray activation other"<<int(reason);
        });
        qInfo()<<"fixture tray available"<<QSystemTrayIcon::isSystemTrayAvailable();
        tray.show();
        qInfo()<<"fixture tray shown";
        QTimer::singleShot(controlsGate ? 16000 : 7000,&app,[&]{tray.hide();qInfo()<<"fixture tray hidden";});
        QTimer::singleShot(controlsGate ? 18000 : 11000,&app,[&]{app.quit();});
        return app.exec();
    }
    QMainWindow window;
    window.setWindowTitle("UnityPlasma Menu Fixture A");
    window.resize(480,320);
    window.setCentralWidget(new QLabel("Disposable native menu fixture"));
    auto *bar=window.menuBar();
    bar->setNativeMenuBar(true);
    auto *file=bar->addMenu("ProbeFile");
    auto *open=file->addAction("ProbeOpen", [&]{qInfo()<<"probe action invoked";});
    QObject::connect(file,&QMenu::aboutToShow,[]{qInfo()<<"fixture file aboutToShow";});
    if (qEnvironmentVariable("UNITYQT_NATIVE_MENU_GATE")=="1") {
        file->addSeparator();
        auto *disabled=file->addAction("ProbeDisabled",[]{qInfo()<<"UNEXPECTED disabled callback";});
        disabled->setEnabled(false);
    }
    auto *edit=bar->addMenu("ProbeEdit");
    edit->addAction("ProbeCopy", [&]{qInfo()<<"probe copy invoked";});
    const bool cascadeGate=qEnvironmentVariable("UNITYQT_NATIVE_MENU_GATE")=="1";
    if (cascadeGate) {
        auto *more=edit->addMenu("ProbeMore");
        QObject::connect(more,&QMenu::aboutToShow,[]{qInfo()<<"fixture nested aboutToShow";});
        more->addAction("ProbeNested",[]{qInfo()<<"fixture nested invoked";});
        auto *disabled=more->addAction("ProbeNestedDisabled",[]{qInfo()<<"UNEXPECTED nested disabled callback";});
        disabled->setEnabled(false);
        auto *deep=more->addMenu("ProbeDeeper");
        QObject::connect(deep,&QMenu::aboutToShow,[]{qInfo()<<"fixture deep aboutToShow";});
        deep->addAction("ProbeDeepAction",[]{qInfo()<<"fixture deep invoked";});
    }
    window.show();
    window.activateWindow();
    qInfo().noquote()<<"UNITY_MENU_BUS"<<QDBusConnection::sessionBus().baseService();
    qInfo()<<"menu fixture shown; native"<<bar->isNativeMenuBar();
    if (app.arguments().contains("--preview")) {
        window.setWindowTitle("UnityPlasma Preview Test");
        static_cast<QLabel *>(window.centralWidget())->setText("Test the global menu, window controls and launcher.\nClose this window when finished.");
        return app.exec();
    }
    QTimer::singleShot(cascadeGate ? 8000 : 5000,&app,[&]{
        window.setWindowTitle("UnityPlasma Menu Fixture B");
        edit->setTitle("ProbeView");
        open->setText("ProbeOpenUpdated");
        qInfo()<<"menu fixture renamed"<<edit->title()<<edit->menuAction()->text();
    });
    if (qEnvironmentVariable("UNITYQT_MENU_SIGNAL_GATE")=="1") {
        QTimer::singleShot(cascadeGate ? 12000 : 8500,&app,[&]{
            // Same active window and unchanged title; only top-level label.
            edit->setTitle("ProbeNavigate");
            qInfo()<<"menu fixture same-title rename"<<edit->title()<<window.windowTitle();
        });
    }
    QTimer::singleShot(cascadeGate ? 25000 : 13000,&app,[&]{
        // Separate structural change from property-only update.
        bar->removeAction(edit->menuAction());
        auto *tools=bar->addMenu("ProbeTools");
        tools->addAction("ProbeBuild", [&]{qInfo()<<"probe build invoked";});
        if (cascadeGate) {
            auto *toggle=tools->addAction("ProbeToggle");
            toggle->setCheckable(true);
            toggle->setChecked(true);
            QObject::connect(toggle,&QAction::triggered,&app,[](bool checked){
                qInfo()<<"fixture toggle triggered"<<checked;
            });
        }
        window.setWindowTitle("UnityPlasma Menu Fixture C");
        QStringList labels;
        for (auto *action : bar->actions()) labels.append(action->text());
        qInfo()<<"menu fixture rebuilt"<<labels;
    });
    QTimer::singleShot(cascadeGate ? 43000 : 22000,&app,[&]{window.close();qInfo()<<"menu fixture closed";app.quit();});
    return app.exec();
}
