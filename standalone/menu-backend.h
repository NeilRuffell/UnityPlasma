#pragma once
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QTimer>
class WindowBackend;

// Direct D-BusMenu importer. Qualification-only polling makes property-only
// exporter updates observable even when no update signal is sent.
class MenuBackend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList menus READ menus NOTIFY changed)
    Q_PROPERTY(int windowKey READ windowKey NOTIFY changed)
public:
    explicit MenuBackend(WindowBackend *windows,QObject *parent=nullptr);
    QVariantList menus() const { return m_menus; }
    int windowKey() const { return m_key; }
    QVariantMap evidence() const;
    bool fixtureClick(uint pid);
signals:
    void changed();
private:
    void refresh();
    WindowBackend *m_windows;
    QTimer m_timer;
    QVariantList m_menus;
    QString m_service,m_path,m_caption;
    int m_key=-1;
    uint m_pid=0;
    int m_generation=0;
    bool m_pending=false,m_clicked=false;
};
