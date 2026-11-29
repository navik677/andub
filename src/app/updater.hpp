#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include "../services/update_info.hpp"

class QQmlEngine;
class QJSEngine;

namespace anime::app {

// Updates from GitHub releases. Checks and downloads in the background; the
// installer only runs when the user presses the button, and only if its
// SHA-256 matches the one GitHub publishes for the file.
class Updater : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // "idle", "checking", "current", "downloading", "ready", "available" (no
    // in-place update: portable copy or no installer), "failed"
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString version READ version NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(bool automatic READ automatic WRITE setAutomatic NOTIFY automaticChanged)
    Q_PROPERTY(bool installed READ installed CONSTANT)

public:
    static Updater* instance();
    static Updater* create(QQmlEngine*, QJSEngine*);

    QString state() const { return state_; }
    QString version() const { return QString::fromStdString(info_.version); }
    QString error() const { return error_; }
    bool automatic() const { return automatic_; }
    void setAutomatic(bool on);
    // Put there by the installer (a portable copy can't update itself)
    bool installed() const { return installed_; }

    Q_INVOKABLE void check();
    Q_INVOKABLE void apply();        // run the downloaded installer and quit
    Q_INVOKABLE void openPage() const;

signals:
    void stateChanged();
    void automaticChanged();

private:
    Updater();
    void set(const QString& state, const QString& error = {});
    void download();

    QString state_ = QStringLiteral("idle");
    QString error_;
    QString file_;
    UpdateInfo info_;
    bool automatic_ = true;
    bool installed_ = false;
};

} // namespace anime::app
