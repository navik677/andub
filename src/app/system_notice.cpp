#include "system_notice.hpp"

#include <QCoreApplication>

#include <windows.h>
#include <shellapi.h>

namespace anime::app {

static constexpr UINT ICON_MESSAGE = WM_APP + 1;
static constexpr UINT ICON_ID = 1;

static LRESULT CALLBACK notice_proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == ICON_MESSAGE) {
        auto* self = SystemNotice::instance();
        const UINT event = LOWORD(l);
        if (event == NIN_BALLOONUSERCLICK || event == WM_LBUTTONUP) {
            // Windows lets the clicked program take the foreground: use it right away
            QMetaObject::invokeMethod(self, "clicked", Qt::DirectConnection);
        }
        if (event == NIN_BALLOONUSERCLICK || event == NIN_BALLOONTIMEOUT || event == NIN_BALLOONHIDE || event == WM_LBUTTONUP) {
            NOTIFYICONDATAW d{sizeof(d)};
            d.hWnd = h;
            d.uID = ICON_ID;
            Shell_NotifyIconW(NIM_DELETE, &d);
        }
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

SystemNotice* SystemNotice::instance() {
    static auto* n = new SystemNotice();
    return n;
}

void SystemNotice::remove() {
    if (!window_) return;
    NOTIFYICONDATAW d{sizeof(d)};
    d.hWnd = static_cast<HWND>(window_);
    d.uID = ICON_ID;
    Shell_NotifyIconW(NIM_DELETE, &d);
}

void SystemNotice::show(const QString& title, const QString& text) {
    HINSTANCE self = GetModuleHandleW(nullptr);
    if (!window_) {
        WNDCLASSEXW c{sizeof(c)};
        c.lpfnWndProc = notice_proc;
        c.hInstance = self;
        c.lpszClassName = L"AndubNotice";
        RegisterClassExW(&c);
        window_ = CreateWindowExW(0, c.lpszClassName, L"", 0, 0, 0, 0, 0, nullptr, nullptr, self, nullptr);
        if (!window_) return;
        connect(qApp, &QCoreApplication::aboutToQuit, this, &SystemNotice::remove);
    }
    remove();
    NOTIFYICONDATAW d{sizeof(d)};
    d.hWnd = static_cast<HWND>(window_);
    d.uID = ICON_ID;
    d.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    d.uCallbackMessage = ICON_MESSAGE;
    // The first icon of the executable is Andub's own (resources/andub.rc)
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    // Kept for good: Windows draws the notification after the call returns
    static HICON large = nullptr, small_icon = nullptr;
    if (!small_icon) ExtractIconExW(exe, 0, &large, &small_icon, 1);
    d.hIcon = small_icon;
    d.hBalloonIcon = large;
    d.dwInfoFlags = (large ? NIIF_USER | NIIF_LARGE_ICON : NIIF_INFO);
    wcscpy_s(d.szTip, L"Andub");
    wcsncpy_s(d.szInfoTitle, reinterpret_cast<const wchar_t*>(title.utf16()), _TRUNCATE);
    wcsncpy_s(d.szInfo, reinterpret_cast<const wchar_t*>(text.utf16()), _TRUNCATE);
    // The icon first: text sent together with a new icon is dropped by Windows 11
    bool ok = Shell_NotifyIconW(NIM_ADD, &d);
    d.uFlags |= NIF_INFO;
    ok = ok && Shell_NotifyIconW(NIM_MODIFY, &d);
    if (!ok) qWarning("[SystemNotice] Windows refused the notification (error %lu)", GetLastError());
}

} // namespace anime::app
