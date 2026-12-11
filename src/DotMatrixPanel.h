#pragma once

#include "stdafx.h"
#include "Settings.h"
#include "DotRenderer.h"

class dotmatrix_panel :
    public ui_element_instance,
    public CWindowImpl<dotmatrix_panel>,
    private play_callback_impl_base
{
public:
    DECLARE_WND_CLASS_EX(
        TEXT("{A91D4B2B-5EA4-43DB-9D9B-65C60B4C6E11}"),
        CS_HREDRAW | CS_VREDRAW,
        COLOR_WINDOW
    );

    dotmatrix_panel(ui_element_config::ptr config, ui_element_instance_callback::ptr callback);
    ~dotmatrix_panel() = default;

    void initialize_window(HWND parent);
    HWND get_wnd() override;
    ui_element_min_max_info get_min_max_info() override;

    void set_configuration(ui_element_config::ptr config) override;
    ui_element_config::ptr get_configuration() override;

    static GUID g_get_guid();
    static GUID g_get_subclass();
    static void g_get_name(pfc::string_base& out);
    static const char* g_get_description();
    static ui_element_config::ptr g_get_default_configuration();

    void notify(const GUID& what, t_size param1, const void* param2, t_size param2Size) override;

    // Used by the settings dialog.
    const settings_t& GetSettings() const { return m_settings; }
    void ApplySettings(const settings_t& settings);

    BEGIN_MSG_MAP_EX(dotmatrix_panel)
        MSG_WM_PAINT(OnPaint)
        MSG_WM_ERASEBKGND(OnEraseBackground)
        MSG_WM_SIZE(OnSize)
        MSG_WM_TIMER(OnTimer)
        MSG_WM_DESTROY(OnDestroy)
        MSG_WM_CONTEXTMENU(OnContextMenu)
    END_MSG_MAP()

private:
    void CompileTitleFormat();
    std::wstring BuildDisplayText() const;
    void RefreshText(bool resetScroll);
    void RestartScroll();
    void UpdateAnimation();
    int ComputeScrollOffset(int period) const;
    void ResolveColors(COLORREF& dot, COLORREF& background) const;

    void OnPaint(CDCHandle dc);
    BOOL OnEraseBackground(CDCHandle dc);
    void OnSize(UINT type, CSize size);
    void OnTimer(UINT_PTR timerId);
    void OnDestroy();
    void OnContextMenu(CWindow wnd, CPoint point);

    void on_playback_new_track(metadb_handle_ptr track) override;
    void on_playback_stop(play_control::t_stop_reason reason) override;
    void on_playback_edited(metadb_handle_ptr track) override;
    void on_playback_dynamic_info_track(const file_info& info) override;
    void on_playback_time(double time) override;

    const ui_element_instance_callback::ptr m_callback;
    service_ptr_t<titleformat_object> m_titleFormat;

    settings_t m_settings;
    DotRenderer m_renderer;

    std::wstring m_text;
    bool m_timerRunning = false;
    ULONGLONG m_scrollStartTick = 0;
    int m_lastOffset = -1;
};
