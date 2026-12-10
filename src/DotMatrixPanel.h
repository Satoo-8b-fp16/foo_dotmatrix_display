#pragma once

#include "stdafx.h"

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

    BEGIN_MSG_MAP_EX(dotmatrix_panel)
        MSG_WM_PAINT(OnPaint)
        MSG_WM_ERASEBKGND(OnEraseBackground)
        MSG_WM_TIMER(OnTimer)
        MSG_WM_CONTEXTMENU(OnContextMenu)
    END_MSG_MAP()

private:
    struct config_t {
        uint32_t version = 1;
        uint32_t forceScroll = 0;
    };

    void RefreshFromCurrentTrack();
    void RefreshFromTrack(metadb_handle_ptr track);
    void SetDisplayText(const wchar_t* text);
    void OnPaint(CDCHandle dc);
    BOOL OnEraseBackground(CDCHandle dc);
    void OnTimer(UINT_PTR timerId);
    void OnContextMenu(CWindow wnd, CPoint point);

    void on_playback_new_track(metadb_handle_ptr track) override;
    void on_playback_stop(play_control::t_stop_reason reason) override;
    void on_playback_edited(metadb_handle_ptr track) override;
    void on_playback_dynamic_info_track(const file_info& info) override;

    const ui_element_instance_callback::ptr m_callback;
    service_ptr_t<titleformat_object> m_titleFormat;
    std::wstring m_text = L"Nothing playing";
    bool m_forceScroll = false;
    int m_scrollOffset = 0;
    int m_lastTextWidth = 0;
};
