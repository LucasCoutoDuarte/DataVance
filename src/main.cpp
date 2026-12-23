#include <windows.h>
#include "ui/main_window.h"
#include "core/i18n.h"

// Entry point for native Windows GUI applications
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // Enable High-DPI awareness on Windows 10/11
    typedef BOOL(WINAPI* SetProcessDpiAwarenessContextProc)(DPI_AWARENESS_CONTEXT);
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    if (hUser32) {
        SetProcessDpiAwarenessContextProc setDpiContext = 
            (SetProcessDpiAwarenessContextProc)GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
        if (setDpiContext) {
            setDpiContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        }
    }

    datavance::i18n::set_language(datavance::i18n::load_language());      // choice kept in %APPDATA%\DataVance\config.ini

    if (!datavance::ui::MainWindow::instance().create(hInstance, nCmdShow)) {
        MessageBoxW(NULL, datavance::trw("ui.startup_failed").c_str(), datavance::trw("ui.error").c_str(), MB_ICONERROR);
        return 1;
    }

    return datavance::ui::MainWindow::instance().run();
}
