#pragma once

#include <QObject>
#include <QString>

namespace anime::app {

// A Windows notification, for when Andub is not the window in front. Works
// through a tray icon that exists only while the notification does.
class SystemNotice : public QObject {
    Q_OBJECT

public:
    static SystemNotice* instance();
    void show(const QString& title, const QString& text);

signals:
    void clicked();

private:
    using QObject::QObject;
    void remove();
    void* window_ = nullptr; // hidden HWND that gets the icon's messages
};

} // namespace anime::app
