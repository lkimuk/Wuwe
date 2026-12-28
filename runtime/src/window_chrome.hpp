#pragma once

#include <QObject>
#include <QWindow>
#include <QClipboard>
#include <QGuiApplication>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

// Keep native window commands in the desktop shell, outside the Consumer SDK.
class WindowChrome final : public QObject {
  Q_OBJECT
public:
  Q_INVOKABLE void copyTextToClipboard(const QString& text) { QGuiApplication::clipboard()->setText(text); }
  Q_INVOKABLE void showSystemMenu(QWindow* window, QPointF localPosition) {
#ifdef Q_OS_WIN
    if (!window) return;
    auto hwnd = reinterpret_cast<HWND>(window->winId());
    const auto menu = GetSystemMenu(hwnd, FALSE);
    if (!menu) return;
    const bool maximized = IsZoomed(hwnd) || window->visibility() == QWindow::Maximized ||
      window->visibility() == QWindow::FullScreen;
    EnableMenuItem(menu, SC_RESTORE, MF_BYCOMMAND | (maximized ? MF_ENABLED : MF_GRAYED));
    for (auto command : {SC_MOVE, SC_SIZE, SC_MAXIMIZE})
      EnableMenuItem(menu, command, MF_BYCOMMAND | (maximized ? MF_GRAYED : MF_ENABLED));
    const auto physical = (localPosition * window->devicePixelRatio()).toPoint();
    POINT point{physical.x(), physical.y()};
    if (!ClientToScreen(hwnd, &point)) return;
    const auto command = TrackPopupMenu(menu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD,
      point.x, point.y, 0, hwnd, nullptr);
    if (command == SC_RESTORE) window->showNormal();
    else if (command == SC_MAXIMIZE) window->showMaximized();
    else if (command) PostMessageW(hwnd, WM_SYSCOMMAND, command, 0);
#else
    Q_UNUSED(window)
    Q_UNUSED(localPosition)
#endif
  }
};
