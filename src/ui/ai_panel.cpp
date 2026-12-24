// Section "Assistente IA": configuration, request in a worker thread and answer.
// Optional: nothing here runs, reads the configuration or opens a connection before the user comes to this section.
#include "main_window.h"
#include "../core/ai_prompts.h"
#include <commdlg.h>
#include <algorithm>
#include <charconv>
#include <chrono>

namespace datavance {
namespace ui {

using i18n::narrow;
using i18n::widen;

enum : int {
    ID_AI_MODE = 2101, ID_AI_CONTEXT, ID_AI_QUESTION, ID_AI_RUN, ID_AI_CANCEL, ID_AI_COPY, ID_AI_EXPORT, ID_AI_SETUP, ID_AI_ANSWER, ID_AI_NOTES,
    ID_AI_PROVIDER = 2121, ID_AI_URL, ID_AI_KEY, ID_AI_SHOW, ID_AI_MODEL, ID_AI_LIST, ID_AI_TEMP, ID_AI_TOKENS, ID_AI_TIMEOUT, ID_AI_CHARS,
    ID_AI_STREAM, ID_AI_STRICT, ID_AI_SAVE, ID_AI_TEST, ID_AI_BACK
};
static const UINT_PTR AI_TIMER = 71;

// Shared by the window and the worker thread. The thread touches no control and no translated text
struct MainWindow::AiJob {
    AiTask task = AiTask::Chat;
    ai::AIConfig cfg;
    ai::Prompt prompt;
    std::string sources;                 // where the numbers of the answer may come from
    ai::CancelToken cancel;
    std::mutex lock;
    std::string pending;                 // text not shown yet
    ai::AIResult result;                 // read by the window only after done
    std::atomic<bool> done{ false }, thinking{ false };
    std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    bool writing = false;
};

static std::wstring crlf(const std::string& s) {
    std::string o;
    for (char c : s) { if (c == '\r') continue; if (c == '\n') o += '\r'; o += c; }
    return widen(o);
}

static std::string trimmed(const std::string& s) {
    size_t b = s.find_first_not_of(" \t\r\n"), e = s.find_last_not_of(" \t\r\n");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}

// -------------------------------------------------------------
// Controls
// -------------------------------------------------------------

void MainWindow::create_ai(HWND p, HWND s) {
    // Not in `edits`/`combos`: those are copied into the steps of the report, and the key must not go there
    auto edit = [&](HWND parent, int id, int x, int y, int w, DWORD style) {
        HWND e = add_edit(parent, id, L"", x, y, w);
        edits.pop_back();
        if (style) SetWindowLongW(e, GWL_STYLE, GetWindowLongW(e, GWL_STYLE) | style);
        return e;
    };
    auto message = [&](HWND parent, int x, int y, int w, int h, int role) {
        HWND l = add_label(parent, "", x, y, w, h, role);
        SetWindowLongW(l, GWL_STYLE, GetWindowLongW(l, GWL_STYLE) | SS_NOPREFIX);
        return l;
    };
    auto box = [&](int id, DWORD style, DWORD ex) {
        HWND e = CreateWindowExW(ex, L"EDIT", L"", WS_CHILD | ES_LEFT | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL | style,
                                 0, 0, 100, 40, p, (HMENU)(INT_PTR)id, hInst, NULL);
        SendMessageW(e, WM_SETFONT, (WPARAM)hFontUI, TRUE);
        SendMessageW(e, EM_SETLIMITTEXT, id == ID_AI_QUESTION ? 4000 : 0, 0);
        return e;
    };

    // Assistant
    lbl_ai_badge = message(p, 16, 14, 700, 20, 1);
    btn_ai_setup = add_button(p, "ai.configure", ID_AI_SETUP, 760, 10, 150, 28, false, L'C');
    add_label(p, "ai.action", 16, 50, 90, 20);
    cb_ai_mode = add_combo(p, ID_AI_MODE, 110, 46, 300, { "ai.mode_interpret", "ai.mode_article", "ai.mode_assumptions", "ai.mode_question" }, 0);
    combos.pop_back();
    add_label(p, "ai.context", 430, 50, 150, 20);
    edit_ai_context = edit(p, ID_AI_CONTEXT, 584, 48, 320, 0);
    SendMessageW(edit_ai_context, EM_SETLIMITTEXT, 500, 0);
    add_label(p, "ai.question", 16, 86, 90, 20);
    edit_ai_question = box(ID_AI_QUESTION, WS_VISIBLE | WS_TABSTOP | ES_WANTRETURN, WS_EX_CLIENTEDGE);
    btn_ai_run    = add_button(p, "ai.run_f5", ID_AI_RUN, 16, 136, 180, 32, true, L'I');
    btn_ai_cancel = add_button(p, "ai.cancel_esc", ID_AI_CANCEL, 206, 136, 130, 32, false, L'X');
    btn_ai_copy   = add_button(p, "ai.copy", ID_AI_COPY, 346, 136, 140, 32, false, L'C');
    btn_ai_export = add_button(p, "ai.export", ID_AI_EXPORT, 496, 136, 150, 32, false, L'S');
    lbl_ai_status = message(p, 16, 176, 880, 36, 3);
    edit_ai_answer = box(ID_AI_ANSWER, WS_VISIBLE | WS_TABSTOP | ES_READONLY, WS_EX_CLIENTEDGE);
    edit_ai_notes = box(ID_AI_NOTES, ES_READONLY, 0);
    lbl_ai_footer = add_label(p, "ai.footer", 16, 0, 880, 18, 3);

    // Configuration
    add_label(s, "ai.provider", 16, 18, 140, 20);
    cb_ai_provider = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                     S(170), S(14), S(260), S(300), s, (HMENU)ID_AI_PROVIDER, hInst, NULL);
    SendMessageW(cb_ai_provider, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    ComboBinding names{ cb_ai_provider, {} };
    for (const auto& i : ai::providers()) { names.keys.push_back(i.name); SendMessageW(cb_ai_provider, CB_ADDSTRING, 0, (LPARAM)trw(i.name).c_str()); }
    combo_bindings.push_back(names);
    add_label(s, "ai.url", 16, 54, 150, 20);
    edit_ai_url = edit(s, ID_AI_URL, 170, 52, 480, 0);
    add_label(s, "ai.key", 16, 90, 150, 20);
    edit_ai_key = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_LEFT | ES_AUTOHSCROLL | ES_PASSWORD,
                                  S(170), S(88), S(480), S(24), s, (HMENU)ID_AI_KEY, hInst, NULL);
    SendMessageW(edit_ai_key, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    ai_mask = (wchar_t)SendMessageW(edit_ai_key, EM_GETPASSWORDCHAR, 0, 0);
    btn_ai_show = add_button(s, "ai.show", ID_AI_SHOW, 660, 86, 160, 28, false, L'M');
    add_label(s, "ai.model", 16, 126, 150, 20);
    cb_ai_model = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL,
                                  S(170), S(122), S(480), S(320), s, (HMENU)ID_AI_MODEL, hInst, NULL);
    SendMessageW(cb_ai_model, WM_SETFONT, (WPARAM)hFontUI, TRUE);
    btn_ai_list = add_button(s, "ai.list_models", ID_AI_LIST, 660, 122, 160, 28, false, L'L');
    add_label(s, "ai.temperature", 16, 162, 150, 20);
    edit_ai_temp = edit(s, ID_AI_TEMP, 170, 160, 70, 0);
    add_label(s, "ai.max_tokens", 270, 162, 210, 20);
    edit_ai_tokens = edit(s, ID_AI_TOKENS, 490, 160, 70, ES_NUMBER);
    add_label(s, "ai.timeout", 16, 198, 150, 20);
    edit_ai_timeout = edit(s, ID_AI_TIMEOUT, 170, 196, 70, ES_NUMBER);
    add_label(s, "ai.context_chars", 270, 198, 210, 20);
    edit_ai_chars = edit(s, ID_AI_CHARS, 490, 196, 70, ES_NUMBER);
    auto check = [&](const char* key, int id, int y) {
        HWND c = CreateWindowExW(0, L"BUTTON", trw(key).c_str(), WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
                                 S(16), S(y), S(640), S(24), s, (HMENU)(INT_PTR)id, hInst, NULL);
        SendMessageW(c, WM_SETFONT, (WPARAM)hFontUI, TRUE);
        text_bindings.push_back({ c, key });
        if (th.dark) {       // the themed check box always writes in black
            typedef HRESULT (WINAPI* SetTheme)(HWND, LPCWSTR, LPCWSTR);
            HMODULE ux = LoadLibraryW(L"uxtheme.dll");
            SetTheme set = ux ? (SetTheme)GetProcAddress(ux, "SetWindowTheme") : NULL;
            if (set) set(c, L"", L"");
        }
        return c;
    };
    chk_ai_stream = check("ai.streaming", ID_AI_STREAM, 232);
    chk_ai_strict = check("ai.strict", ID_AI_STRICT, 260);
    lbl_ai_strict_hint = add_label(s, "ai.strict_hint", 36, 286, 840, 20, 3);
    btn_ai_save = add_button(s, "ai.save", ID_AI_SAVE, 16, 322, 150, 32, true, L'S');
    btn_ai_test = add_button(s, "ai.test", ID_AI_TEST, 176, 322, 170, 32, false, L'T');
    btn_ai_back = add_button(s, "ai.back", ID_AI_BACK, 356, 322, 190, 32, false, L'V');
    lbl_ai_setup_status = message(s, 16, 366, 880, 96, 0);
    hint_labels.push_back(add_label(s, "ai.privacy", 16, 470, 880, 38, 3));
    ai_refresh_texts();
}

void MainWindow::resize_ai(int w, int h) {
    if (!lbl_ai_footer) return;
    const int m = S(16), right = w - m;
    auto put = [&](HWND c, int x, int y, int cw, int ch) { SetWindowPos(c, NULL, x, y, std::max(cw, S(40)), std::max(ch, S(16)), SWP_NOZORDER); };
    put(btn_ai_setup, right - S(150), S(10), S(150), S(28));
    put(lbl_ai_badge, m, S(14), right - S(160) - m, S(20));
    put(edit_ai_context, S(584), S(48), right - S(584), S(24));
    put(edit_ai_question, S(110), S(82), right - S(110), S(44));
    put(lbl_ai_status, m, S(176), right - m, S(36));
    const bool notes = GetWindowTextLengthW(edit_ai_notes) > 0;
    const int top = S(214), foot = h - S(24), notes_h = notes ? S(84) : 0;
    put(edit_ai_answer, m, top, right - m, foot - top - notes_h - S(6));
    if (notes) put(edit_ai_notes, m, foot - notes_h, right - m, notes_h - S(4));
    ShowWindow(edit_ai_notes, notes ? SW_SHOWNA : SW_HIDE);
    put(lbl_ai_footer, m, foot, right - m, S(18));
    put(lbl_ai_strict_hint, S(36), S(286), right - S(36), S(20));
    put(lbl_ai_setup_status, m, S(366), right - m, S(96));
}

COLORREF MainWindow::ai_color(int kind) const {
    switch (kind) {
        case 1: return th.dark ? RGB(108, 203, 95) : RGB(16, 124, 16);
        case 2: return th.dark ? RGB(252, 200, 70) : RGB(157, 80, 0);
        default: return th.text2;
    }
}

HBRUSH MainWindow::ai_paint(HWND h, HDC dc) const {
    if (h == edit_ai_answer) { SetBkMode(dc, OPAQUE); SetBkColor(dc, th.field); return brField; }
    if (h == edit_ai_notes) { SetBkMode(dc, OPAQUE); SetBkColor(dc, th.card); SetTextColor(dc, ai_color(ai_notes_kind)); return brCard; }
    if (h == edit_ai_question) return brBg;             // only while it is disabled
    if (h == lbl_ai_badge) SetTextColor(dc, ai_color(ai_badge_kind));
    if (h == lbl_ai_status) SetTextColor(dc, ai_status_kind ? ai_color(ai_status_kind) : th.text2);
    if (h == lbl_ai_setup_status && ai_status_kind) SetTextColor(dc, ai_color(ai_status_kind));
    return NULL;
}

// Badge and which buttons can be used now
void MainWindow::ai_update() {
    const bool busy = ai_job != nullptr;
    const bool question = SendMessageW(cb_ai_mode, CB_GETCURSEL, 0, 0) == 3;
    const bool answer = !ai_last.result.text.empty();
    for (HWND h : { btn_ai_run, btn_ai_list, btn_ai_test, btn_ai_save, btn_ai_setup, btn_ai_back, cb_ai_mode, cb_ai_provider }) EnableWindow(h, !busy);
    EnableWindow(btn_ai_cancel, busy);
    EnableWindow(btn_ai_copy, !busy && answer);
    EnableWindow(btn_ai_export, !busy && answer);
    EnableWindow(edit_ai_question, question);

    std::wstring t;
    if (!ai_ready) { ai_badge_kind = 0; t = trw("ai.badge_none"); }
    else {
        const ai::UrlParts u = ai::parse_url(ai::normalize_base_url(ai_cfg.base_url));
        const std::string model = i18n::clip(ai_cfg.model.empty() ? tr("ai.no_model") : ai_cfg.model, 48, "...");
        if (u.valid && ai::is_loopback_host(u.host)) { ai_badge_kind = 1; t = trfw("ai.badge_local", { model }); }
        else {
            ai_badge_kind = 2;
            t = trfw(ai_cfg.strict_local_only ? "ai.badge_blocked" : "ai.badge_cloud", { i18n::clip(u.host, 48, "...") });
        }
    }
    SetWindowTextW(lbl_ai_badge, t.c_str());
    for (HWND h : { lbl_ai_badge, btn_ai_run, btn_ai_cancel, btn_ai_copy, btn_ai_export, btn_ai_setup, btn_ai_list, btn_ai_test, btn_ai_save, btn_ai_back }) InvalidateRect(h, NULL, TRUE);
}

void MainWindow::ai_say(const std::wstring& text, int kind) {
    HWND h = ai_setup_open ? lbl_ai_setup_status : lbl_ai_status;
    ai_status_kind = kind;
    if (window_text(h) != text) SetWindowTextW(h, text.c_str());
    InvalidateRect(h, NULL, TRUE);
}

// -------------------------------------------------------------
// Entering the section, language
// -------------------------------------------------------------

bool MainWindow::ai_has_report() const {
    if (GetWindowTextLengthW(hwndReportEdit) == 0) return false;
    for (const Step& s : report_steps) if (s.kind != StepKind::Start && s.kind != StepKind::Data) return true;
    return false;
}

void MainWindow::ai_enter() {
    if (!ai_loaded) {
        ai_loaded = true;
        ai_ready = ai::is_configured();
        ai_cfg = ai::load_config();
    }
    ai_update();
    if (!ai_job) ai_idle();
}

void MainWindow::ai_idle() {
    if (ai_setup_open) { ai_say(L"", 0); return; }
    if (!ai_ready) ai_say(trw("ai.first_use"), 0);
    else if (!ai_has_report()) ai_say(trw("ai.no_report"), 0);
    else {
        std::wstring rep = window_text(hwndReportEdit);
        const size_t n = i18n::text_width(narrow(rep)) - std::count(rep.begin(), rep.end(), L'\r');
        ai_say(trfw(n > (size_t)ai_cfg.context_chars ? "ai.ready_large" : "ai.ready", { std::to_string(n), std::to_string(ai_cfg.context_chars) }), 0);
    }
}

void MainWindow::ai_refresh_texts() {
    SendMessageW(edit_ai_context, EM_SETCUEBANNER, TRUE, (LPARAM)trw("ai.context_cue").c_str());
    SendMessageW(edit_ai_key, EM_SETCUEBANNER, TRUE, (LPARAM)trw("ai.key_cue").c_str());
    SendMessageW(edit_ai_key, EM_SETPASSWORDCHAR, ai_mask, 0);         // the button went back to "show"
    InvalidateRect(edit_ai_key, NULL, TRUE);
    ai_update();
    if (!ai_loaded || ai_job) return;
    ai_show_notes();
    ai_idle();
}

void MainWindow::ai_show_setup(bool open) {
    ai_setup_open = open;
    if (open) {
        ai_fill(ai_cfg);
        SetWindowTextW(btn_ai_show, trw("ai.show").c_str());
        SendMessageW(edit_ai_key, EM_SETPASSWORDCHAR, ai_mask, 0);
    } else SetWindowTextW(edit_ai_key, L"");
    ShowWindow(tab_panels[10], !open && current_tab == 10 ? SW_SHOW : SW_HIDE);
    ShowWindow(tab_panels[11], open && current_tab == 10 ? SW_SHOW : SW_HIDE);
    ai_update();
    ai_idle();
}

// -------------------------------------------------------------
// Configuration
// -------------------------------------------------------------

void MainWindow::ai_fill(const ai::AIConfig& c) {
    SendMessageW(cb_ai_provider, CB_SETCURSEL, (WPARAM)c.provider, 0);
    ai_key_host = ai::parse_url(ai::normalize_base_url(c.base_url)).host;
    SetWindowTextW(edit_ai_url, widen(c.base_url).c_str());
    SetWindowTextW(edit_ai_key, widen(c.api_key).c_str());
    SendMessageW(cb_ai_model, CB_RESETCONTENT, 0, 0);
    SetWindowTextW(cb_ai_model, widen(c.model).c_str());
    std::string t = ai::json_number(c.temperature);
    if (i18n::decimal_comma()) std::replace(t.begin(), t.end(), '.', ',');
    SetWindowTextW(edit_ai_temp, widen(t).c_str());
    SetWindowTextW(edit_ai_tokens, std::to_wstring(c.max_tokens).c_str());
    SetWindowTextW(edit_ai_timeout, std::to_wstring(c.timeout_sec).c_str());
    SetWindowTextW(edit_ai_chars, std::to_wstring(c.context_chars).c_str());
    SendMessageW(chk_ai_stream, BM_SETCHECK, c.use_streaming ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(chk_ai_strict, BM_SETCHECK, c.strict_local_only ? BST_CHECKED : BST_UNCHECKED, 0);
}

bool MainWindow::ai_read_fields(ai::AIConfig& c, std::string& error) const {
    auto text = [](HWND h) { return trimmed(narrow(window_text(h))); };
    auto whole = [&](HWND h, const char* name, int lo, int hi, int& v) {
        std::string s = text(h);
        auto r = std::from_chars(s.data(), s.data() + s.size(), v);
        if (s.empty() || r.ec != std::errc() || r.ptr != s.data() + s.size() || v < lo || v > hi) {
            if (error.empty()) error = trf("ai.bad_field", { tr(name), std::to_string(lo), std::to_string(hi) });
        }
    };
    int p = (int)SendMessageW(cb_ai_provider, CB_GETCURSEL, 0, 0);
    c.provider = p < 0 ? ai::Provider::CUSTOM : (ai::Provider)p;
    c.base_url = ai::normalize_base_url(text(edit_ai_url));
    c.api_key = text(edit_ai_key);
    c.model = text(cb_ai_model);
    std::string t = text(edit_ai_temp);
    std::replace(t.begin(), t.end(), ',', '.');
    auto r = std::from_chars(t.data(), t.data() + t.size(), c.temperature);
    if (t.empty() || r.ec != std::errc() || r.ptr != t.data() + t.size() || !(c.temperature >= 0 && c.temperature <= 2)) error = trf("ai.bad_field", { tr("ai.temperature"), "0", "2" });
    whole(edit_ai_tokens, "ai.max_tokens", 16, 200000, c.max_tokens);
    whole(edit_ai_timeout, "ai.timeout", 5, 3600, c.timeout_sec);
    whole(edit_ai_chars, "ai.context_chars", 2000, 1000000, c.context_chars);
    c.use_streaming = SendMessageW(chk_ai_stream, BM_GETCHECK, 0, 0) == BST_CHECKED;
    c.strict_local_only = SendMessageW(chk_ai_strict, BM_GETCHECK, 0, 0) == BST_CHECKED;
    if (error.empty() && !ai::parse_url(c.base_url).valid) error = tr("ai.err_address");
    return error.empty();
}

void MainWindow::ai_save() {
    ai::AIConfig c;
    std::string error;
    if (!ai_read_fields(c, error)) { ai_say(widen(error), 2); return; }
    if (ai::check_address(c) == ai::UrlCheck::KeyOverPlainHttp) {
        const ai::UrlParts u = ai::parse_url(c.base_url);
        ai_say(trfw("ai.err_plain_http", { u.host + ":" + std::to_string(u.port) }), 2);
        return;
    }
    if (!ai::save_config(c)) { ai_say(trw("ai.save_failed"), 2); return; }
    ai_cfg = c;
    ai_ready = true;
    ai_show_setup(false);
    set_status(trw("ai.saved"));
    InvalidateRect(hwndMain, NULL, FALSE);
}

// -------------------------------------------------------------
// Requests
// -------------------------------------------------------------

// Address rules and, for a server outside this computer, the consent asked once for each server and protocol
bool MainWindow::ai_allowed(const ai::AIConfig& c) {
    const ai::UrlParts u = ai::parse_url(ai::normalize_base_url(c.base_url));
    ai::AIResult r;
    r.address = u.host + ":" + std::to_string(u.port);
    switch (ai::check_address(c)) {
        case ai::UrlCheck::Invalid: r.error = ai::ErrorKind::InvalidAddress; break;
        case ai::UrlCheck::BlockedByLocalMode: r.error = ai::ErrorKind::BlockedByLocalMode; break;
        case ai::UrlCheck::KeyOverPlainHttp: r.error = ai::ErrorKind::KeyOverPlainHttp; break;
        case ai::UrlCheck::Ok: break;
    }
    if (!r.ok()) { ai_say(widen(ai::describe(r, c)), 2); return false; }
    if (ai::is_loopback_host(u.host) || ai::has_consent(ai::consent_server(u))) return true;
    if (MessageBoxW(hwndMain, trfw("ai.consent", { ai::consent_server(u) }).c_str(), trw("ai.consent_title").c_str(),
                    MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) {
        ai_say(trw("ai.not_sent"), 0);
        return false;
    }
    ai::add_consent(ai::consent_server(u));
    return true;
}

void MainWindow::ai_launch(std::shared_ptr<AiJob> job) {
    HWND window = hwndMain;
    try {
        ai_thread = std::thread([job, window] {
            try {
                if (job->task != AiTask::Chat) job->result = ai::fetch_models(job->cfg, job->cancel);
                else {
                    auto last = std::chrono::steady_clock::now() - std::chrono::seconds(1);
                    job->result = ai::send_chat_completion(job->cfg, job->prompt.system, job->prompt.user, [&](const std::string& s) {
                        if (s.empty()) { job->thinking = true; return; }
                        { std::lock_guard<std::mutex> g(job->lock); job->pending += s; }
                        auto now = std::chrono::steady_clock::now();
                        if (now - last < std::chrono::milliseconds(50)) return;      // the timer shows what stays behind
                        last = now;
                        PostMessageW(window, WM_AI_TEXT, 0, 0);
                    }, job->cancel);
                }
            } catch (...) {
                job->result = ai::AIResult();
                job->result.error = ai::ErrorKind::BadAnswer;
            }
            job->done = true;
            PostMessageW(window, WM_AI_DONE, 0, 0);
        });
    } catch (const std::exception&) {
        ai_say(trw("ai.no_thread"), 2);
        return;
    }
    ai_job = job;
    SetTimer(hwndMain, AI_TIMER, 200, NULL);
    ai_update();
    ai_tick();
}

void MainWindow::ai_query_models(bool test) {
    if (ai_job) return;
    auto job = std::make_shared<AiJob>();
    std::string error;
    if (!ai_read_fields(job->cfg, error)) { ai_say(widen(error), 2); return; }
    job->task = test ? AiTask::Test : AiTask::Models;
    if (ai_allowed(job->cfg)) ai_launch(job);
}

void MainWindow::ai_run() {
    if (ai_job || ai_setup_open) return;
    if (!ai_ready) { ai_show_setup(true); return; }
    if (!ai_has_report()) { ai_say(trw("ai.no_report"), 2); return; }
    auto job = std::make_shared<AiJob>();
    ai::PromptInput in;
    in.mode = (ai::PromptMode)SendMessageW(cb_ai_mode, CB_GETCURSEL, 0, 0);
    in.report = narrow(window_text(hwndReportEdit));
    in.context = trimmed(narrow(window_text(edit_ai_context)));
    in.question = trimmed(narrow(window_text(edit_ai_question)));
    in.max_chars = (size_t)ai_cfg.context_chars;
    if (in.mode == ai::PromptMode::Question && in.question.empty()) {
        ai_say(trw("ai.write_question"), 2);
        SetFocus(edit_ai_question);
        return;
    }
    if (ai_cfg.model.empty() && !ai::is_localhost_url(ai::normalize_base_url(ai_cfg.base_url))) { ai_say(trw("ai.choose_model"), 2); return; }
    if (!ai_allowed(ai_cfg)) return;
    job->cfg = ai_cfg;
    job->prompt = ai::build_prompt(in);
    job->sources = in.report + "\n" + in.context;
    if (in.mode == ai::PromptMode::Question) job->sources += "\n" + in.question;
    ai_last = AiLast();
    SetWindowTextW(edit_ai_answer, L"");
    ai_show_notes();
    ai_launch(job);
}

void MainWindow::ai_cancel() {
    if (!ai_job) return;
    ai_job->cancel.cancel();
    ai_say(trw("ai.cancelling"), 0);
}

// Text that arrived since the last time, at the end of the answer. Who scrolled up to read is left there
void MainWindow::ai_flush() {
    if (!ai_job) return;
    std::string s;
    { std::lock_guard<std::mutex> g(ai_job->lock); s.swap(ai_job->pending); }
    if (s.empty()) return;
    if (!ai_job->writing) { ai_job->writing = true; s.erase(0, s.find_first_not_of(" \r\n")); }
    SCROLLINFO si = { sizeof(si), SIF_ALL };
    GetScrollInfo(edit_ai_answer, SB_VERT, &si);
    const bool at_end = si.nPos + (int)si.nPage >= si.nMax;
    const int line = (int)SendMessageW(edit_ai_answer, EM_GETFIRSTVISIBLELINE, 0, 0);
    const int len = GetWindowTextLengthW(edit_ai_answer);
    if (!at_end) SendMessageW(edit_ai_answer, WM_SETREDRAW, FALSE, 0);
    SendMessageW(edit_ai_answer, EM_SETSEL, len, len);
    SendMessageW(edit_ai_answer, EM_REPLACESEL, FALSE, (LPARAM)crlf(s).c_str());
    if (!at_end) {
        SendMessageW(edit_ai_answer, EM_LINESCROLL, 0, line - (int)SendMessageW(edit_ai_answer, EM_GETFIRSTVISIBLELINE, 0, 0));
        SendMessageW(edit_ai_answer, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(edit_ai_answer, NULL, TRUE);
    }
}

void MainWindow::ai_tick() {
    if (!ai_job) { KillTimer(hwndMain, AI_TIMER); return; }
    if (ai_job->done) { ai_finish(); return; }
    ai_flush();
    if (ai_job->cancel.cancelled()) return;
    const int s = (int)std::chrono::duration<double>(std::chrono::steady_clock::now() - ai_job->start).count();
    ai_say(ai_job->task != AiTask::Chat ? trfw("ai.connecting", { std::to_string(s) })
         : trfw(ai_job->writing ? "ai.writing" : ai_job->thinking ? "ai.thinking" : "ai.reading", { std::to_string(s), std::to_string(ai_job->prompt.report_chars) }), 0);
}

void MainWindow::ai_finish() {
    if (!ai_job || !ai_job->done) return;
    ai_flush();
    KillTimer(hwndMain, AI_TIMER);
    if (ai_thread.joinable()) ai_thread.join();
    std::shared_ptr<AiJob> job;
    job.swap(ai_job);
    const ai::AIResult& r = job->result;
    char secs[32];
    snprintf(secs, sizeof(secs), "%.1f", r.seconds);
    if (i18n::decimal_comma()) for (char* c = secs; *c; ++c) if (*c == '.') *c = ',';

    if (job->task == AiTask::Chat) {
        ai_last.result = r;
        ai_last.cfg = job->cfg;
        ai_last.cfg.api_key.clear();
        ai_last.omitted = job->prompt.omitted_lines;
        ai_last.unknown = ai::unknown_numbers(r.text, job->sources);
        const std::wstring full = crlf(r.text);
        if (window_text(edit_ai_answer) != full) SetWindowTextW(edit_ai_answer, full.c_str());
        ai_update();
        ai_show_notes();
        if (r.ok()) ai_say(trfw("ai.done", { secs, std::to_string(job->prompt.report_chars) }), 0);
        else {                                // the message of the server, when there is one, goes to the notes
            const std::string m = ai::describe(r, job->cfg);
            ai_say(widen(m.substr(0, m.find('\n'))), r.error == ai::ErrorKind::Cancelled ? 0 : 2);
        }
        return;
    }
    ai_update();
    if (!r.ok()) { ai_say(widen(ai::describe(r, job->cfg)), r.error == ai::ErrorKind::Cancelled ? 0 : 2); return; }
    if (job->task == AiTask::Models) {
        std::vector<std::string> ids = r.models;
        std::sort(ids.begin(), ids.end());
        std::string current = trimmed(narrow(window_text(cb_ai_model)));
        SendMessageW(cb_ai_model, CB_RESETCONTENT, 0, 0);
        for (const auto& id : ids) SendMessageW(cb_ai_model, CB_ADDSTRING, 0, (LPARAM)widen(id).c_str());
        if (current.empty() && job->cfg.provider != ai::Provider::OPENROUTER)
            for (const auto& id : ids) if (id.find("embed") == std::string::npos) { current = id; break; }
        SetWindowTextW(cb_ai_model, widen(current).c_str());
        ai_say(ids.empty() ? trw("ai.models_none") : trfw("ai.models_found", { std::to_string(ids.size()) }), ids.empty() ? 2 : 1);
        return;
    }
    const std::string& m = job->cfg.model;
    const bool there = m.empty() || std::any_of(r.models.begin(), r.models.end(), [&](const std::string& id) { return id == m || id == "models/" + m || id == m + ":latest"; });
    std::wstring t = trfw("ai.test_ok", { secs, std::to_string(r.models.size()) });
    if (!there) t += L"\n" + trfw("ai.test_no_model", { i18n::clip(m, 60, "...") });
    ai_say(t, there ? 1 : 2);
}

std::string MainWindow::ai_notes() const {
    const ai::AIResult& r = ai_last.result;
    std::string n = r.server_message.empty() ? "" : trf("ai.server_said", { r.server_message });
    if (r.text.empty()) return n;
    auto add = [&](const std::string& s) { n += (n.empty() ? "" : "\n") + s; };
    if (!ai_last.unknown.empty()) {
        std::string list;
        for (size_t i = 0; i < ai_last.unknown.size() && i < 20; ++i) list += (i ? "; " : "") + ai_last.unknown[i];
        if (ai_last.unknown.size() > 20) list += "; ...";
        add(trf("ai.note_numbers", { list }));
    }
    if (r.finish_reason == "length") add(tr("ai.note_length"));
    else if (r.incomplete || !r.ok()) add(tr("ai.note_incomplete"));
    if (ai_last.omitted) add(trf("ai.note_omitted", { std::to_string(ai_last.omitted) }));
    if (r.maybe_cut) add(trf("ai.note_window", { std::to_string(r.prompt_tokens) }));
    return n;
}

void MainWindow::ai_show_notes() {
    std::string n = ai_notes();
    ai_notes_kind = n.empty() ? 0 : 2;
    if (n.empty() && ai_last.result.ok() && !ai_last.result.text.empty()) { ai_notes_kind = 1; n = tr("ai.note_checked"); }
    SetWindowTextW(edit_ai_notes, crlf(n).c_str());
    RECT rc;
    GetClientRect(tab_panels[10], &rc);
    resize_ai(rc.right, rc.bottom);
    InvalidateRect(edit_ai_notes, NULL, TRUE);
}

// The window is closing: the thread is told to stop and awaited before the controls go away
void MainWindow::ai_shutdown() {
    KillTimer(hwndMain, AI_TIMER);
    if (ai_job) ai_job->cancel.cancel();
    if (ai_thread.joinable()) ai_thread.join();
    ai_job.reset();
    if (!ai_cfg.api_key.empty()) SecureZeroMemory(&ai_cfg.api_key[0], ai_cfg.api_key.size());
}

// -------------------------------------------------------------
// Copy, export, commands
// -------------------------------------------------------------

void MainWindow::ai_copy() {
    const std::wstring t = crlf(ai_last.result.text);
    if (t.empty() || !OpenClipboard(hwndMain)) return;
    EmptyClipboard();
    if (HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, (t.size() + 1) * sizeof(wchar_t))) {
        memcpy(GlobalLock(mem), t.c_str(), (t.size() + 1) * sizeof(wchar_t));
        GlobalUnlock(mem);
        if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);
    }
    CloseClipboard();
    ai_say(trw("ai.copied"), 0);
}

std::string MainWindow::ai_export_text(bool markdown) const {
    const std::string h = markdown ? "# " : "", h2 = markdown ? "## " : "";
    std::string s = h + tr("ai.export_title") + "\n\n" + ai_last.result.text + "\n\n";
    const std::string notes = ai_notes();
    if (!notes.empty()) s += h2 + tr("ai.export_notes") + "\n\n" + notes + "\n\n";
    if (!ai_last.cfg.model.empty()) s += trf("ai.export_model", { ai_last.cfg.model }) + "\n";
    s += tr("ai.footer") + "\n";
    return narrow(crlf(s));
}

void MainWindow::ai_export() {
    if (ai_last.result.text.empty()) return;
    wchar_t file[1024] = L"";
    lstrcpynW(file, trw("ai.export_file").c_str(), 1024);
    std::wstring filter = trw("ai.export_filter");
    std::replace(filter.begin(), filter.end(), L'|', L'\0');
    filter += L'\0';
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwndMain;
    ofn.lpstrFilter = filter.c_str();
    ofn.lpstrFile = file;
    ofn.nMaxFile = 1024;
    ofn.lpstrDefExt = L"txt";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;
    std::wstring name = file;
    const bool md = name.size() > 3 && lstrcmpiW(name.c_str() + name.size() - 3, L".md") == 0;
    const std::string body = (md ? "" : "\xEF\xBB\xBF") + ai_export_text(md);
    HANDLE f = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD n = 0;
    const bool ok = f != INVALID_HANDLE_VALUE && WriteFile(f, body.data(), (DWORD)body.size(), &n, NULL) && n == body.size();
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    ai_say(trw(ok ? "ai.exported" : "ai.export_failed"), ok ? 0 : 2);
}

void MainWindow::ai_url_changed() {
    const std::string host = ai::parse_url(ai::normalize_base_url(narrow(window_text(edit_ai_url)))).host;
    if (host == ai_key_host) return;
    ai_key_host = host;
    if (GetWindowTextLengthW(edit_ai_key) == 0) return;
    SetWindowTextW(edit_ai_key, L"");
    ai_say(trw("ai.key_cleared"), 2);
}

bool MainWindow::ai_command(int id, int event) {
    if (id < ID_AI_MODE || id > ID_AI_BACK) return false;
    if (id == ID_AI_MODE) {
        if (event == CBN_SELCHANGE) { ai_update(); if (SendMessageW(cb_ai_mode, CB_GETCURSEL, 0, 0) == 3) SetFocus(edit_ai_question); }
        return true;
    }
    if (id == ID_AI_PROVIDER) {
        if (event != CBN_SELCHANGE) return true;
        ai::AIConfig c = ai_cfg;                       // address, model and key of this provider; the rest stays as typed
        std::string ignored;
        ai_read_fields(c, ignored);
        ai_fill(ai::load_provider(c, (ai::Provider)SendMessageW(cb_ai_provider, CB_GETCURSEL, 0, 0)));
        ai_say(L"", 0);
        return true;
    }
    if (id == ID_AI_URL && event == EN_CHANGE) ai_url_changed();
    if (event != BN_CLICKED) return true;
    switch (id) {
        case ID_AI_RUN: ai_run(); break;
        case ID_AI_CANCEL: ai_cancel(); break;
        case ID_AI_COPY: ai_copy(); break;
        case ID_AI_EXPORT: ai_export(); break;
        case ID_AI_SETUP: ai_show_setup(true); break;
        case ID_AI_BACK: ai_show_setup(false); break;
        case ID_AI_SAVE: ai_save(); break;
        case ID_AI_LIST: ai_query_models(false); break;
        case ID_AI_TEST: ai_query_models(true); break;
        case ID_AI_SHOW: {
            const bool masked = SendMessageW(edit_ai_key, EM_GETPASSWORDCHAR, 0, 0) != 0;
            SendMessageW(edit_ai_key, EM_SETPASSWORDCHAR, masked ? 0 : ai_mask, 0);
            SetWindowTextW(btn_ai_show, trw(masked ? "ai.hide" : "ai.show").c_str());
            InvalidateRect(edit_ai_key, NULL, TRUE);
            break;
        }
    }
    return true;
}

} // namespace ui
} // namespace datavance
