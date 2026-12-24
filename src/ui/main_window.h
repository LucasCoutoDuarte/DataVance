#pragma once

#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include "../core/anova.h"
#include "../core/mean_tests.h"
#include "../core/regression.h"
#include "../core/nonparametric.h"
#include "../core/normality.h"
#include "../core/descriptive.h"
#include "../core/multivariate.h"
#include "../data/file_io.h"
#include "../data/rio.h"
#include "chart_renderer.h"
#include "../core/field_layout.h"
#include "../core/i18n.h"
#include "../core/ai_client.h"
#include <functional>
#include <map>
#include <memory>
#include <thread>

namespace datavance {
namespace ui {

// Fluent theme palette (resolved for light or dark mode)
struct Theme {
    bool dark = false;
    COLORREF bg;            // window base
    COLORREF card;          // card surface
    COLORREF card_border;   // 1px card stroke
    COLORREF text;          // primary text
    COLORREF text2;         // secondary text
    COLORREF accent;        // brand accent (indicator, focus)
    COLORREF accent_fill;   // primary button fill
    COLORREF accent_hover;
    COLORREF accent_press;
    COLORREF on_accent;     // text on primary button
    COLORREF nav_hover;
    COLORREF nav_selected;
    COLORREF btn_fill;      // secondary button
    COLORREF btn_hover;
    COLORREF btn_press;
    COLORREF btn_border;
    COLORREF field;         // edit / list background
};

// A child control positioned in 96-DPI design units relative to its parent
struct LayoutItem {
    HWND hwnd;
    int x, y, w, h;
    int font_role; // 0 body, 1 body strong, 2 title, 3 caption, 4 mono
};

class MainWindow {
public:
    static MainWindow& instance();

    bool create(HINSTANCE hInstance, int nCmdShow);
    int run();

    HWND get_hwnd() const { return hwndMain; }
    LRESULT handle_message(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

    // Shared with custom child window procedures
    const Theme& theme() const { return th; }
    int S(int v) const { return MulDiv(v, dpi, 96); }
    HFONT font_for_role(int role) const;
    HFONT icon_font() const { return hFontIconSmall; }
    void paint_status(HDC hdc, const RECT& rc);
    std::wstring status_text;
    void set_status(const std::wstring& text);
    void run_current_tab();

private:
    MainWindow();
    ~MainWindow();

    void create_controls();
    void resize_controls(int width, int height);
    void setup_fonts();
    void destroy_fonts();
    void apply_theme();
    void apply_fonts();
    void paint_main(HDC hdc, const RECT& client);
    int nav_hit_test(int x, int y) const;
    RECT nav_item_rect(int index) const;

    // Navigation and tab switching
    void switch_tab(int tab_index);

    // Analysis runners
    void on_run_anova();
    void on_run_mean_test();
    void on_run_regression();
    void on_run_correlation();
    void on_run_nonparametric();
    void on_run_descriptive_normality(int which); // 0 descritiva, 1 Shapiro-Wilk, 2 Lilliefors
    void on_run_multivariate();
    void on_run_ahp_example();
    void on_run_correlation_matrix();

    // Data & Rio operations
    void on_open_file();
    void on_save_file();
    void on_paste_clipboard();
    void on_import_url();
    bool confirm_r_files(const std::vector<std::string>& files);      // false: the user chose not to open them
    void on_convert_file();
    void on_show_file_info();
    void on_sync_to_dashboard();
    void on_apply_transform();
    void on_load_demo(int demo_index);
    void create_manual(HWND panel);
    void fill_manual_list(const std::wstring& query);
    void show_manual_topic(int index);
    void highlight_manual_words();
    void on_manual_select();
    void open_manual_for_screen();
    void on_manual_example();
    // Croqui e sorteio (randomized field layout)
    void on_generate_layout(bool new_seed);
    void on_run_contrasts();
    void on_plan_replications();
    void on_layout_to_data();
    void update_layout_labels();
    void load_dataset_into_dashboard(const data::rio::RioDataset& ds);
    void update_rio_status_ui();
    void update_data_summary();
    void update_design_labels();
    void show_input_error(const std::string& msg);
    static int demo_index_for_design(int design_idx);
    static std::string dataset_to_text(const data::rio::RioDataset& ds);
    int card1_height(int client_h) const;

    // Export operations
    void on_copy_report();
    void on_save_report_txt();
    void on_export_report_html();
    void on_export_report_docx();

    // Chart export operations
    void on_export_chart_dialog(ChartExportFormat default_format = ChartExportFormat::PNG);
    void on_copy_chart_to_clipboard();
    void update_chart_info();
    void sync_bar_options();

    // AI assistant (ai_panel.cpp)
    enum class AiTask { Chat, Models, Test };
    struct AiJob;
    struct AiLast { ai::AIResult result; ai::AIConfig cfg; std::vector<std::string> unknown; int omitted = 0; };
    static const UINT WM_AI_TEXT = WM_APP + 1, WM_AI_DONE = WM_APP + 2;
    void create_ai(HWND panel, HWND setup);
    void resize_ai(int width, int height);
    void ai_enter();                             // the user opened the section: reads the configuration once
    void ai_update();
    void ai_idle();
    void ai_say(const std::wstring& text, int kind);          // 0 neutral, 1 good, 2 attention
    void ai_refresh_texts();
    void ai_show_setup(bool open);
    void ai_fill(const ai::AIConfig& c);
    bool ai_read_fields(ai::AIConfig& c, std::string& error) const;
    void ai_save();
    bool ai_has_report() const;
    bool ai_allowed(const ai::AIConfig& c);
    void ai_launch(std::shared_ptr<AiJob> job);
    void ai_query_models(bool test);
    void ai_run();
    void ai_cancel();
    void ai_flush();
    void ai_tick();
    void ai_finish();
    void ai_shutdown();
    std::string ai_notes() const;
    void ai_show_notes();
    void ai_copy();
    std::string ai_export_text(bool markdown) const;
    void ai_export();
    void ai_url_changed();                       // another server: the key typed for the previous one is erased
    bool ai_command(int id, int event);
    COLORREF ai_color(int kind) const;
    HBRUSH ai_paint(HWND control, HDC dc) const;              // NULL: painted as the other controls

    // Language
    void RefreshAllUITexts();                    // rewrites every visible text in the current language
    void change_language(i18n::Language lang);   // selector: saves the choice, refreshes the texts, redoes the report
    void show_start_report();

    // Everything an analysis reads from the window. The steps that wrote the open report (and the last one of each
    // kind, which feeds the charts) are kept, so that a language change can redo them without the user's help.
    enum class SampleKind { None, Demo, Manual };
    struct InputState {
        bool auto_ylabel = false;     // the Y label is the one the program filled in
        std::map<HWND, std::wstring> edits;
        std::map<HWND, int> combos;
        SampleKind sample = SampleKind::None;    // data = untouched example (reloaded in the new language)
        int sample_index = 0;
    };
    enum class StepKind { Start, Data, Anova, MeanTest, Contrasts, Plan, Regression, Correlation, NonParametric, Descriptive,
                          Multivariate, CorrMatrix, Ahp, Layout };
    struct Step { StepKind kind; std::function<void()> run; InputState state; int seq = 0; };
    class StepScope {                            // opened by each handler; append_report() records the step
    public:
        StepScope(MainWindow& w, StepKind kind, std::function<void()> run);
        ~StepScope();
    private:
        MainWindow& win;
        Step step;
        bool owner;
    };
    InputState capture_state() const;
    void restore_state(const InputState& s);
    void replay_steps();
    static std::wstring window_text(HWND h);
    std::wstring sample_text(SampleKind kind, int index) const;
    void load_sample(SampleKind kind, int index);
    bool sample_is_untouched() const;

    std::vector<Step> report_steps;
    std::map<StepKind, Step> last_steps;
    Step* current_step = nullptr;
    int step_seq = 0;
    bool replaying = false, replay_silent = false;
    SampleKind sample_kind = SampleKind::None;
    int sample_index = 0;
    std::wstring sample_loaded;                  // text of the example as it was put in the editor

    struct TextBinding { HWND hwnd; const char* key; };
    struct ComboBinding { HWND hwnd; std::vector<const char*> keys; };
    std::vector<TextBinding> text_bindings;      // labels and buttons
    std::vector<TextBinding> default_texts;      // edits that start with a translated text (kept if the user changed it)
    std::vector<ComboBinding> combo_bindings;
    i18n::Language ui_language = i18n::Language::PT_BR;   // language the controls are showing
    HWND cb_language = NULL;

    // Append to report viewer
    void append_report(const std::string& text, bool clear_first = false);

    // Control factories (register into the layout table)
    HWND add_label(HWND parent, const char* key, int x, int y, int w, int h, int role = 0);
    HWND add_button(HWND parent, const char* key, int id, int x, int y, int w, int h, bool primary, wchar_t icon);
    HWND add_combo(HWND parent, int id, int x, int y, int w, std::initializer_list<const char*> items, int sel);
    HWND add_edit(HWND parent, int id, const wchar_t* text, int x, int y, int w);

    // Member handles
    HINSTANCE hInst = NULL;
    HWND hwndMain = NULL;
    HWND hwndReportEdit = NULL;
    HWND hwndChartPanel = NULL;
    HWND hwndStatusBar = NULL;

    // Sub-panel control handles
    std::vector<HWND> tab_panels;
    std::vector<LayoutItem> layout_items;
    std::vector<HWND> combos;
    std::vector<HWND> edits;
    std::vector<HWND> hint_labels;   // wrap to the panel width on resize
    int current_tab = 0;
    int nav_hover = -1;
    bool tracking_mouse = false;
    int dpi = 96;
    Theme th;

    // Controls for Tab 0: ANOVA
    HWND cb_design_type = NULL;
    HWND edit_anova_trats = NULL;
    HWND edit_anova_reps = NULL;
    HWND edit_anova_blocks = NULL;
    HWND cb_anova_mean_test = NULL;
    HWND cb_anova_alpha = NULL;
    HWND cb_anova_regression = NULL;
    HWND btn_run_anova = NULL;
    HWND btn_demo_anova = NULL;
    HWND lbl_anova_f1 = NULL;
    HWND lbl_anova_f2 = NULL;
    HWND lbl_anova_f3 = NULL;
    HWND lbl_anova_hint = NULL;
    HWND cb_layout_design = NULL, edit_layout_a = NULL, edit_layout_b = NULL, edit_layout_reps = NULL;
    HWND edit_layout_seed = NULL, edit_layout_cols = NULL, lbl_layout_a = NULL, lbl_layout_b = NULL;
    HWND lbl_layout_reps = NULL, lbl_layout_hint = NULL, btn_layout_run = NULL, btn_layout_new = NULL, btn_layout_send = NULL;

    // Controls for Tab 1: Mean Tests
    HWND cb_mean_test_type = NULL;
    HWND cb_mean_test_alpha = NULL;
    HWND edit_control_index = NULL;
    HWND edit_contrasts = NULL;
    HWND edit_plan_delta = NULL;
    HWND cb_plan_power = NULL;
    HWND btn_run_mean_test = NULL;

    // Controls for Tab 2: Regression
    HWND cb_reg_degree = NULL;
    HWND btn_run_reg = NULL;
    HWND btn_run_corr = NULL;

    // Controls for Tab 3: Nonparametric
    HWND cb_nonparam_type = NULL;
    HWND btn_run_nonparam = NULL;
    HWND edit_np_groups = NULL;
    HWND lbl_np_hint = NULL;

    // Controls for Tab 4: Descriptive & Normality
    HWND btn_run_descriptive = NULL;
    HWND btn_run_shapiro = NULL;
    HWND btn_run_ks = NULL;

    // Controls for Tab 5: Multivariate
    HWND cb_pca_type = NULL;
    HWND btn_run_pca = NULL;
    HWND btn_run_ahp = NULL;
    HWND btn_run_corr_matrix = NULL, cb_corr_method = NULL, cb_corr_adjust = NULL;

    // Controls for Tab 6: Data Grid / Editor & Rio Engine
    HWND edit_data_input = NULL;
    HWND cb_transform_type = NULL;
    HWND btn_apply_transform = NULL;
    HWND btn_paste_data = NULL;
    HWND btn_open_data = NULL;
    HWND btn_save_data = NULL;
    HWND btn_import_url = NULL;
    HWND btn_rio_convert = NULL;
    HWND btn_rio_info = NULL;
    HWND btn_sync_dashboard = NULL;
    HWND lbl_rio_status = NULL;
    HWND lbl_data_summary = NULL;

    // Controls for Tab 7: Charts
    HWND cb_chart_type = NULL;
    HWND btn_export_chart = NULL;
    HWND btn_export_png = NULL;
    HWND btn_export_jpeg = NULL;
    HWND btn_export_svg = NULL;
    HWND btn_export_pdf = NULL;
    HWND btn_copy_chart = NULL;
    HWND lbl_chart_info = NULL;
    HWND cb_bar_error = NULL, cb_bar_order = NULL, cb_bar_palette = NULL, cb_bar_labels = NULL;
    HWND edit_bar_ylabel = NULL, edit_bar_title = NULL;
    std::wstring bar_auto_ylabel;
    ChartType active_chart_type = ChartType::None;

    // Controls for Tab 9: Manual
    HWND edit_help_text = NULL;
    HWND edit_manual_search = NULL, list_manual = NULL, btn_manual_example = NULL, lbl_manual_action = NULL;
    bool manual_rich = false;
    int manual_topic = 0, manual_list_pos = 0;
    std::wstring manual_query;
    HICON hLogoLarge = NULL;
    HICON hLogoNav = NULL;

    // Controls and state for Tab 10: AI assistant
    HWND lbl_ai_badge = NULL, btn_ai_setup = NULL, cb_ai_mode = NULL, edit_ai_context = NULL, edit_ai_question = NULL;
    HWND btn_ai_run = NULL, btn_ai_cancel = NULL, btn_ai_copy = NULL, btn_ai_export = NULL, lbl_ai_status = NULL;
    HWND edit_ai_answer = NULL, edit_ai_notes = NULL, lbl_ai_footer = NULL;
    HWND cb_ai_provider = NULL, edit_ai_url = NULL, edit_ai_key = NULL, btn_ai_show = NULL, cb_ai_model = NULL, btn_ai_list = NULL;
    HWND edit_ai_temp = NULL, edit_ai_tokens = NULL, edit_ai_timeout = NULL, edit_ai_chars = NULL, chk_ai_stream = NULL, chk_ai_strict = NULL;
    HWND btn_ai_save = NULL, btn_ai_test = NULL, btn_ai_back = NULL, lbl_ai_setup_status = NULL, lbl_ai_strict_hint = NULL;
    wchar_t ai_mask = L'*';
    int ai_badge_kind = 0, ai_status_kind = 0, ai_notes_kind = 0;
    bool ai_loaded = false, ai_ready = false, ai_setup_open = false;
    ai::AIConfig ai_cfg;
    std::string ai_key_host;                     // server the key in the field belongs to
    AiLast ai_last;
    std::shared_ptr<AiJob> ai_job;               // the request that is running
    std::thread ai_thread;

    // Report toolbar buttons
    HWND btn_ai_report = NULL;
    HWND btn_copy_report = NULL;
    HWND btn_save_report_txt = NULL;
    HWND btn_export_report_html = NULL;
    HWND btn_export_report_docx = NULL;
    HWND btn_clear_report = NULL;

    // Fonts
    HFONT hFontUI = NULL;
    HFONT hFontUIStrong = NULL;
    HFONT hFontTitle = NULL;
    HFONT hFontCaption = NULL;
    HFONT hFontMono = NULL;
    HFONT hFontIcon = NULL;
    HFONT hFontIconSmall = NULL;

    // Brushes for WM_CTLCOLOR*
    HBRUSH brBg = NULL;
    HBRUSH brCard = NULL;
    HBRUSH brField = NULL;

    // Active analysis results
    core::AnovaResult last_anova_res;
    core::layout::FieldLayout last_layout;
    core::RegressionResult last_reg_res;
    core::PcaResult last_pca_res;
    std::vector<double> last_x_data;
    std::vector<double> last_y_data;
    data::DataMatrix active_dataset;
    data::rio::RioDataset active_rio_dataset;
};

} // namespace ui
} // namespace datavance
