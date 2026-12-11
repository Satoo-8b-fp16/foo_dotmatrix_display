#include "stdafx.h"
#include "DotMatrixPanel.h"
#include "ConfigDialog.h"

namespace {
    // Unique identifier for this DUI element.
    const GUID guid_dotmatrix_display = {
        0x62f32b93, 0x34dd, 0x4eac,
        { 0xa7, 0x3f, 0x93, 0x7b, 0x0c, 0x44, 0x8d, 0x11 }
    };

    constexpr UINT_PTR kScrollTimerId = 1;
    constexpr UINT kScrollTimerMs = 15;

    constexpr UINT kMenuForceScroll = 1;
    constexpr UINT kMenuConfigure = 2;
}

dotmatrix_panel::dotmatrix_panel(
    ui_element_config::ptr config,
    ui_element_instance_callback::ptr callback
) :
    play_callback_impl_base(
        play_callback::flag_on_playback_new_track |
        play_callback::flag_on_playback_stop |
        play_callback::flag_on_playback_edited |
        play_callback::flag_on_playback_dynamic_info_track |
        play_callback::flag_on_playback_time
    ),
    m_callback(callback)
{
    set_configuration(config);
}

void dotmatrix_panel::initialize_window(HWND parent)
{
    WIN32_OP(Create(
        parent,
        nullptr,
        nullptr,
        WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
        0
    ) != nullptr);

    RECT client{};
    GetClientRect(&client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    m_renderer.SetSize(m_settings.verticalMode ? height : width,
        m_settings.verticalMode ? width : height);

    RefreshText(true);
}

HWND dotmatrix_panel::get_wnd()
{
    return m_hWnd;
}

ui_element_min_max_info dotmatrix_panel::get_min_max_info()
{
    // Let the Default UI layout and splitter handles determine panel size.
    ui_element_min_max_info info;
    return info;
}

GUID dotmatrix_panel::g_get_guid()
{
    return guid_dotmatrix_display;
}

GUID dotmatrix_panel::g_get_subclass()
{
    return ui_element_subclass_playback_information;
}

void dotmatrix_panel::g_get_name(pfc::string_base& out)
{
    out = "LED Dot Matrix Display";
}

const char* dotmatrix_panel::g_get_description()
{
    return "Displays the playing track as scrolling LED dot-matrix text.";
}

ui_element_config::ptr dotmatrix_panel::g_get_default_configuration()
{
    const std::vector<uint8_t> blob = settings_t().Serialize();
    return ui_element_config::g_create(g_get_guid(), blob.data(), blob.size());
}

void dotmatrix_panel::set_configuration(ui_element_config::ptr config)
{
    settings_t loaded;

    if (config.is_valid()) {
        if (!settings_t::Deserialize(config->get_data(), config->get_data_size(), loaded)) {
            loaded = settings_t();
        }
    }

    ApplySettings(loaded);
}

ui_element_config::ptr dotmatrix_panel::get_configuration()
{
    const std::vector<uint8_t> blob = m_settings.Serialize();
    return ui_element_config::g_create(g_get_guid(), blob.data(), blob.size());
}

void dotmatrix_panel::ApplySettings(const settings_t& settings)
{
    m_settings = settings;
    m_settings.Sanitize();

    CompileTitleFormat();
    m_renderer.SetSettings(m_settings);

    if (m_hWnd != nullptr) {
        RECT client{};
        GetClientRect(&client);
        const int width = client.right - client.left;
        const int height = client.bottom - client.top;
        m_renderer.SetSize(m_settings.verticalMode ? height : width,
            m_settings.verticalMode ? width : height);
        m_lastOffset = -1;
        RefreshText(true);
    } else {
        m_text = BuildDisplayText();
        m_renderer.SetText(m_text);
    }
}

void dotmatrix_panel::notify(
    const GUID& what,
    t_size,
    const void*,
    t_size
)
{
    if (what == ui_element_notify_colors_changed ||
        what == ui_element_notify_font_changed) {
        if (m_hWnd != nullptr) Invalidate(FALSE);
    }
}

void dotmatrix_panel::CompileTitleFormat()
{
    m_titleFormat.release();
    static_api_ptr_t<titleformat_compiler>()->compile_safe_ex(
        m_titleFormat,
        m_settings.titleFormat.c_str()
    );
}

std::wstring dotmatrix_panel::BuildDisplayText() const
{
    const std::wstring idle = Utf8ToWide(m_settings.idleText);

    if (!m_titleFormat.is_valid()) return idle;

    playback_control::ptr control = playback_control::get();
    if (!control->is_playing()) return idle;

    pfc::string8 formatted;
    if (!control->playback_format_title(
            nullptr, formatted, m_titleFormat, nullptr,
            playback_control::display_level_all)) {
        return idle;
    }

    return Utf8ToWide(std::string(formatted.get_ptr()));
}

void dotmatrix_panel::RefreshText(bool resetScroll)
{
    const std::wstring next = BuildDisplayText();

    if (next != m_text) {
        m_text = next;
        m_renderer.SetText(m_text);
        if (m_hWnd != nullptr) Invalidate(FALSE);
    }

    if (resetScroll) RestartScroll();
    UpdateAnimation();
}

void dotmatrix_panel::RestartScroll()
{
    m_scrollStartTick = GetTickCount64();
    m_lastOffset = -1;
    if (m_hWnd != nullptr) Invalidate(FALSE);
}

void dotmatrix_panel::UpdateAnimation()
{
    if (m_hWnd == nullptr) return;

    const int period = m_renderer.ScrollPeriod(m_settings.forceScroll);

    if (period > 0 && !m_timerRunning) {
        SetTimer(kScrollTimerId, kScrollTimerMs);
        m_timerRunning = true;
    } else if (period <= 0 && m_timerRunning) {
        KillTimer(kScrollTimerId);
        m_timerRunning = false;
        m_lastOffset = -1;
        Invalidate(FALSE);
    }
}

int dotmatrix_panel::ComputeScrollOffset(int period) const
{
    if (period <= 0) return 0;

    // One cycle = hold the text at its home position, then move it by exactly
    // one period (so it ends up where it started), then hold again.
    const double speed = static_cast<double>(m_settings.scrollSpeed);
    const double pauseMs = static_cast<double>(m_settings.scrollPauseMs);
    const double moveMs = static_cast<double>(period) * 1000.0 / speed;
    const double cycleMs = pauseMs + moveMs;

    const double elapsed = static_cast<double>(GetTickCount64() - m_scrollStartTick);
    const double inCycle = std::fmod(elapsed, cycleMs);

    if (inCycle < pauseMs) return 0;

    const int offset = static_cast<int>((inCycle - pauseMs) * speed / 1000.0);
    return std::clamp(offset, 0, period - 1);
}

void dotmatrix_panel::ResolveColors(COLORREF& dot, COLORREF& background) const
{
    if (m_settings.useTheme) {
        dot = m_callback->query_std_color(ui_color_text);
        background = m_callback->query_std_color(ui_color_background);
    } else {
        dot = m_settings.dotColor;
        background = m_settings.backgroundColor;
    }
}

void dotmatrix_panel::on_playback_new_track(metadb_handle_ptr)
{
    RefreshText(true);
}

void dotmatrix_panel::on_playback_stop(play_control::t_stop_reason)
{
    RefreshText(true);
}

void dotmatrix_panel::on_playback_edited(metadb_handle_ptr)
{
    RefreshText(false);
}

void dotmatrix_panel::on_playback_dynamic_info_track(const file_info&)
{
    RefreshText(false);
}

void dotmatrix_panel::on_playback_time(double)
{
    // Lets title-format fields such as %playback_time% stay live. The text is
    // only replaced when it actually changed, and the scroll position is kept.
    RefreshText(false);
}

BOOL dotmatrix_panel::OnEraseBackground(CDCHandle)
{
    // The whole client area is painted in OnPaint to avoid flicker.
    return TRUE;
}

void dotmatrix_panel::OnSize(UINT, CSize size)
{
    m_renderer.SetSize(m_settings.verticalMode ? size.cy : size.cx,
        m_settings.verticalMode ? size.cx : size.cy);
    m_lastOffset = -1;
    UpdateAnimation();
    Invalidate(FALSE);
}

void dotmatrix_panel::OnTimer(UINT_PTR timerId)
{
    if (timerId != kScrollTimerId) return;

    const int period = m_renderer.ScrollPeriod(m_settings.forceScroll);
    if (period <= 0) {
        UpdateAnimation();
        return;
    }

    const int offset = ComputeScrollOffset(period);
    if (offset != m_lastOffset) {
        m_lastOffset = offset;
        Invalidate(FALSE);
        UpdateWindow();
    }
}

void dotmatrix_panel::OnDestroy()
{
    if (m_timerRunning) {
        KillTimer(kScrollTimerId);
        m_timerRunning = false;
    }
    SetMsgHandled(FALSE);
}

void dotmatrix_panel::OnContextMenu(CWindow, CPoint point)
{
    if (point.x == -1 && point.y == -1) {
        GetCursorPos(&point);
    }

    HMENU menu = CreatePopupMenu();
    if (menu == nullptr) return;

    AppendMenuW(
        menu,
        MF_STRING | (m_settings.forceScroll ? MF_CHECKED : 0),
        kMenuForceScroll,
        L"Force scrolling"
    );
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kMenuConfigure, L"Configure...");

    const int command = TrackPopupMenu(
        menu,
        TPM_RETURNCMD | TPM_RIGHTBUTTON,
        point.x,
        point.y,
        0,
        m_hWnd,
        nullptr
    );

    DestroyMenu(menu);

    if (command == static_cast<int>(kMenuForceScroll)) {
        settings_t updated = m_settings;
        updated.forceScroll = !updated.forceScroll;
        ApplySettings(updated);
    } else if (command == static_cast<int>(kMenuConfigure)) {
        CConfigDialog dialog(*this);
        dialog.DoModal(m_hWnd);
    }
}

void dotmatrix_panel::OnPaint(CDCHandle)
{
    CPaintDC paintDC(m_hWnd);

    RECT client{};
    GetClientRect(&client);

    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) return;

    COLORREF dot = 0;
    COLORREF background = 0;
    ResolveColors(dot, background);

    m_renderer.SetSize(m_settings.verticalMode ? height : width,
        m_settings.verticalMode ? width : height);
    m_renderer.SetColors(dot, background);

    const int period = m_renderer.ScrollPeriod(m_settings.forceScroll);
    const int offset = ComputeScrollOffset(period);
    m_lastOffset = offset;

    m_renderer.Render(paintDC, offset, period);
}

// Register the element with the foobar2000 Default User Interface.
namespace {
    using dotmatrix_element_impl = ui_element_impl<dotmatrix_panel>;
    static service_factory_single_t<dotmatrix_element_impl> g_dotmatrix_element_factory;
}
