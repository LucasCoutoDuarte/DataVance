#include "main_window.h"
#include "../data/demo_data.h"
#include "../core/distributions.h"
#include "../data/manual.h"
#include "../core/i18n.h"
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
        AppendMenuW(hMenu, MF_STRING, 1703, trw("ui.salvar_grafico_como_png_jpeg_svg_pdf").c_str());
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, 1704, trw("ui.exportar_como_png_300_dpi").c_str());
        AppendMenuW(hMenu, MF_STRING, 1705, trw("ui.exportar_como_jpeg_95").c_str());
        AppendMenuW(hMenu, MF_STRING, 1706, trw("ui.exportar_como_svg_vetorial").c_str());
        AppendMenuW(hMenu, MF_STRING, 1707, trw("ui.exportar_como_pdf_documento").c_str());
        AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
        AppendMenuW(hMenu, MF_STRING, 1708, trw("ui.copiar_grafico_para_area_de_transferencia").c_str());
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
    status_text = trw("ui.ready");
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
    const char* title;      // translation keys
    const wchar_t* icon;
    const char* desc;
};

static const NavItemInfo g_nav_items[11] = {
    { "ui.delineamentos_e_anova",      L"[A]", "ui.analise_de_variancia_para_dic_dbc_dql" },
    { "ui.testes_de_medias",           L"[M]", "ui.tukey_scott_knott_duncan_dunnett_snk_e_t" },
    { "ui.regressao_e_curvas",         L"[R]", "ui.modelos_de_1_a_4_grau_anova_da_regressao" },
    { "ui.nao_parametricos",           L"[N]", "ui.kruskal_wallis_mann_whitney_friedman" },
    { "ui.descritiva_e_normalidade",   L"[D]", "ui.medidas_resumo_por_coluna_shapiro_wilk_e" },
    { "ui.analise_multivariada",       L"[P]", "ui.componentes_principais_pca_matriz_de" },
    { "ui.dados",                      L"[T]", "ui.digite_cole_ctrl_v_ou_importe_a_tabela_a" },
    { "ui.graficos_visuais",           L"[G]", "ui.visualizacao_e_exportacao_direta_em_png" },
    { "ui.croqui_e_sorteio",           L"[C]", "ui.sorteio_dos_tratamentos_nas_parcelas" },
    { "ui.manual_e_ajuda",           L"[?]", "ui.quando_usar_cada_analise_como_montar_a" },
    { "ai.nav",                        L"[I]", "ai.nav_desc" }
};

RECT MainWindow::nav_item_rect(int index) const {
    RECT rc = {};
    int sidebar_w = S(240);
    int start_y = S(85);
    int item_h = S(44);
    int item_gap = S(4);

    rc.left = S(12);
    rc.right = sidebar_w - S(12);
    int row = index == 9 ? 10 : index == 10 ? 9 : index;       // the manual stays last
    rc.top = start_y + row * (item_h + item_gap);
    rc.bottom = rc.top + item_h;
    return rc;
}

int MainWindow::nav_hit_test(int x, int y) const {
    if (x < 0 || x > S(240)) return -1;
    for (int i = 0; i < 11; ++i) {
        RECT r = nav_item_rect(i);
        if (x >= r.left && x <= r.right && y >= r.top && y <= r.bottom) {
            return i;
        }
    }
    return -1;
}

HWND MainWindow::add_label(HWND parent, const char* key, int x, int y, int w, int h, int role) {
    HWND lbl = CreateWindowExW(0, L"STATIC", i18n::widen(tr(key)).c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT,
                               S(x), S(y), S(w), S(h), parent, NULL, hInst, NULL);
    SendMessageW(lbl, WM_SETFONT, (WPARAM)font_for_role(role), TRUE);
    layout_items.push_back({ lbl, x, y, w, h, role });
    if (*key) text_bindings.push_back({ lbl, key });
    return lbl;
}

HWND MainWindow::add_button(HWND parent, const char* key, int id, int x, int y, int w, int h, bool primary, wchar_t icon) {
    HWND btn = CreateWindowExW(0, L"BUTTON", i18n::widen(tr(key)).c_str(), WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                               S(x), S(y), S(w), S(h), parent, (HMENU)(INT_PTR)id, hInst, NULL);
    SendMessageW(btn, WM_SETFONT, (WPARAM)(primary ? hFontUIStrong : hFontUI), TRUE);
    layout_items.push_back({ btn, x, y, w, h, primary ? 1 : 0 });
    text_bindings.push_back({ btn, key });
    return btn;
}

HWND MainWindow::add_combo(HWND parent, int id, int x, int y, int w, std::initializer_list<const char*> items, int sel) {
    HWND cb = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                              S(x), S(y), S(w), S(200), parent, (HMENU)(INT_PTR)id, hInst, NULL);
    SendMessageW(cb, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    for (const char* it : items) {
        SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)i18n::widen(tr(it)).c_str());     // plain values ("80%") are their own key
    }
    combo_bindings.push_back({ cb, items });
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
    ui_language = i18n::get_language();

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
        trw("ui.window_title").c_str(),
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
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE && current_tab == 10 && ai_job) {
            ai_cancel();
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

    // One panel for each sidebar category; 11 is the configuration of the AI assistant (section 10)
    tab_panels.resize(12);
    for (int i = 0; i < 12; ++i) {
        tab_panels[i] = CreateWindowExW(0, L"DataVanceTabPanel", L"", WS_CHILD | (i == 0 ? WS_VISIBLE : 0) | WS_CLIPCHILDREN,
                                        0, 0, 100, 100, hwndMain, NULL, hInst, NULL);
    }

    // -------------------------------------------------------------
    // Tab 0: Delineamentos e ANOVA
    // -------------------------------------------------------------
    HWND p0 = tab_panels[0];
    add_label(p0, "ui.delineamento", 16, 14, 110, 20);
    cb_design_type = add_combo(p0, 1001, 130, 10, 310, {
        "ui.dic_inteiramente_casualizado",
        "ui.dbc_blocos_ao_acaso",
        "ui.dql_quadrado_latino",
        "ui.fatorial_a_x_b_dic",
        "ui.fatorial_a_x_b_blocos",
        "ui.parcelas_subdivididas_split_plot",
        "ui.fatorial_a_x_b_x_c_dic",
        "ui.fatorial_a_x_b_x_c_blocos",
        "ui.fatorial_a_x_b_adicional_dic",
        "ui.fatorial_a_x_b_adicional_blocos",
        "ui.parcelas_subdivididas_no_tempo_dic",
        "ui.parcelas_subdivididas_no_tempo_blocos",
        "ui.analise_conjunta_de_locais_anos_dic",
        "ui.analise_conjunta_de_locais_anos_blocos",
        "ui.ancova_covariancia_dic",
        "ui.ancova_covariancia_blocos"
    }, 0);

    add_label(p0, "ui.comparacao_de_medias", 460, 14, 160, 20);
    cb_anova_mean_test = add_combo(p0, 1005, 625, 10, 260, {
        "ui.teste_de_tukey_hsd",
        "ui.teste_de_scott_knott",
        "ui.teste_de_duncan",
        "ui.teste_de_dunnett_c_controle",
        "ui.teste_snk_student_newman_keuls",
        "ui.teste_t_de_student_lsd_fisher",
        "ui.teste_de_bonferroni",
        "ui.teste_de_scheffe",
        "ui.games_howell_variancias_desiguais",
        "ui.waller_duncan_bayesiano"
    }, 0);

    lbl_anova_f1 = add_label(p0, "ui.tratamentos", 16, 50, 112, 20);
    edit_anova_trats = add_edit(p0, 1002, L"4", 130, 48, 48);

    lbl_anova_f2 = add_label(p0, "ui.repeticoes", 192, 50, 100, 20);
    edit_anova_reps = add_edit(p0, 1003, L"5", 294, 48, 48);

    lbl_anova_f3 = add_label(p0, "ui.blocos", 356, 50, 116, 20);
    edit_anova_blocks = add_edit(p0, 1004, L"0", 474, 48, 48);

    add_label(p0, "ui.significancia", 538, 50, 85, 20);
    cb_anova_alpha = add_combo(p0, 1006, 625, 46, 260, {
        "ui.5_de_probabilidade_alpha_0_05",
        "ui.1_de_probabilidade_alpha_0_01"
    }, 0);

    btn_run_anova = add_button(p0, "ui.executar_anova_f5", 1007, 16, 88, 210, 34, true, L'A');
    btn_demo_anova = add_button(p0, "ui.carregar_exemplo_deste_delineamento", 1008, 238, 88, 280, 34, false, L'D');
    add_label(p0, "ui.regressao", 538, 96, 85, 20);
    cb_anova_regression = add_combo(p0, 1009, 625, 92, 260, {
        "ui.automatica_niveis_numericos",
        "ui.nao_fazer"
    }, 0);
    hint_labels.push_back(lbl_anova_hint = add_label(p0, "", 16, 130, 960, 36, 3));

    // -------------------------------------------------------------
    // Tab 1: Testes de Médias
    // -------------------------------------------------------------
    HWND p1 = tab_panels[1];
    add_label(p1, "ui.metodo_de_comparacao", 16, 16, 170, 20);
    cb_mean_test_type = add_combo(p1, 1101, 190, 12, 280, {
        "ui.teste_de_tukey_hsd",
        "ui.teste_de_scott_knott",
        "ui.teste_de_duncan",
        "ui.teste_de_dunnett_controle",
        "ui.teste_snk_newman_keuls",
        "ui.teste_t_de_student_dms_fisher",
        "ui.teste_de_bonferroni",
        "ui.teste_de_scheffe",
        "ui.games_howell_variancias_desiguais",
        "ui.waller_duncan_bayesiano"
    }, 0);

    add_label(p1, "ui.nivel_alpha", 490, 16, 90, 20);
    cb_mean_test_alpha = add_combo(p1, 1102, 585, 12, 160, {
        "5% (0.05)",
        "1% (0.01)"
    }, 0);

    add_label(p1, "ui.controle_n_do_tratamento_so_dunnett", 16, 52, 260, 20);
    edit_control_index = add_edit(p1, 1103, L"1", 280, 50, 45);

    btn_run_mean_test = add_button(p1, "ui.executar_teste_de_medias_f5", 1104, 16, 88, 260, 34, true, L'M');
    add_button(p1, "ui.testar_contrastes", 1106, 288, 88, 170, 34, false, L'C');
    add_label(p1, "ui.contrastes_um_por_linha", 490, 52, 180, 20);
    edit_contrasts = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT",
        trw("ui.default_contrasts").c_str(),
        WS_CHILD | WS_VISIBLE | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL,
        S(675), S(48), S(290), S(76), p1, (HMENU)1105, hInst, NULL);
    SendMessageW(edit_contrasts, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    layout_items.push_back({ edit_contrasts, 675, 48, 290, 76, 0 });
    edits.push_back(edit_contrasts);
    default_texts.push_back({ edit_contrasts, "ui.default_contrasts" });
    hint_labels.push_back(add_label(p1, "ui.usam_o_residuo_da_ultima_anova_rode_a", 16, 130, 960, 36, 3));
    add_label(p1, "ui.planejamento_diferenca_a_detectar_da", 16, 178, 330, 20);
    edit_plan_delta = add_edit(p1, 1107, L"10", 350, 175, 50);
    add_label(p1, "ui.poder", 414, 178, 50, 20);
    cb_plan_power = add_combo(p1, 1108, 466, 174, 90, { "80%", "90%", "95%" }, 0);
    add_button(p1, "ui.planejar_repeticoes", 1109, 572, 170, 180, 32, false, L'P');

    // -------------------------------------------------------------
    // Tab 2: Regressão e Correlação
    // -------------------------------------------------------------
    HWND p2 = tab_panels[2];
    add_label(p2, "ui.modelo_de_regressao", 16, 18, 190, 20);
    cb_reg_degree = add_combo(p2, 1201, 210, 14, 360, {
        "ui.1_grau_linear_y_b0_b1_x",
        "ui.2_grau_quadratico_y_b0_b1_x_b2_x",
        "ui.3_grau_cubico",
        "ui.4_grau_quartico",
        "ui.mitscherlich_resposta_a_doses",
        "ui.logistico_crescimento_em_s",
        "ui.gompertz_crescimento_assimetrico",
        "ui.linear_plato",
        "ui.quadratico_plato",
        "ui.comparar_todos_os_modelos_aic"
    }, 1);

    btn_run_reg = add_button(p2, "ui.ajustar_regressao_f5", 1202, 16, 60, 230, 34, true, L'R');
    btn_run_corr = add_button(p2, "ui.correlacao_de_pearson_r", 1203, 258, 60, 230, 34, false, L'C');
    hint_labels.push_back(add_label(p2, "ui.dados_duas_colunas_numericas_x_primeiro", 16, 130, 960, 36, 3));

    // -------------------------------------------------------------
    // Tab 3: Não-Paramétricos
    // -------------------------------------------------------------
    HWND p3 = tab_panels[3];
    add_label(p3, "ui.teste_estatistico", 16, 18, 140, 20);
    cb_nonparam_type = add_combo(p3, 1301, 160, 14, 350, {
        "ui.kruskal_wallis_k_amostras_independentes",
        "ui.mann_whitney_teste_u_2_amostras",
        "ui.friedman_blocos_casualizados",
        "ui.bartlett_homocedasticidade_variancias",
        "ui.cochran_q_dados_binarios_0_1"
    }, 0);

    add_label(p3, "ui.n_de_grupos_coluna_unica", 530, 18, 180, 20);
    edit_np_groups = add_edit(p3, 1303, L"", 712, 16, 48);

    btn_run_nonparam = add_button(p3, "ui.executar_teste_f5", 1302, 16, 60, 230, 34, true, L'N');
    hint_labels.push_back(lbl_np_hint = add_label(p3, "ui.grupos_colunas_trat_e_valor_formato_longo", 16, 130, 960, 36, 3));

    // -------------------------------------------------------------
    // Tab 4: Descritiva e Normalidade
    // -------------------------------------------------------------
    HWND p4 = tab_panels[4];
    btn_run_descriptive = add_button(p4, "ui.estatistica_descritiva_f5", 1401, 16, 24, 250, 36, true, L'D');
    btn_run_shapiro     = add_button(p4, "ui.shapiro_wilk_normalidade", 1402, 278, 24, 250, 36, false, L'S');
    btn_run_ks          = add_button(p4, "ui.lilliefors_kolmogorov_smirnov", 1403, 540, 24, 260, 36, false, L'K');
    hint_labels.push_back(add_label(p4, "ui.cada_coluna_numerica_e_analisada", 16, 130, 960, 36, 3));

    // -------------------------------------------------------------
    // Tab 5: Multivariada (PCA e AHP)
    // -------------------------------------------------------------
    HWND p5 = tab_panels[5];
    add_label(p5, "ui.matriz_base_pca", 16, 18, 140, 20);
    cb_pca_type = add_combo(p5, 1501, 160, 14, 250, {
        "ui.matriz_de_correlacao",
        "ui.matriz_de_covariancia"
    }, 0);

    btn_run_pca = add_button(p5, "ui.executar_pca_f5", 1502, 16, 60, 230, 34, true, L'P');
    btn_run_ahp = add_button(p5, "ui.exemplo_de_ahp_saaty", 1503, 258, 60, 230, 34, false, L'H');
    btn_run_corr_matrix = add_button(p5, "ui.matriz_de_correlacao_2", 1504, 500, 60, 230, 34, false, L'M');
    add_label(p5, "ui.correlacao", 16, 112, 140, 20);
    cb_corr_method = add_combo(p5, 1505, 160, 108, 250, {
        "ui.pearson_linear",
        "ui.spearman_postos"
    }, 0);
    add_label(p5, "ui.ajuste_dos_p_valores", 430, 112, 150, 20);
    cb_corr_adjust = add_combo(p5, 1506, 580, 108, 250, {
        "ui.nenhum",
        "ui.holm_recomendado",
        "ui.bonferroni",
        "ui.benjamini_hochberg_fdr"
    }, 0);
    hint_labels.push_back(add_label(p5, "ui.uma_variavel_por_coluna_e_uma_observacao", 16, 150, 960, 36, 3));

    // -------------------------------------------------------------
    // -------------------------------------------------------------
    // Tab 6: Banco de Dados & Motor Rio
    // -------------------------------------------------------------
    HWND p6 = tab_panels[6];
    btn_open_data       = add_button(p6, "ui.adicionar_banco_de_dados", 1601, 16, 8, 205, 32, true, L'I');
    btn_import_url      = add_button(p6, "ui.importar_url",          1610, 227, 8, 135, 32, false, L'U');
    btn_paste_data      = add_button(p6, "ui.colar_da_planilha",        1603, 368, 8, 130, 32, false, L'P');
    btn_save_data       = add_button(p6, "ui.salvar_exportar",     1602, 504, 8, 145, 32, false, L'S');
    btn_rio_convert     = add_button(p6, "ui.converter_rio",       1611, 655, 8, 140, 32, false, L'C');
    btn_rio_info        = add_button(p6, "ui.info_do_arquivo",          1612, 801, 8, 125, 32, false, L'F');

    add_label(p6, "ui.transformacao", 16, 48, 100, 20);
    cb_transform_type = add_combo(p6, 1604, 120, 44, 222, {
        "ui.raiz_quadrada_sqrt_x",
        "ui.raiz_c_constante_sqrt_x_0_5",
        "ui.logaritmo_log10_x",
        "ui.log_c_constante_log10_x_1",
        "ui.arco_seno_da_raiz_de_arcsin",
        "ui.inversa_1_x",
        "ui.quadrado_x_2",
        "ui.inversa_da_raiz_1_sqrt_x"
    }, 0);

    btn_apply_transform = add_button(p6, "ui.aplicar", 1605, 348, 44, 80, 28, false, L'A');
    btn_sync_dashboard  = add_button(p6, "ui.verificar_dados", 1613, 434, 44, 156, 28, false, L'D');
    lbl_rio_status      = add_label(p6, "", 596, 48, 385, 20, 3);

    lbl_data_summary = add_label(p6, "", 16, 80, 960, 20, 3);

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
    add_label(p7, "ui.tipo_de_grafico", 16, 18, 120, 20);
    cb_chart_type = add_combo(p7, 1701, 140, 14, 306, {
        "ui.barras_de_medias_com_letras_estatisticas",
        "ui.curva_de_regressao_e_dispersao",
        "ui.scree_plot_de_autovalores_pca",
        "ui.residuos_x_ajustados_diagnostico_da_anova",
        "ui.qq_plot_dos_residuos_diagnostico_da_anova",
        "ui.perfis_no_tempo_medidas_repetidas",
        "ui.mapa_de_calor_das_correlacoes"
    }, 0);

    lbl_chart_info = add_label(p7, "ui.aguardando_calculo_da_analise", 460, 18, 500, 20, 3);

    btn_export_chart = add_button(p7, "ui.salvar_como", 1703, 16, 68, 150, 36, true, L'S');
    btn_export_png   = add_button(p7, "ui.png_300_dpi",   1704, 176, 68, 125, 36, false, L'P');
    btn_export_jpeg  = add_button(p7, "ui.jpeg_95",      1705, 311, 68, 115, 36, false, L'J');
    btn_export_svg   = add_button(p7, "ui.svg_vetor",   1706, 436, 68, 130, 36, false, L'V');
    btn_export_pdf   = add_button(p7, "ui.pdf",           1707, 576, 68, 90, 36, false, L'D');
    btn_copy_chart   = add_button(p7, "ui.copiar_imagem", 1708, 676, 68, 135, 36, false, L'C');

    // Bar chart options (publication)
    add_label(p7, "ui.barra_de_erro", 16, 118, 95, 20);
    cb_bar_error = add_combo(p7, 1711, 112, 114, 175, { "ui.erro_padrao_ep", "ui.desvio_padrao_dp", "ui.ic_95_da_media", "ui.sem_barra" }, 0);
    add_label(p7, "ui.ordem", 300, 118, 50, 20);
    cb_bar_order = add_combo(p7, 1712, 352, 114, 130, { "ui.original", "ui.decrescente", "ui.crescente" }, 0);
    add_label(p7, "ui.cores", 496, 118, 45, 20);
    cb_bar_palette = add_combo(p7, 1713, 544, 114, 150, { "ui.azul", "ui.escala_de_cinza", "ui.branco_e_preto" }, 0);
    add_label(p7, "ui.rotulos", 708, 118, 58, 20);
    cb_bar_labels = add_combo(p7, 1714, 768, 114, 170, { "ui.letras_do_teste", "ui.medias_e_letras", "ui.so_as_medias", "ui.nenhum" }, 0);
    add_label(p7, "ui.eixo_y", 16, 152, 95, 20);
    edit_bar_ylabel = add_edit(p7, 1715, trw("ui.default_ylabel").c_str(), 112, 148, 370);
    default_texts.push_back({ edit_bar_ylabel, "ui.default_ylabel" });
    bar_auto_ylabel = window_text(edit_bar_ylabel);
    add_label(p7, "ui.titulo", 496, 152, 45, 20);
    edit_bar_title = add_edit(p7, 1716, trw("ui.default_title").c_str(), 544, 148, 394);
    default_texts.push_back({ edit_bar_title, "ui.default_title" });

    // -------------------------------------------------------------
    // Tab 8: Croqui e Sorteio
    // -------------------------------------------------------------
    HWND p8 = tab_panels[8];
    add_label(p8, "ui.delineamento", 16, 14, 110, 20);
    cb_layout_design = add_combo(p8, 1901, 130, 10, 310, {
        "ui.dic_inteiramente_casualizado",
        "ui.dbc_blocos_ao_acaso",
        "ui.dql_quadrado_latino",
        "ui.fatorial_a_x_b_dic",
        "ui.fatorial_a_x_b_blocos",
        "ui.parcelas_subdivididas_blocos"
    }, 1);
    add_label(p8, "ui.semente", 460, 14, 70, 20);
    edit_layout_seed = add_edit(p8, 1906, L"", 532, 12, 96);
    add_label(p8, "ui.colunas_do_croqui_dic", 646, 14, 170, 20);
    edit_layout_cols = add_edit(p8, 1907, L"", 820, 12, 48);
    lbl_layout_a = add_label(p8, "ui.tratamentos", 16, 50, 112, 20);
    edit_layout_a = add_edit(p8, 1902, trw("ui.default_layout_a").c_str(), 130, 48, 310);
    default_texts.push_back({ edit_layout_a, "ui.default_layout_a" });
    lbl_layout_reps = add_label(p8, "ui.blocos", 460, 50, 96, 20);
    edit_layout_reps = add_edit(p8, 1904, L"4", 560, 48, 48);
    lbl_layout_b = add_label(p8, "ui.fator_b", 16, 86, 112, 20);
    edit_layout_b = add_edit(p8, 1903, trw("ui.default_layout_b").c_str(), 130, 84, 310);
    default_texts.push_back({ edit_layout_b, "ui.default_layout_b" });
    btn_layout_run  = add_button(p8, "ui.sortear_croqui_f5", 1908, 16, 118, 190, 32, true, L'S');
    btn_layout_new  = add_button(p8, "ui.novo_sorteio", 1909, 216, 118, 140, 32, false, L'N');
    btn_layout_send = add_button(p8, "ui.enviar_caderno_para_dados", 1910, 366, 118, 230, 32, false, L'E');
    hint_labels.push_back(lbl_layout_hint = add_label(p8, "", 16, 156, 960, 20, 3));

    // -------------------------------------------------------------
    // Tab 9: Manual (indice, busca, texto e exemplo)
    // -------------------------------------------------------------
    create_manual(tab_panels[9]);

    // -------------------------------------------------------------
    // Tab 10: Assistente IA
    // -------------------------------------------------------------
    create_ai(tab_panels[10], tab_panels[11]);

    // -------------------------------------------------------------
    // Report Viewer Controls (Toolbar + Rich Monospace Edit)
    // -------------------------------------------------------------
    btn_copy_report        = add_button(hwndMain, "ui.copiar_relatorio", 2001, 0, 0, 140, 28, false, L'C');
    btn_save_report_txt    = add_button(hwndMain, "ui.salvar_txt",    2002, 0, 0, 120, 28, false, L'S');
    btn_export_report_html = add_button(hwndMain, "ui.exportar_html", 2003, 0, 0, 135, 28, false, L'H');
    btn_export_report_docx = add_button(hwndMain, "ui.exportar_word", 2005, 0, 0, 135, 28, false, L'W');
    btn_clear_report       = add_button(hwndMain, "ui.limpar",           2004, 0, 0, 80, 28, false, L'L');
    btn_ai_report          = add_button(hwndMain, "ai.report_button",    2006, 0, 0, 130, 28, false, L'I');

    hwndReportEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_LEFT | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL,
        0, 0, 100, 100, hwndMain, (HMENU)2000, hInst, NULL);
    SendMessageW(hwndReportEdit, WM_SETFONT, (WPARAM)hFontMono, TRUE);
    SendMessageW(hwndReportEdit, EM_SETLIMITTEXT, 0, 0);        // long reports are not truncated at 32 KB

    // Chart preview panel (shown on Tab 7)
    hwndChartPanel = CreateWindowExW(WS_EX_CLIENTEDGE, L"DataVanceChartPanel", L"",
        WS_CHILD, 0, 0, 100, 100, hwndMain, (HMENU)1702, hInst, NULL);

    cb_language = add_combo(hwndMain, 2010, 0, 0, 150, { "ui.lang_pt", "ui.lang_en", "ui.lang_es" }, (int)i18n::get_language());

    show_start_report();

    update_design_labels();
    update_layout_labels();
    update_data_summary();
}

void MainWindow::show_start_report() {
    StepScope step(*this, StepKind::Start, [this] { show_start_report(); });
    append_report(
        tr("ui.como_comecar_1_dados_cole_a_tabela_do_seu"), true);}

int MainWindow::card1_height(int client_h) const {
    if (current_tab == 6) {
        // Data tab: the editor gets about half of the window
        int avail = client_h - S(74) - S(26);
        int h = avail / 2;
        if (h < S(260)) h = S(260);
        return h;
    }
    if (current_tab == 9 || current_tab == 10) return std::max(S(300), client_h - S(74) - S(26) - S(12));   // help fills the window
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
        case 10: ai_run(); break;
        default: break;
    }
}

void MainWindow::update_design_labels() {
    if (!cb_design_type) return;
    int d = (int)SendMessageW(cb_design_type, CB_GETCURSEL, 0, 0);
    std::wstring f1 = trw("ui.tratamentos");
    std::wstring f2 = trw("ui.repeticoes");
    std::wstring f3 = trw("ui.blocos");
    bool e1 = true, e2 = true, e3 = true;
    std::wstring hint;
    switch (d) {
        case 0:
            e3 = false;
            hint = trw("ui.dados_colunas_trat_e_valor_aceita");
            break;
        case 1:
            e2 = false;
            hint = trw("ui.dados_colunas_trat_bloco_e_valor_ou_uma");
            break;
        case 2:
            e2 = false; e3 = false;
            hint = trw("ui.dados_colunas_linha_coluna_trat_e_valor");
            break;
        case 3:
            f1 = trw("ui.niveis_de_a"); f2 = trw("ui.repeticoes"); f3 = trw("ui.niveis_de_b");
            hint = trw("ui.dados_colunas_a_b_rep_e_valor_compara_as");
            break;
        case 4:
            f1 = trw("ui.niveis_de_a"); f2 = trw("ui.blocos"); f3 = trw("ui.niveis_de_b");
            hint = trw("ui.dados_colunas_a_b_bloco_e_valor_cada");
            break;
        case 6:
        case 7:
            e1 = false; e2 = false; e3 = false;
            hint = d == 6
                ? trw("ui.dados_colunas_a_b_c_rep_e_valor_formato")
                : trw("ui.dados_colunas_a_b_c_bloco_e_valor_cada");
            break;
        case 14:
        case 15:
            e1 = false; e2 = false; e3 = false;
            hint = d == 15
                ? trw("ui.dados_trat_bloco_covariavel_e_resposta_a")
                : trw("ui.dados_trat_covariavel_e_resposta_a");
            break;
        case 12:
        case 13:
            e1 = false; e2 = false; e3 = false;
            hint = d == 13
                ? trw("ui.dados_local_ou_ano_safra_trat_bloco_e")
                : trw("ui.dados_local_ou_ano_safra_trat_e_valor");
            break;
        case 10:
        case 11:
            e1 = false; e2 = false; e3 = false;
            hint = d == 11
                ? trw("ui.dados_trat_tempo_ou_dias_epoca_bloco_e")
                : trw("ui.dados_trat_tempo_ou_dias_epoca_rep_e");
            break;
        case 8:
        case 9:
            e1 = false; e2 = false; e3 = false;
            hint = d == 9
                ? trw("ui.dados_colunas_a_b_bloco_e_valor_nas")
                : trw("ui.dados_colunas_a_b_rep_e_valor_nas_linhas");
            break;
        default:
            f1 = trw("ui.parcelas_a"); f2 = trw("ui.blocos"); f3 = trw("ui.subparcelas_b");
            hint = trw("ui.dados_colunas_parcela_subparcela_bloco_e");
            break;
    }
    SetWindowTextW(lbl_anova_f1, f1.c_str());
    SetWindowTextW(lbl_anova_f2, f2.c_str());
    SetWindowTextW(lbl_anova_f3, f3.c_str());
    EnableWindow(edit_anova_trats, e1);
    EnableWindow(edit_anova_reps, e2);
    EnableWindow(edit_anova_blocks, e3);
    if (lbl_anova_hint) SetWindowTextW(lbl_anova_hint, hint.c_str());
}

// =============================================================
// Manual e ajuda
// =============================================================

void MainWindow::create_manual(HWND panel) {
    edit_manual_search = add_edit(panel, 1802, L"", 14, 12, 306);
    SendMessageW(edit_manual_search, EM_SETCUEBANNER, TRUE, (LPARAM)trw("ui.manual_search_cue").c_str());

    list_manual = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT,
        S(14), S(46), S(306), S(200), panel, (HMENU)1803, hInst, NULL);
    SendMessageW(list_manual, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    SendMessageW(list_manual, LB_SETITEMHEIGHT, 0, S(26));

    btn_manual_example = add_button(panel, "ui.abrir_este_exemplo", 1804, 336, 10, 180, 30, true, L'E');
    lbl_manual_action = add_label(panel, "", 528, 16, 400, 20, 3);

    // The rich edit gives headings, bold and aligned tables; without it the text is shown plain
    manual_rich = LoadLibraryW(L"Msftedit.dll") != NULL;
    edit_help_text = CreateWindowExW(WS_EX_CLIENTEDGE, manual_rich ? L"RICHEDIT50W" : L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
        S(336), S(46), S(600), S(200), panel, (HMENU)1801, hInst, NULL);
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
    if (found.empty()) add(tr("ui.nenhum_topico_encontrado"), -1);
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

    std::wstring label, hint;
    switch (t.action) {
        case manual::Action::Design: label = trw("ui.abrir_este_exemplo"); hint = trw("ui.carrega_a_tabela_em_dados_e_abre_a_anova"); break;
        case manual::Action::Data: label = trw("ui.abrir_este_exemplo"); hint = trw("ui.carrega_a_tabela_em_dados_e_abre_a"); break;
        case manual::Action::AfterAnova: label = trw("ui.abrir_este_exemplo"); hint = trw("ui.carrega_um_dbc_roda_a_anova_e_abre_a"); break;
        case manual::Action::Go: label = trw("ui.ir_para_esta_secao"); hint = trw("ui.abre_a_secao_do_programa_sem_mudar_os"); break;
        case manual::Action::None: hint = trw("ui.topico_de_consulta_sem_exemplo"); break;
    }
    if (t.action != manual::Action::None) SetWindowTextW(btn_manual_example, label.c_str());
    ShowWindow(btn_manual_example, t.action == manual::Action::None ? SW_HIDE : SW_SHOW);
    SetWindowTextW(lbl_manual_action, hint.c_str());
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
    if (GetWindowTextLengthW(edit_data_input) > 0 && !sample_is_untouched() &&
        MessageBoxW(hwndMain, trw("ui.o_exemplo_vai_substituir_a_tabela_que").c_str(),
                    trw("ui.datavance_manual").c_str(), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return;

    if (t.action == manual::Action::Data) {
        load_sample(SampleKind::Manual, manual_topic);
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
    if (t.action == manual::Action::AfterAnova) set_status(trw("ui.exemplo_do_manual") + title + trw("ui.anova_do_dbc_ja_executada"));
    else if (std::string(t.id) == "correlacao") set_status(trw("ui.exemplo_do_manual") + title + trw("ui.clique_em_matriz_de_correlacao"));
    else set_status(trw("ui.exemplo_do_manual") + title + trw("ui.pressione_f5_para_executar"));
}

void MainWindow::resize_controls(int width, int height) {
    if (!hwndReportEdit || width <= 0 || height <= 0) return;

    int sidebar_w = S(240);
    int pad_x = S(24);

    int content_x = sidebar_w + pad_x;
    int content_w = width - content_x - pad_x;
    if (content_w < S(400)) content_w = S(400);

    int card1_y = S(74);
    int card1_h = card1_height(height);

    // Position each tab panel inside the top parameter card
    for (size_t i = 0; i < tab_panels.size(); ++i) {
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
        int text_x = S(336), body_h = panel_h - S(46) - S(10);
        SetWindowPos(list_manual, NULL, S(14), S(46), S(306), body_h, SWP_NOZORDER);
        SetWindowPos(edit_help_text, NULL, text_x, S(46), panel_w - text_x - S(14), body_h, SWP_NOZORDER);
        SetWindowPos(lbl_manual_action, NULL, S(528), S(16), panel_w - S(528) - S(14), S(20), SWP_NOZORDER);
    }

    resize_ai(content_w - S(20), card1_h - S(16));

    // Language selector, at the right end of the page title
    SetWindowPos(cb_language, NULL, content_x + content_w - S(150), S(12), S(150), S(200), SWP_NOZORDER);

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
    tb_x -= (w_copy + gap); SetWindowPos(btn_ai_report, NULL, tb_x, card2_header_y, w_copy, tb_btn_h, SWP_NOZORDER);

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
    if (tab_index < 0 || tab_index >= 11) return;
    current_tab = tab_index;

    const int panel = tab_index == 10 && ai_setup_open ? 11 : tab_index;
    for (int i = 0; i < (int)tab_panels.size(); ++i) {
        if (tab_panels[i]) {
            ShowWindow(tab_panels[i], (i == panel) ? SW_SHOW : SW_HIDE);
        }
    }

    bool is_chart = (tab_index == 7);
    bool is_about = (tab_index == 9 || tab_index == 10);     // fill the window, without the report

    ShowWindow(hwndChartPanel, is_chart ? SW_SHOW : SW_HIDE);
    ShowWindow(hwndReportEdit, (is_chart || is_about) ? SW_HIDE : SW_SHOW);

    int tb_show = (is_chart || is_about) ? SW_HIDE : SW_SHOW;
    ShowWindow(btn_copy_report, tb_show);
    ShowWindow(btn_save_report_txt, tb_show);
    ShowWindow(btn_export_report_html, tb_show);
    ShowWindow(btn_export_report_docx, tb_show);
    ShowWindow(btn_clear_report, tb_show);
    ShowWindow(btn_ai_report, tb_show);

    if (is_chart) {
        update_chart_info();
        InvalidateRect(hwndChartPanel, NULL, TRUE);
    }

    // The parameter card is taller on the data tab, so re-layout
    RECT rc;
    GetClientRect(hwndMain, &rc);
    resize_controls(rc.right - rc.left, rc.bottom - rc.top);
    if (tab_index == 6) update_data_summary();
    if (tab_index == 10) ai_enter();

    InvalidateRect(hwndMain, NULL, FALSE);
}

void MainWindow::append_report(const std::string& text, bool clear_first) {
    if (current_step) {                    // remembered so the report can be redone in another language
        if (clear_first) report_steps.clear();
        current_step->state.edits[edit_layout_seed] = window_text(edit_layout_seed);
        report_steps.push_back(*current_step);
        last_steps.insert_or_assign(current_step->kind, *current_step);
        current_step = nullptr;
    }
    if (replay_silent) return;
    if (clear_first) SetWindowTextW(hwndReportEdit, L"");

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

static void text_out(HDC hdc, int x, int y, const std::wstring& s) { TextOutW(hdc, x, y, s.c_str(), (int)s.size()); }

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
    text_out(memDC, S(68), S(45), trw("ui.estatistica_experimental"));

    // Separator line below header
    MoveToEx(memDC, S(16), S(74), NULL);
    LineTo(memDC, sidebar_w - S(16), S(74));

    // Navigation Items
    for (int i = 0; i < 11; ++i) {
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
        text_out(memDC, r.left + S(42), r.top + S(12), trw(g_nav_items[i].title));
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
    text_out(memDC, content_x, S(16), trw(g_nav_items[current_tab].title));

    SelectObject(memDC, hFontCaption);
    SetTextColor(memDC, th.text2);
    text_out(memDC, content_x, S(46), trw(g_nav_items[current_tab].desc));

    // Card 1 (Parameter Card Frame)
    int card1_y = S(74);
    int card1_h = card1_height(h);
    HBRUSH prevBr = (HBRUSH)SelectObject(memDC, brCard);
    SelectObject(memDC, borderPen);
    RoundRect(memDC, content_x, card1_y, content_x + content_w, card1_y + card1_h, S(10), S(10));

    // Section 2 Header: "Relatório de Resultados"
    if (current_tab != 7 && current_tab != 9 && current_tab != 10) {
        int card2_header_y = card1_y + card1_h + S(16);
        SelectObject(memDC, hFontUIStrong);
        SetTextColor(memDC, th.text);
        text_out(memDC, content_x, card2_header_y + S(4), trw("ui.relatorio_da_analise"));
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

// =============================================================
// Language: refresh of the texts and replay of the open analyses
// =============================================================

std::wstring MainWindow::window_text(HWND h) {
    int n = GetWindowTextLengthW(h);
    std::wstring s(n + 1, L'\0');
    GetWindowTextW(h, &s[0], n + 1);
    s.resize(n);
    return s;
}

void MainWindow::load_sample(SampleKind kind, int index) {
    sample_kind = kind;
    sample_index = index;
    SetWindowTextW(edit_data_input, sample_text(kind, index).c_str());
    sample_loaded = window_text(edit_data_input);
}

bool MainWindow::sample_is_untouched() const {
    return sample_kind != SampleKind::None && window_text(edit_data_input) == sample_loaded;
}

MainWindow::StepScope::StepScope(MainWindow& w, StepKind kind, std::function<void()> run) : win(w), owner(w.current_step == nullptr) {
    if (!owner) return;
    step.kind = kind;
    step.run = std::move(run);
    step.state = w.capture_state();
    step.seq = ++w.step_seq;
    w.current_step = &step;
}

MainWindow::StepScope::~StepScope() {
    if (owner && win.current_step == &step) win.current_step = nullptr;   // nothing was reported
}

MainWindow::InputState MainWindow::capture_state() const {
    InputState s;
    for (HWND h : edits) if (h != edit_manual_search) s.edits[h] = window_text(h);
    s.edits[edit_data_input] = window_text(edit_data_input);
    s.auto_ylabel = window_text(edit_bar_ylabel) == bar_auto_ylabel;
    for (HWND h : combos) if (h != cb_language) s.combos[h] = (int)SendMessageW(h, CB_GETCURSEL, 0, 0);
    if (sample_is_untouched()) { s.sample = sample_kind; s.sample_index = sample_index; }
    return s;
}

void MainWindow::restore_state(const InputState& s) {
    for (const auto& kv : s.combos) SendMessageW(kv.first, CB_SETCURSEL, kv.second, 0);
    for (const auto& kv : s.edits) {
        if (kv.first == edit_data_input && s.sample != SampleKind::None) load_sample(s.sample, s.sample_index);
        else if (kv.first == edit_bar_ylabel && s.auto_ylabel) SetWindowTextW(edit_bar_ylabel, bar_auto_ylabel.c_str());
        else if (window_text(kv.first) != kv.second) SetWindowTextW(kv.first, kv.second.c_str());
    }
}

// Runs again, in the current language, the steps behind the open report and the charts
void MainWindow::replay_steps() {
    std::vector<Step> todo = report_steps;
    size_t visible = todo.size();
    for (const auto& kv : last_steps) {
        bool in_report = false;
        for (const auto& r : report_steps) if (r.seq == kv.second.seq) in_report = true;
        if (!in_report && kv.first != StepKind::Start && kv.first != StepKind::Data) todo.push_back(kv.second);
    }
    if (todo.empty()) return;
    std::vector<bool> silent(todo.size());
    std::vector<size_t> order(todo.size());
    for (size_t i = 0; i < todo.size(); ++i) { order[i] = i; silent[i] = i >= visible; }
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return todo[a].seq < todo[b].seq; });

    // What the user has on screen comes back at the end
    InputState now = capture_state();
    const int tab = current_tab;
    const ChartType chart = active_chart_type;
    const std::wstring loaded = sample_loaded;
    const SampleKind loaded_kind = sample_kind;
    const int loaded_index = sample_index;
    const data::rio::RioDataset ds = active_rio_dataset;
    const data::DataMatrix dm = active_dataset;
    const int line = (int)SendMessageW(hwndReportEdit, EM_GETFIRSTVISIBLELINE, 0, 0);

    replaying = true;
    SendMessageW(hwndReportEdit, WM_SETREDRAW, FALSE, 0);
    SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_WAIT));
    report_steps.clear();
    std::vector<Step> kept;
    for (size_t i : order) {
        replay_silent = silent[i];
        restore_state(todo[i].state);
        std::vector<Step> before = report_steps;
        todo[i].run();
        if (silent[i]) report_steps = before;    // charts only: not part of the open report
    }
    replay_silent = false;
    replaying = false;

    restore_state(now);
    if (now.sample == SampleKind::None) { sample_loaded = loaded; sample_kind = loaded_kind; sample_index = loaded_index; }
    active_rio_dataset = ds;
    active_dataset = dm;
    active_chart_type = chart;
    if (current_tab != tab) switch_tab(tab);
    int first = (int)SendMessageW(hwndReportEdit, EM_GETFIRSTVISIBLELINE, 0, 0);
    SendMessageW(hwndReportEdit, EM_LINESCROLL, 0, line - first);
    SendMessageW(hwndReportEdit, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hwndReportEdit, NULL, TRUE);
    SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_ARROW));
}

void MainWindow::RefreshAllUITexts() {
    const i18n::Language old = ui_language;
    ui_language = i18n::get_language();
    SetWindowTextW(hwndMain, trw("ui.window_title").c_str());

    for (const auto& b : text_bindings) SetWindowTextW(b.hwnd, trw(b.key).c_str());
    for (const auto& b : combo_bindings) {       // no notification is sent: the selection is only put back
        int sel = (int)SendMessageW(b.hwnd, CB_GETCURSEL, 0, 0);
        SendMessageW(b.hwnd, WM_SETREDRAW, FALSE, 0);
        SendMessageW(b.hwnd, CB_RESETCONTENT, 0, 0);
        for (const char* k : b.keys) SendMessageW(b.hwnd, CB_ADDSTRING, 0, (LPARAM)trw(k).c_str());
        SendMessageW(b.hwnd, CB_SETCURSEL, b.hwnd == cb_language ? (int)ui_language : sel, 0);
        SendMessageW(b.hwnd, WM_SETREDRAW, TRUE, 0);
    }
    for (const auto& b : default_texts) {
        const char* was = i18n::lookup(b.key, old);
        std::wstring cur = window_text(b.hwnd);
        if (!was || cur != i18n::widen(was)) continue;            // the user wrote something else
        if (b.hwnd == edit_bar_ylabel && bar_auto_ylabel == cur) bar_auto_ylabel = trw(b.key);
        SetWindowTextW(b.hwnd, trw(b.key).c_str());
    }
    if (sample_is_untouched()) load_sample(sample_kind, sample_index);

    update_design_labels();
    update_layout_labels();
    update_rio_status_ui();
    update_data_summary();
    update_chart_info();

    // Manual: same topic, same search
    SendMessageW(edit_manual_search, EM_SETCUEBANNER, TRUE, (LPARAM)trw("ui.manual_search_cue").c_str());
    int topic = manual_topic;
    fill_manual_list(manual_query);
    show_manual_topic(topic);
    ai_refresh_texts();

    RedrawWindow(hwndMain, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    UpdateWindow(hwndMain);
}

void MainWindow::change_language(i18n::Language lang) {
    if (lang == i18n::get_language()) return;
    i18n::set_language(lang);
    i18n::save_language(lang);
    RefreshAllUITexts();
    replay_steps();
    update_rio_status_ui();
    update_chart_info();
    InvalidateRect(hwndChartPanel, NULL, TRUE);
    UpdateWindow(hwndChartPanel);
    set_status(trw("ui.language_changed"));
    UpdateWindow(hwndMain);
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

            if (HBRUSH br = ai_paint(hwndStatic, hdcStatic)) return (LRESULT)br;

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
                    id == 1401 || id == 1502 || id == 1601 || id == 1703 || id == 1804 || id == 1908 || id == 2104 || id == 2133) {
                    is_primary = true;
                }

                COLORREF bgCol = is_primary ?
                    (is_pressed ? th.accent_press : th.accent_fill) :
                    (is_pressed ? th.btn_press : th.btn_fill);

                COLORREF borderCol = is_primary ? bgCol : th.btn_border;
                COLORREF textCol = is_primary ? th.on_accent : th.text;
                if (pDIS->itemState & ODS_DISABLED) { bgCol = th.btn_fill; borderCol = th.btn_border; textCol = th.text2; }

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

            if (ai_command(wmId, wmEvent)) return 0;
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
            if (wmId == 2010) {                             // Language selector
                if (wmEvent == CBN_SELCHANGE) change_language((i18n::Language)SendMessageW(cb_language, CB_GETCURSEL, 0, 0));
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
                case 2006: switch_tab(10); ai_run(); break;
                case 2004: report_steps.clear(); SetWindowTextW(hwndReportEdit, L""); break;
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
                    ChartRenderer::render_placeholder(hdc, w, h, tr("ui.nenhum_teste_de_medias_calculado_ainda"));
                }
            } else if (active_chart_type == ChartType::RegressionCurve) {
                if (!last_x_data.empty() && !last_y_data.empty()) {
                    ChartRenderer::render_regression_chart(hdc, w, h, last_x_data, last_y_data, last_reg_res);
                } else {
                    ChartRenderer::render_placeholder(hdc, w, h, tr("ui.nenhuma_regressao_ajustada_ainda_execute"));
                }
            } else if (active_chart_type == ChartType::PcaScreePlot) {
                if (!last_pca_res.eigenvalues.empty()) {
                    ChartRenderer::render_scree_plot(hdc, w, h, last_pca_res);
                } else {
                    ChartRenderer::render_placeholder(hdc, w, h, tr("ui.nenhum_pca_executado_ainda_execute_a"));
                }
            } else if (active_chart_type == ChartType::CorrelationHeatmap) {
                if (ChartRenderer::has_heatmap()) ChartRenderer::render_heatmap(hdc, w, h);
                else ChartRenderer::render_placeholder(hdc, w, h, tr("ui.sem_matriz_de_correlacao_clique_em_matriz"));
            } else if (is_diagnostic_chart(active_chart_type)) {
                if (ChartRenderer::has_scatter_data(active_chart_type)) {
                    ChartRenderer::render_scatter(hdc, w, h, ChartRenderer::diagnostic_spec(active_chart_type));
                } else if (active_chart_type == ChartType::TimeProfiles) {
                    ChartRenderer::render_placeholder(hdc, w, h, tr("ui.sem_perfis_execute_as_parcelas"));
                } else {
                    ChartRenderer::render_placeholder(hdc, w, h, tr("ui.sem_residuos_da_anova_execute_a_anova_na"));
                }
            } else {
                ChartRenderer::render_placeholder(hdc, w, h, tr("ui.selecione_o_tipo_de_grafico_desejado"));
            }
            return 0;
        }

        case WM_AI_TEXT: ai_flush(); return 0;
        case WM_AI_DONE: ai_finish(); return 0;
        case WM_TIMER: if (wParam == 71) ai_tick(); return 0;

        case WM_DESTROY: {
            ai_shutdown();
            PostQuitMessage(0);
            return 0;
        }
    }

    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

} // namespace ui
} // namespace datavance
