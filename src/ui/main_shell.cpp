#include "main_window.h"
#include "../data/demo_data.h"
#include "../core/distributions.h"
#include "../data/manual.h"
#include <commctrl.h>
#include <richedit.h>
#include <sstream>
#include <iomanip>
#include <algorithm>

namespace datavance {
namespace ui {

// Static window procedure dispatcher
static LRESULT CALLBACK WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    return MainWindow::instance().handle_message(hwnd, uMsg, wParam, lParam);
}

// Chart panel custom window procedure
static LRESULT CALLBACK ChartWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    if (uMsg == WM_ERASEBKGND) {
        return 1; // Double-buffering prevents flicker
    }
    if (uMsg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;

        MainWindow& mw = MainWindow::instance();
        mw.handle_message(hwnd, WM_USER + 100, (WPARAM)hdc, MAKELPARAM(w, h));

        EndPaint(hwnd, &ps);
        return 0;
    }
    if (uMsg == WM_RBUTTONUP) {
        POINT pt;
        GetCursorPos(&pt);
        HMENU hMenu = CreatePopupMenu();
        AppendMenuW(hMenu, MF_STRING, 1703, L"Salvar Gráfico Como... (PNG, JPEG, SVG, PDF)");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, 1704, L"Exportar como PNG (300 DPI)...");
        AppendMenuW(hMenu, MF_STRING, 1705, L"Exportar como JPEG (95%)...");
        AppendMenuW(hMenu, MF_STRING, 1706, L"Exportar como SVG (Vetorial)...");
        AppendMenuW(hMenu, MF_STRING, 1707, L"Exportar como PDF (Documento)...");
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, 1708, L"Copiar Gráfico para Área de Transferência (Word/PowerPoint)");
        int cmd = TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_RETURNCMD, pt.x, pt.y, 0, hwnd, NULL);
        DestroyMenu(hMenu);
        if (cmd > 0) {
            SendMessageW(MainWindow::instance().get_hwnd(), WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

// Tab panel custom window procedure to forward WM_COMMAND, WM_DRAWITEM, and WM_CTLCOLOR* to MainWindow
static LRESULT CALLBACK TabPanelWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_COMMAND:
            return SendMessageW(GetParent(hwnd), WM_COMMAND, wParam, lParam);
        case WM_DRAWITEM:
            return SendMessageW(GetParent(hwnd), WM_DRAWITEM, wParam, lParam);
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLORLISTBOX:
            return SendMessageW(GetParent(hwnd), uMsg, wParam, lParam);
        case WM_ERASEBKGND: {
            HDC hdc = (HDC)wParam;
            RECT rc;
            GetClientRect(hwnd, &rc);
            HWND parent = GetParent(hwnd);
            HBRUSH br = (HBRUSH)SendMessageW(parent, WM_CTLCOLORSTATIC, (WPARAM)hdc, (LPARAM)hwnd);
            FillRect(hdc, &rc, br ? br : (HBRUSH)GetStockObject(WHITE_BRUSH));
            return 1;
        }
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

// System Dark Mode detection via Windows Registry
static bool is_system_dark_mode() {
    HKEY hKey;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD value = 1;
        DWORD size = sizeof(value);
        if (RegQueryValueExW(hKey, L"AppsUseLightTheme", NULL, NULL, (LPBYTE)&value, &size) == ERROR_SUCCESS) {
            RegCloseKey(hKey);
            return (value == 0);
        }
        RegCloseKey(hKey);
    }
    return false;
}

// Singleton accessor
MainWindow& MainWindow::instance() {
    static MainWindow inst;
    return inst;
}

MainWindow::MainWindow() {
    ChartRenderer::init();
    status_text = L"Pronto | Modo de Alta Precisão 64-bit | DataVance";
}

MainWindow::~MainWindow() {
    ChartRenderer::shutdown();
    destroy_fonts();
    if (brBg) DeleteObject(brBg);
    if (brCard) DeleteObject(brCard);
    if (brField) DeleteObject(brField);
    if (hLogoLarge) DestroyIcon(hLogoLarge);
    if (hLogoNav) DestroyIcon(hLogoNav);
}

void MainWindow::destroy_fonts() {
    if (hFontUI) { DeleteObject(hFontUI); hFontUI = NULL; }
    if (hFontUIStrong) { DeleteObject(hFontUIStrong); hFontUIStrong = NULL; }
    if (hFontTitle) { DeleteObject(hFontTitle); hFontTitle = NULL; }
    if (hFontCaption) { DeleteObject(hFontCaption); hFontCaption = NULL; }
    if (hFontMono) { DeleteObject(hFontMono); hFontMono = NULL; }
    if (hFontIcon) { DeleteObject(hFontIcon); hFontIcon = NULL; }
    if (hFontIconSmall) { DeleteObject(hFontIconSmall); hFontIconSmall = NULL; }
}

HFONT MainWindow::font_for_role(int role) const {
    switch (role) {
        case 1: return hFontUIStrong;
        case 2: return hFontTitle;
        case 3: return hFontCaption;
        case 4: return hFontMono;
        default: return hFontUI;
    }
}

void MainWindow::setup_fonts() {
    destroy_fonts();

    // Primary UI Fonts: Segoe UI Variable / Segoe UI
    hFontUI = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    hFontUIStrong = CreateFontW(-S(13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    hFontTitle = CreateFontW(-S(20), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Display");
    if (!hFontTitle) {
        hFontTitle = CreateFontW(-S(20), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    }

    hFontCaption = CreateFontW(-S(11), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    // Modern Sans-Serif Monospace Font for ASCII statistical reports and matrices:
    // Consolas matches Segoe UI in weight and ClearType rendering, and is native to Windows.
    hFontMono = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    if (!hFontMono) {
        hFontMono = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    }

    hFontIcon = CreateFontW(-S(16), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    hFontIconSmall = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

void MainWindow::apply_theme() {
    th.dark = is_system_dark_mode();

    if (th.dark) {
        th.bg = RGB(32, 32, 32);            // Fluent Dark Background (#202020)
        th.card = RGB(44, 44, 44);          // Card Surface (#2C2C2C)
        th.card_border = RGB(58, 58, 58);   // 1px Border
        th.text = RGB(255, 255, 255);       // High-contrast white
        th.text2 = RGB(175, 175, 175);      // Secondary label gray
        th.accent = RGB(157, 184, 232);     // Accessible light blue on dark (#9DB8E8)
        th.accent_fill = RGB(45, 78, 138);  // Navy variant for dark theme
        th.accent_hover = RGB(58, 96, 165);
        th.accent_press = RGB(38, 65, 115);
        th.on_accent = RGB(255, 255, 255);
        th.nav_hover = RGB(48, 48, 48);
        th.nav_selected = RGB(44, 44, 44);
        th.btn_fill = RGB(48, 48, 48);
        th.btn_hover = RGB(60, 60, 60);
        th.btn_press = RGB(40, 40, 40);
        th.btn_border = RGB(70, 70, 70);
        th.field = RGB(38, 38, 38);
    } else {
        th.bg = RGB(243, 243, 243);         // Fluent Light Background (#F3F3F3)
        th.card = RGB(255, 255, 255);       // Card Surface White (#FFFFFF)
        th.card_border = RGB(229, 229, 229);// Subtle stroke (#E5E5E5)
        th.text = RGB(26, 26, 26);          // Primary text (#1A1A1A)
        th.text2 = RGB(95, 95, 95);         // Secondary text (#5F5F5F)
        th.accent = RGB(31, 56, 100);       // Brand Navy Blue (#1F3864)
        th.accent_fill = RGB(31, 56, 100);  // Primary button navy
        th.accent_hover = RGB(45, 78, 138);
        th.accent_press = RGB(24, 43, 77);
        th.on_accent = RGB(255, 255, 255);
        th.nav_hover = RGB(234, 234, 234);
        th.nav_selected = RGB(255, 255, 255);
        th.btn_fill = RGB(255, 255, 255);
        th.btn_hover = RGB(246, 246, 246);
        th.btn_press = RGB(238, 238, 238);
        th.btn_border = RGB(218, 218, 218);
        th.field = RGB(255, 255, 255);
    }

    if (brBg) DeleteObject(brBg);
    if (brCard) DeleteObject(brCard);
    if (brField) DeleteObject(brField);
    brBg = CreateSolidBrush(th.bg);
    brCard = CreateSolidBrush(th.card);
    brField = CreateSolidBrush(th.field);

    // Apply dark title bar if running on Windows 10/11
    if (hwndMain) {
        typedef HRESULT (WINAPI* DwmSetWindowAttributeProc)(HWND, DWORD, LPCVOID, DWORD);
        HMODULE hDwm = GetModuleHandleW(L"dwmapi.dll");
        if (!hDwm) hDwm = LoadLibraryW(L"dwmapi.dll");
        if (hDwm) {
            DwmSetWindowAttributeProc setAttr = (DwmSetWindowAttributeProc)GetProcAddress(hDwm, "DwmSetWindowAttribute");
            if (setAttr) {
                BOOL dark = th.dark ? TRUE : FALSE;
                setAttr(hwndMain, 20, &dark, sizeof(dark)); // DWMWA_USE_IMMERSIVE_DARK_MODE (Win11 / Win10 2004+)
                setAttr(hwndMain, 19, &dark, sizeof(dark)); // Pre-2004 fallback
            }
        }
    }
}

// Navigation structure
struct NavItemInfo {
    const wchar_t* title;
    const wchar_t* icon;
    const wchar_t* desc;
};

static const NavItemInfo g_nav_items[10] = {
    { L"Delineamentos e ANOVA",      L"[A]", L"Análise de variância para DIC, DBC, DQL, Fatoriais e Parcelas" },
    { L"Testes de Médias",           L"[M]", L"Tukey, Scott-Knott, Duncan, Dunnett, SNK e t com letras estatísticas" },
    { L"Regressão e Curvas",         L"[R]", L"Modelos de 1º a 4º grau, ANOVA da regressão, ponto crítico e correlação" },
    { L"Não-Paramétricos",           L"[N]", L"Kruskal-Wallis, Mann-Whitney, Friedman, Bartlett e Cochran Q" },
    { L"Descritiva e Normalidade",   L"[D]", L"Medidas resumo por coluna, Shapiro-Wilk e Kolmogorov-Smirnov (Lilliefors)" },
    { L"Análise Multivariada",       L"[P]", L"Componentes Principais (PCA), matriz de correlação com mapa de calor e AHP (Saaty)" },
    { L"Dados",                      L"[T]", L"Digite, cole (Ctrl+V) ou importe a tabela; a primeira linha pode ter os nomes das colunas" },
    { L"Gráficos Visuais",           L"[G]", L"Visualização e exportação direta em PNG (300 DPI), SVG, PDF e JPEG" },
    { L"Croqui e Sorteio",           L"[C]", L"Sorteio dos tratamentos nas parcelas, desenho da área e caderno de campo pronto para digitar" },
    { L"Manual e ajuda",           L"[?]", L"Quando usar cada análise, como montar a tabela e como ler o resultado. F1 abre o tópico da tela em que você está" }
};

RECT MainWindow::nav_item_rect(int index) const {
    RECT rc = {};
    int sidebar_w = S(240);
    int start_y = S(85);
    int item_h = S(44);
    int item_gap = S(4);

    rc.left = S(12);
    rc.right = sidebar_w - S(12);
    rc.top = start_y + index * (item_h + item_gap);
    rc.bottom = rc.top + item_h;
    return rc;
}

int MainWindow::nav_hit_test(int x, int y) const {
    if (x < 0 || x > S(240)) return -1;
    for (int i = 0; i < 10; ++i) {
        RECT r = nav_item_rect(i);
        if (x >= r.left && x <= r.right && y >= r.top && y <= r.bottom) {
            return i;
        }
    }
    return -1;
}

HWND MainWindow::add_label(HWND parent, const wchar_t* text, int x, int y, int w, int h, int role) {
    HWND lbl = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
                               S(x), S(y), S(w), S(h), parent, NULL, hInst, NULL);
    SendMessageW(lbl, WM_SETFONT, (WPARAM)font_for_role(role), TRUE);
    layout_items.push_back({ lbl, x, y, w, h, role });
    return lbl;
}

HWND MainWindow::add_button(HWND parent, const wchar_t* text, int id, int x, int y, int w, int h, bool primary, wchar_t icon) {
    HWND btn = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                               S(x), S(y), S(w), S(h), parent, (HMENU)(INT_PTR)id, hInst, NULL);
    SendMessageW(btn, WM_SETFONT, (WPARAM)(primary ? hFontUIStrong : hFontUI), TRUE);
    layout_items.push_back({ btn, x, y, w, h, primary ? 1 : 0 });
    return btn;
}

HWND MainWindow::add_combo(HWND parent, int id, int x, int y, int w, std::initializer_list<const wchar_t*> items, int sel) {
    HWND cb = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                              S(x), S(y), S(w), S(200), parent, (HMENU)(INT_PTR)id, hInst, NULL);
    SendMessageW(cb, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    for (auto it : items) {
        SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)it);
    }
    SendMessageW(cb, CB_SETCURSEL, sel, 0);
    layout_items.push_back({ cb, x, y, w, 28, 0 });
    combos.push_back(cb);
    return cb;
}

HWND MainWindow::add_edit(HWND parent, int id, const wchar_t* text, int x, int y, int w) {
    HWND ed = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text, WS_CHILD | WS_VISIBLE | ES_LEFT | ES_AUTOHSCROLL,
                              S(x), S(y), S(w), S(24), parent, (HMENU)(INT_PTR)id, hInst, NULL);
    SendMessageW(ed, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    layout_items.push_back({ ed, x, y, w, 24, 0 });
    edits.push_back(ed);
    return ed;
}

bool MainWindow::create(HINSTANCE hInstance, int nCmdShow) {
    hInst = hInstance;

    // Detect DPI for Per-Monitor V2 High-DPI support
    typedef UINT (WINAPI* GetDpiForSystemProc)();
    GetDpiForSystemProc getDpi = (GetDpiForSystemProc)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem");
    if (getDpi) dpi = getDpi();
    if (dpi < 96) dpi = 96;

    apply_theme();
    setup_fonts();

    // Load multi-resolution application icons
    hLogoLarge = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, S(128), S(128), LR_DEFAULTCOLOR);
    hLogoNav   = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, S(36), S(36), LR_DEFAULTCOLOR);
    HICON hIconSm = (HICON)LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON, S(16), S(16), LR_DEFAULTCOLOR);

    // Register main window class
    WNDCLASSEXW wcex = {};
    wcex.cbSize = sizeof(WNDCLASSEXW);
    wcex.style = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc = WndProc;
    wcex.hInstance = hInstance;
    wcex.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wcex.hbrBackground = brBg;
    wcex.lpszClassName = L"DataVanceWin11Class";
    wcex.hIcon = hLogoNav ? hLogoNav : LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    wcex.hIconSm = hIconSm ? hIconSm : LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    RegisterClassExW(&wcex);

    // Register chart panel window class
    WNDCLASSEXW cwcex = {};
    cwcex.cbSize = sizeof(WNDCLASSEXW);
    cwcex.lpfnWndProc = ChartWndProc;
    cwcex.hInstance = hInstance;
    cwcex.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    cwcex.hbrBackground = brCard;
    cwcex.lpszClassName = L"DataVanceChartPanel";
    RegisterClassExW(&cwcex);

    // Register tab panel custom window class (for message forwarding and rendering)
    WNDCLASSEXW tpwcex = {};
    tpwcex.cbSize = sizeof(WNDCLASSEXW);
    tpwcex.style = CS_HREDRAW | CS_VREDRAW;
    tpwcex.lpfnWndProc = TabPanelWndProc;
    tpwcex.hInstance = hInstance;
    tpwcex.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    tpwcex.hbrBackground = brCard;
    tpwcex.lpszClassName = L"DataVanceTabPanel";
    RegisterClassExW(&tpwcex);

    // Create main window (Initial size: 1260 x 820 scaled)
    hwndMain = CreateWindowExW(
        0, L"DataVanceWin11Class",
        L"DataVance - Estatística Experimental",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, S(1260), S(820),
        NULL, NULL, hInstance, NULL
    );

    if (!hwndMain) return false;

    // Set big and small window icons
    SendMessageW(hwndMain, WM_SETICON, ICON_BIG, (LPARAM)wcex.hIcon);
    SendMessageW(hwndMain, WM_SETICON, ICON_SMALL, (LPARAM)wcex.hIconSm);

    create_controls();

    // Start on the data tab with the DIC example, so the expected layout is visible
    on_load_demo(0);
    switch_tab(6);

    ShowWindow(hwndMain, nCmdShow);
    UpdateWindow(hwndMain);

    return true;
}

int MainWindow::run() {
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F5) {
            run_current_tab();
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_F1) {
            open_manual_for_screen();
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && current_tab == 9) {   // clears the manual search
            SetWindowTextW(edit_manual_search, L"");
            SetFocus(edit_manual_search);
            continue;
        }
        // Ctrl+A selects all text in the focused edit box
        if (msg.message == WM_KEYDOWN && msg.wParam == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
            wchar_t cls[16] = {};
            GetClassNameW(msg.hwnd, cls, 16);
            if (lstrcmpiW(cls, L"EDIT") == 0) {
                SendMessageW(msg.hwnd, EM_SETSEL, 0, -1);
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}

void MainWindow::create_controls() {
    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&icex);

    // 9 Panels (one for each sidebar category)
    tab_panels.resize(10);
    for (int i = 0; i < 10; ++i) {
        tab_panels[i] = CreateWindowExW(0, L"DataVanceTabPanel", L"", WS_CHILD | (i == 0 ? WS_VISIBLE : 0) | WS_CLIPCHILDREN,
                                        0, 0, 100, 100, hwndMain, NULL, hInst, NULL);
    }

    // -------------------------------------------------------------
    // Tab 0: Delineamentos e ANOVA
    // -------------------------------------------------------------
    HWND p0 = tab_panels[0];
    add_label(p0, L"Delineamento:", 16, 14, 110, 20);
    cb_design_type = add_combo(p0, 1001, 130, 10, 310, {
        L"DIC - Inteiramente Casualizado",
        L"DBC - Blocos ao Acaso",
        L"DQL - Quadrado Latino",
        L"Fatorial A x B (DIC)",
        L"Fatorial A x B (Blocos)",
        L"Parcelas Subdivididas (Split-Plot)",
        L"Fatorial A x B x C (DIC)",
        L"Fatorial A x B x C (Blocos)",
        L"Fatorial A x B + Adicional (DIC)",
        L"Fatorial A x B + Adicional (Blocos)",
        L"Parcelas Subdivididas no Tempo (DIC)",
        L"Parcelas Subdivididas no Tempo (Blocos)",
        L"Análise Conjunta de Locais/Anos (DIC)",
        L"Análise Conjunta de Locais/Anos (Blocos)",
        L"ANCOVA - Covariância (DIC)",
        L"ANCOVA - Covariância (Blocos)"
    }, 0);

    add_label(p0, L"Comparação de Médias:", 460, 14, 160, 20);
    cb_anova_mean_test = add_combo(p0, 1005, 625, 10, 260, {
        L"Teste de Tukey (HSD)",
        L"Teste de Scott-Knott",
        L"Teste de Duncan",
        L"Teste de Dunnett (c/ Controle)",
        L"Teste SNK (Student-Newman-Keuls)",
        L"Teste t de Student (LSD Fisher)",
        L"Teste de Bonferroni",
        L"Teste de Scheffé",
        L"Games-Howell (variâncias desiguais)",
        L"Waller-Duncan (bayesiano)"
    }, 0);

    lbl_anova_f1 = add_label(p0, L"Tratamentos:", 16, 50, 112, 20);
    edit_anova_trats = add_edit(p0, 1002, L"4", 130, 48, 48);

    lbl_anova_f2 = add_label(p0, L"Repetições:", 192, 50, 100, 20);
    edit_anova_reps = add_edit(p0, 1003, L"5", 294, 48, 48);

    lbl_anova_f3 = add_label(p0, L"Blocos:", 356, 50, 116, 20);
    edit_anova_blocks = add_edit(p0, 1004, L"0", 474, 48, 48);

    add_label(p0, L"Significância:", 538, 50, 85, 20);
    cb_anova_alpha = add_combo(p0, 1006, 625, 46, 260, {
        L"5% de probabilidade (alpha = 0.05)",
        L"1% de probabilidade (alpha = 0.01)"
    }, 0);

    btn_run_anova = add_button(p0, L"Executar ANOVA (F5)", 1007, 16, 88, 210, 34, true, L'A');
    btn_demo_anova = add_button(p0, L"Carregar exemplo deste delineamento", 1008, 238, 88, 280, 34, false, L'D');
    add_label(p0, L"Regressão:", 538, 96, 85, 20);
    cb_anova_regression = add_combo(p0, 1009, 625, 92, 260, {
        L"Automática (níveis numéricos)",
        L"Não fazer"
    }, 0);
    hint_labels.push_back(lbl_anova_hint = add_label(p0, L"", 16, 130, 960, 36, 3));

    // -------------------------------------------------------------
    // Tab 1: Testes de Médias
    // -------------------------------------------------------------
    HWND p1 = tab_panels[1];
    add_label(p1, L"Método de Comparação:", 16, 16, 170, 20);
    cb_mean_test_type = add_combo(p1, 1101, 190, 12, 280, {
        L"Teste de Tukey (HSD)",
        L"Teste de Scott-Knott",
        L"Teste de Duncan",
        L"Teste de Dunnett (Controle)",
        L"Teste SNK (Newman-Keuls)",
        L"Teste t de Student (DMS Fisher)",
        L"Teste de Bonferroni",
        L"Teste de Scheffé",
        L"Games-Howell (variâncias desiguais)",
        L"Waller-Duncan (bayesiano)"
    }, 0);

    add_label(p1, L"Nível Alpha:", 490, 16, 90, 20);
    cb_mean_test_alpha = add_combo(p1, 1102, 585, 12, 160, {
        L"5% (0.05)",
        L"1% (0.01)"
    }, 0);

    add_label(p1, L"Controle (nº do tratamento, só Dunnett):", 16, 52, 260, 20);
    edit_control_index = add_edit(p1, 1103, L"1", 280, 50, 45);

    btn_run_mean_test = add_button(p1, L"Executar teste de médias (F5)", 1104, 16, 88, 260, 34, true, L'M');
    add_button(p1, L"Testar contrastes", 1106, 288, 88, 170, 34, false, L'C');
    add_label(p1, L"Contrastes (um por linha):", 490, 52, 180, 20);
    edit_contrasts = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT",
        L"Testemunha vs demais: T1 vs T2 T3 T4\r\nT2 vs T3 T4\r\nT3 vs T4",
        WS_CHILD | WS_VISIBLE | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL,
        S(675), S(48), S(290), S(76), p1, (HMENU)1105, hInst, NULL);
    SendMessageW(edit_contrasts, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    layout_items.push_back({ edit_contrasts, 675, 48, 290, 76, 0 });
    edits.push_back(edit_contrasts);
    hint_labels.push_back(add_label(p1, L"Usam o resíduo da última ANOVA (rode a ANOVA primeiro). Contrastes: 'T1 vs T2 T3' (nomes ou números "
                  L"dos tratamentos; use vírgula se os nomes tiverem espaço) ou coeficientes 'Nome: 3 -1 -1 -1'.", 16, 130, 960, 36, 3));
    add_label(p1, L"Planejamento - diferença a detectar (% da média):", 16, 178, 330, 20);
    edit_plan_delta = add_edit(p1, 1107, L"10", 350, 175, 50);
    add_label(p1, L"Poder:", 414, 178, 50, 20);
    cb_plan_power = add_combo(p1, 1108, 466, 174, 90, { L"80%", L"90%", L"95%" }, 0);
    add_button(p1, L"Planejar repetições", 1109, 572, 170, 180, 32, false, L'P');

    // -------------------------------------------------------------
    // Tab 2: Regressão e Correlação
    // -------------------------------------------------------------
    HWND p2 = tab_panels[2];
    add_label(p2, L"Modelo de regressão:", 16, 18, 190, 20);
    cb_reg_degree = add_combo(p2, 1201, 210, 14, 360, {
        L"1º Grau - Linear (Y = b0 + b1*X)",
        L"2º Grau - Quadrático (Y = b0 + b1*X + b2*X²)",
        L"3º Grau - Cúbico",
        L"4º Grau - Quártico",
        L"Mitscherlich (resposta a doses)",
        L"Logístico (crescimento em S)",
        L"Gompertz (crescimento assimétrico)",
        L"Linear-platô",
        L"Quadrático-platô",
        L"Comparar todos os modelos (AIC)"
    }, 1);

    btn_run_reg = add_button(p2, L"Ajustar regressão (F5)", 1202, 16, 60, 230, 34, true, L'R');
    btn_run_corr = add_button(p2, L"Correlação de Pearson (r)", 1203, 258, 60, 230, 34, false, L'C');
    hint_labels.push_back(add_label(p2, L"Dados: duas colunas numéricas, X primeiro (ex.: Dose, Tempo) e Y depois (resposta); repetições em linhas separadas. "
                  L"Os modelos não lineares acham os valores iniciais sozinhos. 'Comparar todos' ordena pelo AIC e desenha o melhor.", 16, 130, 960, 36, 3));

    // -------------------------------------------------------------
    // Tab 3: Não-Paramétricos
    // -------------------------------------------------------------
    HWND p3 = tab_panels[3];
    add_label(p3, L"Teste Estatístico:", 16, 18, 140, 20);
    cb_nonparam_type = add_combo(p3, 1301, 160, 14, 350, {
        L"Kruskal-Wallis (k amostras independentes)",
        L"Mann-Whitney / Teste U (2 amostras)",
        L"Friedman (blocos casualizados)",
        L"Bartlett (Homocedasticidade / Variâncias)",
        L"Cochran Q (dados binários 0/1)"
    }, 0);

    add_label(p3, L"Nº de grupos (coluna única):", 530, 18, 180, 20);
    edit_np_groups = add_edit(p3, 1303, L"", 712, 16, 48);

    btn_run_nonparam = add_button(p3, L"Executar teste (F5)", 1302, 16, 60, 230, 34, true, L'N');
    hint_labels.push_back(lbl_np_hint = add_label(p3, L"Grupos: colunas Trat e Valor (formato longo) ou uma coluna por grupo. Friedman e Cochran: "
                                L"colunas Trat, Bloco e Valor, ou uma coluna por tratamento e uma linha por bloco.", 16, 130, 960, 36, 3));

    // -------------------------------------------------------------
    // Tab 4: Descritiva e Normalidade
    // -------------------------------------------------------------
    HWND p4 = tab_panels[4];
    btn_run_descriptive = add_button(p4, L"Estatística descritiva (F5)", 1401, 16, 24, 250, 36, true, L'D');
    btn_run_shapiro     = add_button(p4, L"Shapiro-Wilk (normalidade)", 1402, 278, 24, 250, 36, false, L'S');
    btn_run_ks          = add_button(p4, L"Lilliefors (Kolmogorov-Smirnov)", 1403, 540, 24, 260, 36, false, L'K');
    hint_labels.push_back(add_label(p4, L"Cada coluna numérica é analisada separadamente (colunas Trat, Bloco e Rep são ignoradas). "
                  L"Para validar uma ANOVA, use o teste de normalidade dos resíduos, que já sai no relatório da ANOVA.", 16, 130, 960, 36, 3));

    // -------------------------------------------------------------
    // Tab 5: Multivariada (PCA e AHP)
    // -------------------------------------------------------------
    HWND p5 = tab_panels[5];
    add_label(p5, L"Matriz Base (PCA):", 16, 18, 140, 20);
    cb_pca_type = add_combo(p5, 1501, 160, 14, 250, {
        L"Matriz de Correlação",
        L"Matriz de Covariância"
    }, 0);

    btn_run_pca = add_button(p5, L"Executar PCA (F5)", 1502, 16, 60, 230, 34, true, L'P');
    btn_run_ahp = add_button(p5, L"Exemplo de AHP (Saaty)", 1503, 258, 60, 230, 34, false, L'H');
    btn_run_corr_matrix = add_button(p5, L"Matriz de correlação", 1504, 500, 60, 230, 34, false, L'M');
    add_label(p5, L"Correlação:", 16, 112, 140, 20);
    cb_corr_method = add_combo(p5, 1505, 160, 108, 250, {
        L"Pearson (linear)",
        L"Spearman (postos)"
    }, 0);
    add_label(p5, L"Ajuste dos p-valores:", 430, 112, 150, 20);
    cb_corr_adjust = add_combo(p5, 1506, 580, 108, 250, {
        L"Nenhum",
        L"Holm (recomendado)",
        L"Bonferroni",
        L"Benjamini-Hochberg (FDR)"
    }, 0);
    hint_labels.push_back(add_label(p5, L"Uma variável por coluna e uma observação por linha (cabeçalho com os nomes). A PCA exclui linhas com valores "
                  L"ausentes; a matriz de correlação usa, em cada par, as linhas completas daquele par.", 16, 150, 960, 36, 3));

    // -------------------------------------------------------------
    // -------------------------------------------------------------
    // Tab 6: Banco de Dados & Motor Rio
    // -------------------------------------------------------------
    HWND p6 = tab_panels[6];
    btn_open_data       = add_button(p6, L"Adicionar banco de dados", 1601, 16, 8, 205, 32, true, L'I');
    btn_import_url      = add_button(p6, L"Importar URL...",          1610, 227, 8, 135, 32, false, L'U');
    btn_paste_data      = add_button(p6, L"Colar da planilha",        1603, 368, 8, 130, 32, false, L'P');
    btn_save_data       = add_button(p6, L"Salvar / Exportar...",     1602, 504, 8, 145, 32, false, L'S');
    btn_rio_convert     = add_button(p6, L"Converter (Rio)...",       1611, 655, 8, 140, 32, false, L'C');
    btn_rio_info        = add_button(p6, L"Info do Arquivo",          1612, 801, 8, 125, 32, false, L'F');

    add_label(p6, L"Transformação:", 16, 48, 100, 20);
    cb_transform_type = add_combo(p6, 1604, 120, 44, 210, {
        L"Raiz Quadrada: sqrt(x)",
        L"Raiz c/ Constante: sqrt(x + 0.5)",
        L"Logaritmo: log10(x)",
        L"Log c/ Constante: log10(x + 1)",
        L"Arco Seno da Raiz de % (arcsin)",
        L"Inversa: 1 / x",
        L"Quadrado: x^2",
        L"Inversa da Raiz: 1 / sqrt(x)"
    }, 0);

    btn_apply_transform = add_button(p6, L"Aplicar", 1605, 338, 44, 80, 28, false, L'A');
    btn_sync_dashboard  = add_button(p6, L"Verificar dados", 1613, 426, 44, 160, 28, false, L'D');
    lbl_rio_status      = add_label(p6, L"", 596, 48, 385, 20, 3);

    lbl_data_summary = add_label(p6, L"", 16, 80, 960, 20, 3);

    edit_data_input = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_HSCROLL,
        S(16), S(104), S(965), S(45), p6, (HMENU)1606, hInst, NULL);
    SendMessageW(edit_data_input, WM_SETFONT, (WPARAM)hFontMono, TRUE);
    SendMessageW(edit_data_input, EM_SETLIMITTEXT, 0, 0);       // no 32 KB limit for large tables
    // Tab stops of 12 average characters, so pasted columns line up
    int tabstop = 48;
    SendMessageW(edit_data_input, EM_SETTABSTOPS, 1, (LPARAM)&tabstop);

    // -------------------------------------------------------------
    // Tab 7: Gráficos Visuais
    // -------------------------------------------------------------
    HWND p7 = tab_panels[7];
    add_label(p7, L"Tipo de Gráfico:", 16, 18, 120, 20);
    cb_chart_type = add_combo(p7, 1701, 140, 14, 300, {
        L"Barras de Médias com Letras Estatísticas",
        L"Curva de Regressão e Dispersão",
        L"Scree Plot de Autovalores (PCA)",
        L"Resíduos x Ajustados (diagnóstico da ANOVA)",
        L"QQ-plot dos resíduos (diagnóstico da ANOVA)",
        L"Perfis no tempo (medidas repetidas)",
        L"Mapa de calor das correlações"
    }, 0);

    lbl_chart_info = add_label(p7, L"Aguardando cálculo da análise...", 460, 18, 500, 20, 3);

    btn_export_chart = add_button(p7, L"Salvar Como...", 1703, 16, 68, 150, 36, true, L'S');
    btn_export_png   = add_button(p7, L"PNG 300 DPI",   1704, 176, 68, 125, 36, false, L'P');
    btn_export_jpeg  = add_button(p7, L"JPEG 95%",      1705, 311, 68, 115, 36, false, L'J');
    btn_export_svg   = add_button(p7, L"SVG (Vetor)",   1706, 436, 68, 130, 36, false, L'V');
    btn_export_pdf   = add_button(p7, L"PDF",           1707, 576, 68, 90, 36, false, L'D');
    btn_copy_chart   = add_button(p7, L"Copiar Imagem", 1708, 676, 68, 135, 36, false, L'C');

    // Bar chart options (publication)
    add_label(p7, L"Barra de erro:", 16, 118, 95, 20);
    cb_bar_error = add_combo(p7, 1711, 112, 114, 175, { L"Erro padrão (EP)", L"Desvio padrão (DP)", L"IC 95% da média", L"Sem barra" }, 0);
    add_label(p7, L"Ordem:", 300, 118, 50, 20);
    cb_bar_order = add_combo(p7, 1712, 352, 114, 130, { L"Original", L"Decrescente", L"Crescente" }, 0);
    add_label(p7, L"Cores:", 496, 118, 45, 20);
    cb_bar_palette = add_combo(p7, 1713, 544, 114, 150, { L"Azul", L"Escala de cinza", L"Branco e preto" }, 0);
    add_label(p7, L"Rótulos:", 708, 118, 58, 20);
    cb_bar_labels = add_combo(p7, 1714, 768, 114, 170, { L"Letras do teste", L"Médias e letras", L"Só as médias", L"Nenhum" }, 0);
    add_label(p7, L"Eixo Y:", 16, 152, 95, 20);
    edit_bar_ylabel = add_edit(p7, 1715, L"Média", 112, 148, 370);
    add_label(p7, L"Título:", 496, 152, 45, 20);
    edit_bar_title = add_edit(p7, 1716, L"Médias dos tratamentos", 544, 148, 394);

    // -------------------------------------------------------------
    // Tab 8: Croqui e Sorteio
    // -------------------------------------------------------------
    HWND p8 = tab_panels[8];
    add_label(p8, L"Delineamento:", 16, 14, 110, 20);
    cb_layout_design = add_combo(p8, 1901, 130, 10, 310, {
        L"DIC - Inteiramente Casualizado",
        L"DBC - Blocos ao Acaso",
        L"DQL - Quadrado Latino",
        L"Fatorial A x B (DIC)",
        L"Fatorial A x B (Blocos)",
        L"Parcelas Subdivididas (Blocos)"
    }, 1);
    add_label(p8, L"Semente:", 460, 14, 70, 20);
    edit_layout_seed = add_edit(p8, 1906, L"", 532, 12, 96);
    add_label(p8, L"Colunas do croqui (DIC):", 646, 14, 170, 20);
    edit_layout_cols = add_edit(p8, 1907, L"", 820, 12, 48);
    lbl_layout_a = add_label(p8, L"Tratamentos:", 16, 50, 112, 20);
    edit_layout_a = add_edit(p8, 1902, L"Cultivar: BRS 1; BRS 2; IAC 3; IPR 4; Local", 130, 48, 310);
    lbl_layout_reps = add_label(p8, L"Blocos:", 460, 50, 96, 20);
    edit_layout_reps = add_edit(p8, 1904, L"4", 560, 48, 48);
    lbl_layout_b = add_label(p8, L"Fator B:", 16, 86, 112, 20);
    edit_layout_b = add_edit(p8, 1903, L"Dose: 0; 50; 100", 130, 84, 310);
    btn_layout_run  = add_button(p8, L"Sortear croqui (F5)", 1908, 16, 118, 190, 32, true, L'S');
    btn_layout_new  = add_button(p8, L"Novo sorteio", 1909, 216, 118, 140, 32, false, L'N');
    btn_layout_send = add_button(p8, L"Enviar caderno para Dados", 1910, 366, 118, 230, 32, false, L'E');
    hint_labels.push_back(lbl_layout_hint = add_label(p8, L"", 16, 156, 960, 20, 3));

    // -------------------------------------------------------------
    // Tab 9: Manual (indice, busca, texto e exemplo)
    // -------------------------------------------------------------
    create_manual(tab_panels[9]);

    // -------------------------------------------------------------
    // Report Viewer Controls (Toolbar + Rich Monospace Edit)
    // -------------------------------------------------------------
    btn_copy_report        = add_button(hwndMain, L"Copiar Relatório", 2001, 0, 0, 140, 28, false, L'C');
    btn_save_report_txt    = add_button(hwndMain, L"Salvar TXT...",    2002, 0, 0, 120, 28, false, L'S');
    btn_export_report_html = add_button(hwndMain, L"Exportar HTML...", 2003, 0, 0, 135, 28, false, L'H');
    btn_export_report_docx = add_button(hwndMain, L"Exportar Word...", 2005, 0, 0, 135, 28, false, L'W');
    btn_clear_report       = add_button(hwndMain, L"Limpar",           2004, 0, 0, 80, 28, false, L'L');

    hwndReportEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_LEFT | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL,
        0, 0, 100, 100, hwndMain, (HMENU)2000, hInst, NULL);
    SendMessageW(hwndReportEdit, WM_SETFONT, (WPARAM)hFontMono, TRUE);
    SendMessageW(hwndReportEdit, EM_SETLIMITTEXT, 0, 0);        // long reports are not truncated at 32 KB

    // Chart preview panel (shown on Tab 7)
    hwndChartPanel = CreateWindowExW(WS_EX_CLIENTEDGE, L"DataVanceChartPanel", L"",
        WS_CHILD, 0, 0, 100, 100, hwndMain, (HMENU)1702, hInst, NULL);

    append_report(
        "COMO COMECAR\n"
        "1. Dados: cole a tabela do seu experimento (Ctrl+V) ou abra um arquivo (CSV, Excel via R, TXT...).\n"
        "   Ja ha um exemplo de DIC carregado, no formato Trat / Valor.\n"
        "2. Escolha a analise no menu a esquerda (ex.: Delineamentos e ANOVA) e o delineamento.\n"
        "3. Clique em Executar (ou tecle F5). O relatorio mostra a leitura dos dados, a ANOVA com p-valores,\n"
        "   os pressupostos (normalidade dos residuos e homogeneidade) e a comparacao de medias.\n"
        "4. Copie o relatorio para o Word ou salve o grafico em PNG 300 DPI / SVG / PDF.\n\n"
        "Duvidas sobre o formato dos dados: tecle F1 ou abra a secao Manual e ajuda.\n", true);
    update_design_labels();
    update_layout_labels();
    update_data_summary();
}

int MainWindow::card1_height(int client_h) const {
    if (current_tab == 6) {
        // Data tab: the editor gets about half of the window
        int avail = client_h - S(74) - S(26);
        int h = avail / 2;
        if (h < S(260)) h = S(260);
        return h;
    }
    if (current_tab == 9) return std::max(S(300), client_h - S(74) - S(26) - S(12));   // help fills the window
    if (current_tab == 7) return S(196);
    if (current_tab == 1) return S(222);
    if (current_tab == 5) return S(206);
    return S(186);
}

void MainWindow::run_current_tab() {
    switch (current_tab) {
        case 0: on_run_anova(); break;
        case 1: on_run_mean_test(); break;
        case 2: on_run_regression(); break;
        case 3: on_run_nonparametric(); break;
        case 4: on_run_descriptive_normality(0); break;
        case 5: on_run_multivariate(); break;
        case 6: on_sync_to_dashboard(); break;
        case 8: on_generate_layout(false); break;
        default: break;
    }
}

void MainWindow::update_design_labels() {
    if (!cb_design_type) return;
    int d = (int)SendMessageW(cb_design_type, CB_GETCURSEL, 0, 0);
    const wchar_t* f1 = L"Tratamentos:";
    const wchar_t* f2 = L"Repetições:";
    const wchar_t* f3 = L"Blocos:";
    bool e1 = true, e2 = true, e3 = true;
    const wchar_t* hint = L"";
    switch (d) {
        case 0:
            e3 = false;
            hint = L"Dados: colunas Trat e Valor (aceita repetições desiguais e NA) ou uma coluna por tratamento. "
                   L"Se Trat (ou Dose) tiver números (0, 50, 100...), sai também a regressão nos tratamentos.";
            break;
        case 1:
            e2 = false;
            hint = L"Dados: colunas Trat, Bloco e Valor, ou uma coluna por tratamento com uma linha por bloco. "
                   L"Parcela perdida: valor NA (é estimada). Trat (ou Dose) com números gera também a regressão nos tratamentos.";
            break;
        case 2:
            e2 = false; e3 = false;
            hint = L"Dados: colunas Linha, Coluna, Trat e Valor, conforme o sorteio do seu quadrado latino. "
                   L"Sem a coluna Trat, o DataVance assume o quadrado cíclico padrão e avisa no relatório.";
            break;
        case 3:
            f1 = L"Níveis de A:"; f2 = L"Repetições:"; f3 = L"Níveis de B:";
            hint = L"Dados: colunas A, B, Rep e Valor. Compara as médias de A e de B e desdobra a interação quando significativa; "
                   L"fator com níveis numéricos (doses) recebe regressão, dentro de cada nível do outro fator se houver interação.";
            break;
        case 4:
            f1 = L"Níveis de A:"; f2 = L"Blocos:"; f3 = L"Níveis de B:";
            hint = L"Dados: colunas A, B, Bloco e Valor (cada combinação A x B uma vez por bloco). O relatório compara as médias "
                   L"de A e de B e faz o desdobramento quando a interação é significativa.";
            break;
        case 6:
        case 7:
            e1 = false; e2 = false; e3 = false;
            hint = d == 6
                ? L"Dados: colunas A, B, C, Rep e Valor (formato longo, balanceado). Desdobra a interação tripla, ou as duplas "
                  L"significativas; fator com níveis numéricos (doses) recebe regressão."
                : L"Dados: colunas A, B, C, Bloco e Valor (cada combinação uma vez por bloco). Desdobra a interação tripla, ou as "
                  L"duplas significativas; fator com níveis numéricos (doses) recebe regressão.";
            break;
        case 14:
        case 15:
            e1 = false; e2 = false; e3 = false;
            hint = d == 15
                ? L"Dados: Trat, Bloco, Covariável e Resposta (a covariável é a 1ª coluna numérica, ou a chamada Cov/Estande/Inicial). "
                  L"Sai a ANOVA ajustada, o paralelismo das retas e as médias ajustadas com Tukey."
                : L"Dados: Trat, Covariável e Resposta (a covariável é a 1ª coluna numérica, ou a chamada Cov/Estande/Inicial). "
                  L"Sai a ANOVA ajustada, o paralelismo das retas e as médias ajustadas com Tukey.";
            break;
        case 12:
        case 13:
            e1 = false; e2 = false; e3 = false;
            hint = d == 13
                ? L"Dados: Local (ou Ano, Safra), Trat, Bloco e Valor; mesmos tratamentos e blocos em todos os locais. "
                  L"Sai cada local, a homogeneidade dos resíduos e o quadro conjunto com Locais x Tratamentos."
                : L"Dados: Local (ou Ano, Safra), Trat e Valor; mesmos tratamentos e repetições em todos os locais. "
                  L"Sai cada local, a homogeneidade dos resíduos e o quadro conjunto com Locais x Tratamentos.";
            break;
        case 10:
        case 11:
            e1 = false; e2 = false; e3 = false;
            hint = d == 11
                ? L"Dados: Trat, Tempo (ou Dias, Epoca), Bloco e Valor; cada parcela medida em todos os tempos. "
                  L"Sai o teste de esfericidade (Mauchly) com as correcoes de Greenhouse-Geisser e Huynh-Feldt."
                : L"Dados: Trat, Tempo (ou Dias, Epoca), Rep e Valor; cada parcela medida em todos os tempos. "
                  L"Sai o teste de esfericidade (Mauchly) com as correcoes de Greenhouse-Geisser e Huynh-Feldt.";
            break;
        case 8:
        case 9:
            e1 = false; e2 = false; e3 = false;
            hint = d == 9
                ? L"Dados: colunas A, B, Bloco e Valor; nas linhas da testemunha escreva 'Testemunha' (ou Adicional/Controle) em A. "
                  L"Sai o contraste fatorial vs adicional e o Dunnett contra ela."
                : L"Dados: colunas A, B, Rep e Valor; nas linhas da testemunha escreva 'Testemunha' (ou Adicional/Controle) em A. "
                  L"Sai o contraste fatorial vs adicional e o Dunnett contra ela.";
            break;
        default:
            f1 = L"Parcelas (A):"; f2 = L"Blocos:"; f3 = L"Subparcelas (B):";
            hint = L"Dados: colunas Parcela, Subparcela, Bloco e Valor. As médias de A são testadas com o Erro A e as de B "
                   L"com o Erro B.";
            break;
    }
    SetWindowTextW(lbl_anova_f1, f1);
    SetWindowTextW(lbl_anova_f2, f2);
    SetWindowTextW(lbl_anova_f3, f3);
    EnableWindow(edit_anova_trats, e1);
    EnableWindow(edit_anova_reps, e2);
    EnableWindow(edit_anova_blocks, e3);
    if (lbl_anova_hint) SetWindowTextW(lbl_anova_hint, hint);
}

// =============================================================
// Manual e ajuda
// =============================================================

void MainWindow::create_manual(HWND panel) {
    edit_manual_search = add_edit(panel, 1802, L"", 14, 12, 260);
    SendMessageW(edit_manual_search, EM_SETCUEBANNER, TRUE, (LPARAM)L"Buscar no manual (ex.: Tukey)");

    list_manual = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
        S(14), S(46), S(260), S(200), panel, (HMENU)1803, hInst, NULL);
    SendMessageW(list_manual, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    SendMessageW(list_manual, LB_SETITEMHEIGHT, 0, S(26));

    btn_manual_example = add_button(panel, L"Abrir este exemplo", 1804, 290, 10, 180, 30, true, L'E');
    lbl_manual_action = add_label(panel, L"", 482, 16, 400, 20, 3);

    // The rich edit gives headings, bold and aligned tables; without it the text is shown plain
    manual_rich = LoadLibraryW(L"Msftedit.dll") != NULL;
    edit_help_text = CreateWindowExW(WS_EX_CLIENTEDGE, manual_rich ? L"RICHEDIT50W" : L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
        S(290), S(46), S(600), S(200), panel, (HMENU)1801, hInst, NULL);
    if (manual_rich) {
        SendMessageW(edit_help_text, EM_SETBKGNDCOLOR, 0, th.field);
        SendMessageW(edit_help_text, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(S(16), S(12)));
    } else {
        SendMessageW(edit_help_text, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    }
    fill_manual_list(L"");
    show_manual_topic(0);
}

// Topics that match the search, under their group headings (item data -1)
void MainWindow::fill_manual_list(const std::wstring& query) {
    int best = -1;
    std::vector<int> found = manual::search(query, &best);
    const auto& T = manual::topics();
    SendMessageW(list_manual, WM_SETREDRAW, FALSE, 0);
    SendMessageW(list_manual, LB_RESETCONTENT, 0, 0);
    std::string group;
    auto add = [&](const std::string& text, int data) {
        int pos = (int)SendMessageW(list_manual, LB_ADDSTRING, 0, (LPARAM)manual::widen(text).c_str());
        SendMessageW(list_manual, LB_SETITEMDATA, pos, data);
    };
    for (int i : found) {
        if (group != T[i].group) { group = T[i].group; add(group, -1); }
        add(T[i].title, i);
    }
    if (found.empty()) add("Nenhum t\xC3\xB3pico encontrado", -1);
    SendMessageW(list_manual, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list_manual, NULL, TRUE);
    manual_query = query;
    if (!manual::search_words(query).empty() && best >= 0) show_manual_topic(best);
    else if (!found.empty() && manual_topic >= 0) show_manual_topic(manual_topic);
}

void MainWindow::show_manual_topic(int index) {
    const auto& T = manual::topics();
    if (index < 0 || index >= (int)T.size()) return;
    const manual::Topic& t = T[index];
    manual_topic = index;

    int n = (int)SendMessageW(list_manual, LB_GETCOUNT, 0, 0);
    for (int i = 0; i < n; ++i) {
        if ((int)SendMessageW(list_manual, LB_GETITEMDATA, i, 0) == index) {
            SendMessageW(list_manual, LB_SETCURSEL, i, 0);
            manual_list_pos = i;
            break;
        }
    }

    if (manual_rich) {
        auto set = [](int* v, COLORREF c) { v[0] = GetRValue(c); v[1] = GetGValue(c); v[2] = GetBValue(c); };
        manual::RtfColors c;
        set(c.text, th.text); set(c.muted, th.text2); set(c.accent, th.accent);
        std::string rtf = manual::to_rtf(t, c);
        SendMessageW(edit_help_text, WM_SETREDRAW, FALSE, 0);
        SETTEXTEX st = { ST_DEFAULT, CP_ACP };
        SendMessageW(edit_help_text, EM_SETTEXTEX, (WPARAM)&st, (LPARAM)rtf.c_str());
        CHARRANGE top = { 0, 0 };
        SendMessageW(edit_help_text, EM_EXSETSEL, 0, (LPARAM)&top);
        POINT origin = { 0, 0 };
        SendMessageW(edit_help_text, EM_SETSCROLLPOS, 0, (LPARAM)&origin);
        highlight_manual_words();
        SendMessageW(edit_help_text, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(edit_help_text, NULL, TRUE);
    } else {
        std::wstring body = manual::widen(std::string(t.title) + "\n\n" + t.body), crlf;
        for (wchar_t ch : body) { if (ch == L'\n') crlf += L'\r'; crlf += ch; }
        SetWindowTextW(edit_help_text, crlf.c_str());
    }

    const wchar_t* label = L"";
    const wchar_t* hint = L"";
    switch (t.action) {
        case manual::Action::Design: label = L"Abrir este exemplo"; hint = L"Carrega a tabela em Dados e abre a ANOVA já configurada."; break;
        case manual::Action::Data: label = L"Abrir este exemplo"; hint = L"Carrega a tabela em Dados e abre a análise já configurada."; break;
        case manual::Action::AfterAnova: label = L"Abrir este exemplo"; hint = L"Carrega um DBC, roda a ANOVA e abre a seção deste tópico."; break;
        case manual::Action::Go: label = L"Ir para esta seção"; hint = L"Abre a seção do programa, sem mudar os dados."; break;
        case manual::Action::None: hint = L"Tópico de consulta, sem exemplo."; break;
    }
    if (t.action != manual::Action::None) SetWindowTextW(btn_manual_example, label);
    ShowWindow(btn_manual_example, t.action == manual::Action::None ? SW_HIDE : SW_SHOW);
    SetWindowTextW(lbl_manual_action, hint);
    InvalidateRect(btn_manual_example, NULL, TRUE);
    InvalidateRect(lbl_manual_action, NULL, TRUE);
}

// Marks the searched words in the open topic and scrolls to the first one
void MainWindow::highlight_manual_words() {
    auto words = manual::search_words(manual_query);
    if (words.empty()) return;
    GETTEXTLENGTHEX gl = { GTL_DEFAULT | GTL_NUMCHARS, 1200 };
    int len = (int)SendMessageW(edit_help_text, EM_GETTEXTLENGTHEX, (WPARAM)&gl, 0);
    if (len <= 0) return;
    std::wstring text(len + 1, L'\0');
    GETTEXTEX gt = {};
    gt.cb = (DWORD)(text.size() * sizeof(wchar_t));
    gt.flags = GT_DEFAULT;
    gt.codepage = 1200;
    len = (int)SendMessageW(edit_help_text, EM_GETTEXTEX, (WPARAM)&gt, (LPARAM)&text[0]);
    text.resize(len);
    text = manual::fold(text);

    CHARFORMAT2W cf = {};
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_BACKCOLOR;
    cf.crBackColor = th.dark ? RGB(110, 90, 20) : RGB(255, 232, 140);
    size_t first = std::wstring::npos;
    for (const auto& w : words) {
        if (w.size() < 2) continue;
        for (size_t p = text.find(w); p != std::wstring::npos; p = text.find(w, p + w.size())) {
            CHARRANGE r = { (LONG)p, (LONG)(p + w.size()) };
            SendMessageW(edit_help_text, EM_EXSETSEL, 0, (LPARAM)&r);
            SendMessageW(edit_help_text, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
            first = std::min(first, p);
        }
    }
    CHARRANGE top = { 0, 0 };
    SendMessageW(edit_help_text, EM_EXSETSEL, 0, (LPARAM)&top);
    if (first == std::wstring::npos) return;
    int line = (int)SendMessageW(edit_help_text, EM_EXLINEFROMCHAR, 0, (LPARAM)first);
    int now = (int)SendMessageW(edit_help_text, EM_GETFIRSTVISIBLELINE, 0, 0);
    int target = line > 8 ? line - 3 : 0;                      // near the top: keep the title in view
    SendMessageW(edit_help_text, EM_LINESCROLL, 0, target - now);
}

void MainWindow::on_manual_select() {
    int pos = (int)SendMessageW(list_manual, LB_GETCURSEL, 0, 0);
    int n = (int)SendMessageW(list_manual, LB_GETCOUNT, 0, 0);
    if (pos < 0) return;
    // Headings are skipped, in the direction the user was moving
    int step = pos < manual_list_pos && pos > 0 ? -1 : 1;
    while (pos >= 0 && pos < n && (int)SendMessageW(list_manual, LB_GETITEMDATA, pos, 0) < 0) pos += step;
    if (pos < 0 || pos >= n) return;
    show_manual_topic((int)SendMessageW(list_manual, LB_GETITEMDATA, pos, 0));
}

// F1: topic of the open screen
void MainWindow::open_manual_for_screen() {
    if (current_tab == 9) return;
    HWND f = GetFocus();
    int option = -1, topic = -1;
    if (current_tab == 0) option = (int)SendMessageW(cb_design_type, CB_GETCURSEL, 0, 0);
    if (current_tab == 1 && f == edit_contrasts) topic = manual::find_topic("contrastes");
    if (current_tab == 1 && (f == edit_plan_delta || f == cb_plan_power)) topic = manual::find_topic("planejar");
    if (current_tab == 2) option = (int)SendMessageW(cb_reg_degree, CB_GETCURSEL, 0, 0);
    if (current_tab == 5 && (f == cb_corr_method || f == cb_corr_adjust || f == btn_run_corr_matrix)) topic = manual::find_topic("correlacao");
    if (current_tab == 6 && (f == cb_transform_type || f == btn_apply_transform)) topic = manual::find_topic("transformar");
    if (topic < 0) topic = manual::topic_for_screen(current_tab, option);
    if (GetWindowTextLengthW(edit_manual_search) > 0) SetWindowTextW(edit_manual_search, L"");   // back to the full index
    switch_tab(9);
    show_manual_topic(topic);
    SetFocus(list_manual);
}

void MainWindow::on_manual_example() {
    const auto& T = manual::topics();
    if (manual_topic < 0 || manual_topic >= (int)T.size()) return;
    const manual::Topic& t = T[manual_topic];
    if (t.action == manual::Action::None) return;
    if (t.action == manual::Action::Go) { switch_tab(t.tab); return; }

    // The example replaces the table in the editor: ask first when it is the user's own data
    wchar_t head[16] = {};
    GetWindowTextW(edit_data_input, head, 16);
    bool ours = wcsncmp(head, L"# DEMO", 6) == 0 || wcsncmp(head, L"# EXEMPLO", 9) == 0;
    bool edited = SendMessageW(edit_data_input, EM_GETMODIFY, 0, 0) != 0;
    if (head[0] && (!ours || edited) &&
        MessageBoxW(hwndMain, L"O exemplo vai substituir a tabela que está na seção Dados.\n\n"
                              L"Se ela ainda não foi salva, clique em Não e use Salvar / Exportar antes.\n\nAbrir o exemplo?",
                    L"DataVance - Manual", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;

    if (t.action == manual::Action::Data) {
        std::wstring text;
        for (wchar_t ch : manual::widen(t.example)) { if (ch == L'\n') text += L'\r'; text += ch; }
        SetWindowTextW(edit_data_input, text.c_str());
        active_rio_dataset = data::rio::RioDataset();
        active_dataset = data::DataMatrix();
        update_rio_status_ui();
        update_data_summary();
    } else {
        on_load_demo(demo_index_for_design(t.action == manual::Action::AfterAnova ? 1 : t.option));
    }

    int design = t.action == manual::Action::AfterAnova ? 1 : (t.action == manual::Action::Design || t.tab == 0) ? t.option : -1;
    if (design >= 0) {
        SendMessageW(cb_design_type, CB_SETCURSEL, design, 0);
        update_design_labels();
    }
    int tab = t.action == manual::Action::Design ? 0 : t.tab;
    if (t.action == manual::Action::AfterAnova) on_run_anova();
    if (t.option >= 0) {
        if (tab == 1) SendMessageW(cb_mean_test_type, CB_SETCURSEL, t.option, 0);
        if (tab == 2) SendMessageW(cb_reg_degree, CB_SETCURSEL, t.option, 0);
        if (tab == 3) SendMessageW(cb_nonparam_type, CB_SETCURSEL, t.option, 0);
        if (tab == 5) SendMessageW(cb_pca_type, CB_SETCURSEL, t.option, 0);
    }
    if (std::string(t.id) == "correlacao") SendMessageW(cb_corr_adjust, CB_SETCURSEL, 1, 0);
    switch_tab(tab);
    std::wstring title = manual::widen(t.title);
    if (t.action == manual::Action::AfterAnova) set_status(L"Exemplo do manual: " + title + L". ANOVA do DBC já executada.");
    else if (std::string(t.id) == "correlacao") set_status(L"Exemplo do manual: " + title + L". Clique em 'Matriz de correlação'.");
    else set_status(L"Exemplo do manual: " + title + L". Pressione F5 para executar.");
}

void MainWindow::resize_controls(int width, int height) {
    if (!hwndReportEdit || width <= 0 || height <= 0) return;

    int sidebar_w = S(240);
    int pad_x = S(24);
    int pad_y = S(18);

    int content_x = sidebar_w + pad_x;
    int content_w = width - content_x - pad_x;
    if (content_w < S(400)) content_w = S(400);

    int card1_y = S(74);
    int card1_h = card1_height(height);

    // Position each tab panel inside the top parameter card
    for (int i = 0; i < 10; ++i) {
        if (tab_panels[i]) {
            SetWindowPos(tab_panels[i], NULL,
                         content_x + S(10), card1_y + S(10),
                         content_w - S(20), card1_h - S(16),
                         SWP_NOZORDER);
        }
    }

    if (edit_data_input) {
        SetWindowPos(edit_data_input, NULL, S(16), S(104), content_w - S(40), card1_h - S(16) - S(112), SWP_NOZORDER);
    }
    for (HWND hl : hint_labels) {
        SetWindowPos(hl, NULL, 0, 0, content_w - S(40), S(38), SWP_NOZORDER | SWP_NOMOVE);
    }
    if (lbl_data_summary) {
        SetWindowPos(lbl_data_summary, NULL, S(16), S(80), content_w - S(40), S(20), SWP_NOZORDER);
    }
    if (lbl_rio_status) {
        SetWindowPos(lbl_rio_status, NULL, S(596), S(48), content_w - S(616), S(20), SWP_NOZORDER);
    }
    if (edit_help_text) {
        int panel_w = content_w - S(20), panel_h = card1_h - S(16);
        int text_x = S(290), body_h = panel_h - S(46) - S(10);
        SetWindowPos(list_manual, NULL, S(14), S(46), S(260), body_h, SWP_NOZORDER);
        SetWindowPos(edit_help_text, NULL, text_x, S(46), panel_w - text_x - S(14), body_h, SWP_NOZORDER);
        SetWindowPos(lbl_manual_action, NULL, S(482), S(16), panel_w - S(482) - S(14), S(20), SWP_NOZORDER);
    }

    // Lower Section: Report Header + Toolbar + Report/Chart Card
    int card2_header_y = card1_y + card1_h + S(16);
    int tb_btn_h = S(28);

    // Toolbar buttons aligned to the right edge of content
    int tb_x = content_x + content_w;
    int w_clear = S(75);
    int w_html  = S(135);
    int w_txt   = S(110);
    int w_copy  = S(135);
    int gap = S(6);

    tb_x -= w_clear; SetWindowPos(btn_clear_report, NULL, tb_x, card2_header_y, w_clear, tb_btn_h, SWP_NOZORDER);
    tb_x -= (w_html + gap); SetWindowPos(btn_export_report_html, NULL, tb_x, card2_header_y, w_html, tb_btn_h, SWP_NOZORDER);
    tb_x -= (w_html + gap); SetWindowPos(btn_export_report_docx, NULL, tb_x, card2_header_y, w_html, tb_btn_h, SWP_NOZORDER);
    tb_x -= (w_txt + gap);  SetWindowPos(btn_save_report_txt, NULL, tb_x, card2_header_y, w_txt, tb_btn_h, SWP_NOZORDER);
    tb_x -= (w_copy + gap); SetWindowPos(btn_copy_report, NULL, tb_x, card2_header_y, w_copy, tb_btn_h, SWP_NOZORDER);

    int card2_box_y = card2_header_y + S(34);
    int status_h = S(26);
    int card2_h = height - card2_box_y - status_h - S(8);
    if (card2_h < S(100)) card2_h = S(100);

    // Position Report Edit and Chart Panel inside Card 2
    SetWindowPos(hwndReportEdit, NULL,
                 content_x, card2_box_y,
                 content_w, card2_h,
                 SWP_NOZORDER);

    if (hwndChartPanel) {
        SetWindowPos(hwndChartPanel, NULL,
                     content_x, card2_box_y,
                     content_w, card2_h,
                     SWP_NOZORDER);
    }
}

void MainWindow::switch_tab(int tab_index) {
    if (tab_index < 0 || tab_index >= 10) return;
    current_tab = tab_index;

    for (int i = 0; i < 10; ++i) {
        if (tab_panels[i]) {
            ShowWindow(tab_panels[i], (i == tab_index) ? SW_SHOW : SW_HIDE);
        }
    }

    bool is_chart = (tab_index == 7);
    bool is_about = (tab_index == 9);

    ShowWindow(hwndChartPanel, is_chart ? SW_SHOW : SW_HIDE);
    ShowWindow(hwndReportEdit, (is_chart || is_about) ? SW_HIDE : SW_SHOW);

    int tb_show = (is_chart || is_about) ? SW_HIDE : SW_SHOW;
    ShowWindow(btn_copy_report, tb_show);
    ShowWindow(btn_save_report_txt, tb_show);
    ShowWindow(btn_export_report_html, tb_show);
    ShowWindow(btn_export_report_docx, tb_show);
    ShowWindow(btn_clear_report, tb_show);

    if (is_chart) {
        update_chart_info();
        InvalidateRect(hwndChartPanel, NULL, TRUE);
    }

    // The parameter card is taller on the data tab, so re-layout
    RECT rc;
    GetClientRect(hwndMain, &rc);
    resize_controls(rc.right - rc.left, rc.bottom - rc.top);
    if (tab_index == 6) update_data_summary();

    InvalidateRect(hwndMain, NULL, FALSE);
}

void MainWindow::append_report(const std::string& text, bool clear_first) {
    if (clear_first) {
        SetWindowTextW(hwndReportEdit, L"");
    }

    // Convert raw \n to \r\n to prevent standard Win32 edit control from losing newlines
    std::string crlf_text;
    crlf_text.reserve(text.size() + text.size() / 5);
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            crlf_text += "\r\n";
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
        } else if (text[i] == '\n') {
            crlf_text += "\r\n";
        } else {
            crlf_text += text[i];
        }
    }

    std::wstring wtext = string_utils::utf8_to_wide(crlf_text);

    int len = GetWindowTextLengthW(hwndReportEdit);
    SendMessageW(hwndReportEdit, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageW(hwndReportEdit, EM_REPLACESEL, FALSE, (LPARAM)wtext.c_str());
    if (clear_first) {
        // A new report is read from the top
        SendMessageW(hwndReportEdit, EM_SETSEL, 0, 0);
        SendMessageW(hwndReportEdit, EM_SCROLLCARET, 0, 0);
    } else {
        // Appended results: scroll to where the new text starts
        SendMessageW(hwndReportEdit, EM_SETSEL, (WPARAM)len, (LPARAM)len);
        SendMessageW(hwndReportEdit, EM_SCROLLCARET, 0, 0);
    }
}

void MainWindow::paint_main(HDC hdc, const RECT& client) {
    int w = client.right - client.left;
    int h = client.bottom - client.top;

    // Double buffering
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBM = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBM = (HBITMAP)SelectObject(memDC, memBM);

    // Fill entire window background
    FillRect(memDC, &client, brBg);

    int sidebar_w = S(240);
    int pad_x = S(24);

    // ---------------------------------------------------------
    // 1. Draw Sidebar Navigation
    // ---------------------------------------------------------
    // Sidebar right border
    HPEN borderPen = CreatePen(PS_SOLID, 1, th.card_border);
    HPEN oldPen = (HPEN)SelectObject(memDC, borderPen);
    MoveToEx(memDC, sidebar_w, 0, NULL);
    LineTo(memDC, sidebar_w, h - S(26));

    // Logo & Header
    if (hLogoNav) {
        DrawIconEx(memDC, S(20), S(18), hLogoNav, S(36), S(36), 0, NULL, DI_NORMAL);
    }
    SelectObject(memDC, hFontTitle);
    SetBkMode(memDC, TRANSPARENT);
    SetTextColor(memDC, th.text);
    TextOutW(memDC, S(66), S(16), L"DataVance", 9);

    SelectObject(memDC, hFontCaption);
    SetTextColor(memDC, th.text2);
    TextOutW(memDC, S(68), S(45), L"Estatística Experimental", 24);

    // Separator line below header
    MoveToEx(memDC, S(16), S(74), NULL);
    LineTo(memDC, sidebar_w - S(16), S(74));

    // 9 Navigation Items
    for (int i = 0; i < 10; ++i) {
        RECT r = nav_item_rect(i);
        bool is_selected = (i == current_tab);
        bool is_hovered = (i == nav_hover);

        if (is_selected) {
            HBRUSH selBr = CreateSolidBrush(th.nav_selected);
            HPEN selPen = CreatePen(PS_SOLID, 1, th.card_border);
            HBRUSH prevBr = (HBRUSH)SelectObject(memDC, selBr);
            HPEN prevPen = (HPEN)SelectObject(memDC, selPen);
            RoundRect(memDC, r.left, r.top, r.right, r.bottom, S(8), S(8));
            SelectObject(memDC, prevBr);
            SelectObject(memDC, prevPen);
            DeleteObject(selBr);
            DeleteObject(selPen);

            // Left vertical indicator pill
            HBRUSH pillBr = CreateSolidBrush(th.accent);
            HPEN pillPen = CreatePen(PS_SOLID, 1, th.accent);
            prevBr = (HBRUSH)SelectObject(memDC, pillBr);
            prevPen = (HPEN)SelectObject(memDC, pillPen);
            int pill_top = r.top + S(8);
            int pill_bot = r.bottom - S(8);
            RoundRect(memDC, r.left + S(3), pill_top, r.left + S(6), pill_bot, S(3), S(3));
            SelectObject(memDC, prevBr);
            SelectObject(memDC, prevPen);
            DeleteObject(pillBr);
            DeleteObject(pillPen);

            SelectObject(memDC, hFontUIStrong);
            SetTextColor(memDC, th.text);
        } else if (is_hovered) {
            HBRUSH hovBr = CreateSolidBrush(th.nav_hover);
            HPEN hovPen = CreatePen(PS_SOLID, 1, th.nav_hover);
            HBRUSH prevBr = (HBRUSH)SelectObject(memDC, hovBr);
            HPEN prevPen = (HPEN)SelectObject(memDC, hovPen);
            RoundRect(memDC, r.left, r.top, r.right, r.bottom, S(8), S(8));
            SelectObject(memDC, prevBr);
            SelectObject(memDC, prevPen);
            DeleteObject(hovBr);
            DeleteObject(hovPen);

            SelectObject(memDC, hFontUI);
            SetTextColor(memDC, th.text);
        } else {
            SelectObject(memDC, hFontUI);
            SetTextColor(memDC, th.text2);
        }

        // Icon badge & Title
        TextOutW(memDC, r.left + S(14), r.top + S(12), g_nav_items[i].icon, 3);
        TextOutW(memDC, r.left + S(42), r.top + S(12), g_nav_items[i].title, (int)wcslen(g_nav_items[i].title));
    }

    // ---------------------------------------------------------
    // 2. Draw Main Content Header & Cards
    // ---------------------------------------------------------
    int content_x = sidebar_w + pad_x;
    int content_w = w - content_x - pad_x;
    if (content_w < S(400)) content_w = S(400);

    // Top Page Title & Subtitle
    SelectObject(memDC, hFontTitle);
    SetTextColor(memDC, th.text);
    TextOutW(memDC, content_x, S(16), g_nav_items[current_tab].title, (int)wcslen(g_nav_items[current_tab].title));

    SelectObject(memDC, hFontCaption);
    SetTextColor(memDC, th.text2);
    TextOutW(memDC, content_x, S(46), g_nav_items[current_tab].desc, (int)wcslen(g_nav_items[current_tab].desc));

    // Card 1 (Parameter Card Frame)
    int card1_y = S(74);
    int card1_h = card1_height(h);
    HBRUSH prevBr = (HBRUSH)SelectObject(memDC, brCard);
    SelectObject(memDC, borderPen);
    RoundRect(memDC, content_x, card1_y, content_x + content_w, card1_y + card1_h, S(10), S(10));

    // Section 2 Header: "Relatório de Resultados"
    if (current_tab != 7 && current_tab != 9) {
        int card2_header_y = card1_y + card1_h + S(16);
        SelectObject(memDC, hFontUIStrong);
        SetTextColor(memDC, th.text);
        TextOutW(memDC, content_x, card2_header_y + S(4), L"Relatório da Análise", 20);
    }

    // ---------------------------------------------------------
    // 3. Status Bar at Bottom
    // ---------------------------------------------------------
    int status_y = h - S(26);
    RECT status_rc = { 0, status_y, w, h };
    HBRUSH stBr = CreateSolidBrush(th.bg);
    FillRect(memDC, &status_rc, stBr);
    DeleteObject(stBr);

    // Separator line above status bar
    MoveToEx(memDC, 0, status_y, NULL);
    LineTo(memDC, w, status_y);

    SelectObject(memDC, hFontCaption);
    SetTextColor(memDC, th.text2);
    TextOutW(memDC, S(16), status_y + S(5), status_text.c_str(), (int)status_text.size());

    // Blit to screen
    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);

    // Cleanup GDI objects
    SelectObject(memDC, oldBM);
    SelectObject(memDC, oldPen);
    SelectObject(memDC, prevBr);
    DeleteObject(borderPen);
    DeleteObject(memBM);
    DeleteDC(memDC);
}

LRESULT MainWindow::handle_message(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_SIZE: {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            resize_controls(w, h);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1; // Handled in double-buffered WM_PAINT

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            paint_main(hdc, rc);
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE: {
            int x = LOWORD(lParam);
            int y = HIWORD(lParam);

            if (!tracking_mouse) {
                TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                tracking_mouse = true;
            }

            int hit = nav_hit_test(x, y);
            if (hit != nav_hover) {
                nav_hover = hit;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE: {
            tracking_mouse = false;
            if (nav_hover != -1) {
                nav_hover = -1;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = LOWORD(lParam);
            int y = HIWORD(lParam);
            int hit = nav_hit_test(x, y);
            if (hit >= 0) {   // nav_hit_test only returns existing items
                switch_tab(hit);
            }
            return 0;
        }

        case WM_CTLCOLORSTATIC: {
            HDC hdcStatic = (HDC)wParam;
            HWND hwndStatic = (HWND)lParam;
            SetBkMode(hdcStatic, TRANSPARENT);
            SetTextColor(hdcStatic, IsWindowEnabled(hwndStatic) ? th.text : th.text2);

            // If static or panel is inside tab panels or card area, match card surface
            for (HWND p : tab_panels) {
                if (hwndStatic == p || GetParent(hwndStatic) == p) {
                    return (LRESULT)brCard;
                }
            }
            if (hwndStatic == hwndReportEdit || hwndStatic == edit_data_input) {
                return (LRESULT)brField;
            }
            return (LRESULT)brBg;
        }

        case WM_CTLCOLOREDIT: {
            HDC hdcEdit = (HDC)wParam;
            SetBkColor(hdcEdit, th.field);
            SetTextColor(hdcEdit, th.text);
            return (LRESULT)brField;
        }

        case WM_CTLCOLORLISTBOX:
            if ((HWND)lParam == list_manual) return (LRESULT)brField;
            break;

        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT pDIS = (LPDRAWITEMSTRUCT)lParam;
            if (pDIS->CtlType == ODT_LISTBOX && pDIS->CtlID == 1803) {   // Manual index: headings and topics
                if (pDIS->itemID == (UINT)-1) return TRUE;
                bool heading = (int)pDIS->itemData < 0;
                bool selected = (pDIS->itemState & ODS_SELECTED) && !heading;
                RECT rc = pDIS->rcItem;
                HBRUSH br = CreateSolidBrush(selected ? th.accent_fill : th.field);
                FillRect(pDIS->hDC, &rc, br);
                DeleteObject(br);
                wchar_t text[128] = {};
                if (SendMessageW(pDIS->hwndItem, LB_GETTEXTLEN, pDIS->itemID, 0) < 128)
                    SendMessageW(pDIS->hwndItem, LB_GETTEXT, pDIS->itemID, (LPARAM)text);
                rc.left += heading ? S(8) : S(18);
                rc.right -= S(4);
                HGDIOBJ old = SelectObject(pDIS->hDC, heading ? hFontUIStrong : hFontUI);
                SetBkMode(pDIS->hDC, TRANSPARENT);
                SetTextColor(pDIS->hDC, selected ? th.on_accent : heading ? th.accent : th.text);
                DrawTextW(pDIS->hDC, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                SelectObject(pDIS->hDC, old);
                return TRUE;
            }
            if (pDIS->CtlType == ODT_BUTTON) {
                HDC hdc = pDIS->hDC;
                RECT rc = pDIS->rcItem;
                bool is_pressed = (pDIS->itemState & ODS_SELECTED);
                bool is_primary = false;

                // Primary action buttons: ANOVA (1007), Médias (1104), Regressão (1202), Não-Paramétrico (1302), Descritiva (1401), Shapiro (1402), PCA (1502), Adicionar Banco de Dados (1601), Paste (1603), Salvar Gráfico (1703)
                int id = (int)pDIS->CtlID;
                if (id == 1007 || id == 1104 || id == 1202 || id == 1302 ||
                    id == 1401 || id == 1502 || id == 1601 || id == 1703 || id == 1804 || id == 1908) {
                    is_primary = true;
                }

                COLORREF bgCol = is_primary ?
                    (is_pressed ? th.accent_press : th.accent_fill) :
                    (is_pressed ? th.btn_press : th.btn_fill);

                COLORREF borderCol = is_primary ? bgCol : th.btn_border;
                COLORREF textCol = is_primary ? th.on_accent : th.text;

                HBRUSH bBr = CreateSolidBrush(bgCol);
                HPEN bPen = CreatePen(PS_SOLID, 1, borderCol);
                HBRUSH oldB = (HBRUSH)SelectObject(hdc, bBr);
                HPEN oldP = (HPEN)SelectObject(hdc, bPen);

                RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, S(6), S(6));

                wchar_t textBuf[128];
                GetWindowTextW(pDIS->hwndItem, textBuf, 128);

                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, textCol);
                SelectObject(hdc, is_primary ? hFontUIStrong : hFontUI);
                DrawTextW(hdc, textBuf, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

                SelectObject(hdc, oldB);
                SelectObject(hdc, oldP);
                DeleteObject(bBr);
                DeleteObject(bPen);
                return TRUE;
            }
            break;
        }

        case WM_COMMAND: {
            int wmId = LOWORD(wParam);
            int wmEvent = HIWORD(wParam);

            if (wmEvent == CBN_SELCHANGE && wmId == 1001) { // Design changed: relabel the fields
                update_design_labels();
                return 0;
            }
            if (wmEvent == CBN_SELCHANGE && wmId == 1901) { // Croqui design changed
                update_layout_labels();
                return 0;
            }
            if (wmEvent == EN_CHANGE && wmId == 1606) {      // Data edited: refresh the summary line
                update_data_summary();
                return 0;
            }
            if ((wmEvent == CBN_SELCHANGE && wmId >= 1711 && wmId <= 1714) ||
                (wmEvent == EN_CHANGE && (wmId == 1715 || wmId == 1716))) {   // Bar chart options: redraw
                if (hwndChartPanel) InvalidateRect(hwndChartPanel, NULL, TRUE);
                return 0;
            }
            if (wmId == 1802) {                             // Manual: search box
                if (wmEvent == EN_CHANGE && list_manual) {
                    wchar_t q[128] = {};
                    GetWindowTextW(edit_manual_search, q, 128);
                    fill_manual_list(q);
                }
                return 0;
            }
            if (wmId == 1803) {                             // Manual: index
                if (wmEvent == LBN_SELCHANGE) on_manual_select();
                return 0;
            }
            if (wmEvent != BN_CLICKED && wmEvent != CBN_SELCHANGE) return 0;

            if (wmEvent == CBN_SELCHANGE && wmId == 1701) { // Change chart type combo
                int c_idx = (int)SendMessageW(cb_chart_type, CB_GETCURSEL, 0, 0);
                if (c_idx == 0) active_chart_type = ChartType::MeansBarChart;
                else if (c_idx == 1) active_chart_type = ChartType::RegressionCurve;
                else if (c_idx == 2) active_chart_type = ChartType::PcaScreePlot;
                else if (c_idx == 3) active_chart_type = ChartType::ResidualsVsFitted;
                else if (c_idx == 4) active_chart_type = ChartType::ResidualsQQ;
                else if (c_idx == 5) active_chart_type = ChartType::TimeProfiles;
                else if (c_idx == 6) active_chart_type = ChartType::CorrelationHeatmap;
                update_chart_info();
                InvalidateRect(hwndChartPanel, NULL, TRUE);
            }

            switch (wmId) {
                // Tab 0
                case 1007: on_run_anova(); break;
                case 1008: on_load_demo(demo_index_for_design((int)SendMessageW(cb_design_type, CB_GETCURSEL, 0, 0))); break;

                // Tab 1
                case 1104: on_run_mean_test(); break;
                case 1106: on_run_contrasts(); break;
                case 1109: on_plan_replications(); break;

                // Tab 2
                case 1202: on_run_regression(); break;
                case 1203: on_run_correlation(); break;

                // Tab 3
                case 1302: on_run_nonparametric(); break;

                // Tab 4
                case 1401: on_run_descriptive_normality(0); break;
                case 1402: on_run_descriptive_normality(1); break;
                case 1403: on_run_descriptive_normality(2); break;

                // Tab 5
                case 1502: on_run_multivariate(); break;
                case 1503: on_run_ahp_example(); break;
                case 1504: on_run_correlation_matrix(); break;

                // Tab 6 (Banco de Dados & Motor Rio)
                case 1601: on_open_file(); break;
                case 1602: on_save_file(); break;
                case 1603: on_paste_clipboard(); break;
                case 1605: on_apply_transform(); break;
                case 1610: on_import_url(); break;
                case 1611: on_convert_file(); break;
                case 1612: on_show_file_info(); break;
                case 1613: on_sync_to_dashboard(); break;

                // Tab 7 Chart Export Actions
                case 1703: on_export_chart_dialog(); break;
                case 1704: on_export_chart_dialog(ChartExportFormat::PNG); break;
                case 1705: on_export_chart_dialog(ChartExportFormat::JPEG); break;
                case 1706: on_export_chart_dialog(ChartExportFormat::SVG); break;
                case 1707: on_export_chart_dialog(ChartExportFormat::PDF); break;
                case 1708: on_copy_chart_to_clipboard(); break;

                // Tab 8 Croqui e sorteio
                case 1908: on_generate_layout(false); break;
                case 1909: on_generate_layout(true); break;
                case 1910: on_layout_to_data(); break;

                // Report actions
                case 2001: on_copy_report(); break;
                case 1804: on_manual_example(); break;
                case 2002: on_save_report_txt(); break;
                case 2003: on_export_report_html(); break;
                case 2005: on_export_report_docx(); break;
                case 2004: SetWindowTextW(hwndReportEdit, L""); break;
            }
            return 0;
        }

        // Custom chart paint forward
        case WM_USER + 100: {
            HDC hdc = (HDC)wParam;
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            if (active_chart_type == ChartType::MeansBarChart) {
                if (!last_anova_res.treatment_means.empty()) {
                    sync_bar_options();
                    ChartRenderer::render_means_bar_chart(hdc, w, h, last_anova_res.treatment_means, "");
                } else {
                    ChartRenderer::render_placeholder(hdc, w, h, "Nenhum teste de médias calculado ainda. Execute a ANOVA na seção Delineamentos e ANOVA.");
                }
            } else if (active_chart_type == ChartType::RegressionCurve) {
                if (!last_x_data.empty() && !last_y_data.empty()) {
                    ChartRenderer::render_regression_chart(hdc, w, h, last_x_data, last_y_data, last_reg_res);
                } else {
                    ChartRenderer::render_placeholder(hdc, w, h, "Nenhuma regressão ajustada ainda. Execute a Regressão na seção Regressão e Curvas.");
                }
            } else if (active_chart_type == ChartType::PcaScreePlot) {
                if (!last_pca_res.eigenvalues.empty()) {
                    ChartRenderer::render_scree_plot(hdc, w, h, last_pca_res);
                } else {
                    ChartRenderer::render_placeholder(hdc, w, h, "Nenhum PCA executado ainda. Execute a Multivariada na seção Análise Multivariada.");
                }
            } else if (active_chart_type == ChartType::CorrelationHeatmap) {
                if (ChartRenderer::has_heatmap()) ChartRenderer::render_heatmap(hdc, w, h);
                else ChartRenderer::render_placeholder(hdc, w, h, "Sem matriz de correlacao. Clique em 'Matriz de correlacao' na secao Analise Multivariada.");
            } else if (is_diagnostic_chart(active_chart_type)) {
                if (ChartRenderer::has_scatter_data(active_chart_type)) {
                    ChartRenderer::render_scatter(hdc, w, h, ChartRenderer::diagnostic_spec(active_chart_type));
                } else if (active_chart_type == ChartType::TimeProfiles) {
                    ChartRenderer::render_placeholder(hdc, w, h, "Sem perfis. Execute as Parcelas Subdivididas no Tempo na secao Delineamentos e ANOVA.");
                } else {
                    ChartRenderer::render_placeholder(hdc, w, h, "Sem residuos da ANOVA. Execute a ANOVA na secao Delineamentos e ANOVA.");
                }
            } else {
                ChartRenderer::render_placeholder(hdc, w, h, "Selecione o tipo de gráfico desejado acima.");
            }
            return 0;
        }

        case WM_DESTROY: {
            PostQuitMessage(0);
            return 0;
        }
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

} // namespace ui
} // namespace datavance
