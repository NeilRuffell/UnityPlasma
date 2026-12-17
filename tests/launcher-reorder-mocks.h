#pragma once
// Mocks shared by the launcher reorder fixtures: a window backend with one
// unpinned window and a catalog whose movePinTo persists like the real
// ApplicationCatalog (one write, pinsChanged).
#include <QObject>
#include <QRect>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class MockWindows : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(QVariantMap outputDesktops READ outputDesktops NOTIFY desktopStateChanged)
    Q_PROPERTY(QString activeDesktop READ activeDesktop NOTIFY desktopStateChanged)
public:
    QVariantList rows;
    QVariantList entries() const { return rows; }
    QVariantMap outputDesktops() const { return {}; }
    QString activeDesktop() const { return {}; }
    Q_INVOKABLE bool request(int,const QString &) { return true; }
    Q_INVOKABLE int spread(const QVariantList &) { return 0; }
signals:
    void entriesChanged();
    void desktopStateChanged();
    void spreadFinished(int requestId,bool accepted);
};

class MockApplications : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList catalog READ catalog CONSTANT)
    Q_PROPERTY(QStringList pinIds READ pinIds NOTIFY pinsChanged)
public:
    // "missing" is pinned but absent from the catalog (no tile): the visible
    // slot must map to the right persistent index around it.
    QStringList pins;
    int writes=0;
    QStringList launched;
    QVariantList catalog() const {
        QVariantList c;
        for (const auto &id:{"a","b","c","d","e","f","g","h","i","j","k","l","vlc"})
            c.append(QVariantMap{{"identity",id},{"name",QString(id).toUpper()},{"icon","application-x-executable"}});
        return c;
    }
    QStringList pinIds() const { return pins; }
    Q_INVOKABLE void launch(const QString &id) { launched.append(id); }
    Q_INVOKABLE void setPinned(const QString &,bool) {}
    Q_INVOKABLE void movePin(const QString &,int) {}
    Q_INVOKABLE void openTrash() {}
    Q_INVOKABLE bool movePinTo(const QString &id,int index) {
        const auto from=pins.indexOf(id);
        if (from<0 || index<0 || index>=pins.size()) return false;
        if (from==index) return true;
        pins.move(from,index); ++writes; emit pinsChanged();
        return true;
    }
    void set(const QStringList &p) { pins=p; emit pinsChanged(); }
signals:
    void pinsChanged();
};

