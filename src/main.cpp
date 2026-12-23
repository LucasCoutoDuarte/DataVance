#include <windows.h>
#include "ui/main_window.h"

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

    if (!datavance::ui::MainWindow::instance().create(hInstance, nCmdShow)) {
        MessageBoxW(NULL, L"Falha ao inicializar a interface do DataVance.", L"Erro", MB_ICONERROR);
        return 1;
    }

    return datavance::ui::MainWindow::instance().run();
}
