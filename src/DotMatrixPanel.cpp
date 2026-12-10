#include "stdafx.h"
#include "DotMatrixPanel.h"

namespace {
    // Unique identifier for this DUI element.
    const GUID guid_dotmatrix_display = {
        0x62f32b93, 0x34dd, 0x4eac,
        { 0xa7, 0x3f, 0x93, 0x7b, 0x0c, 0x44, 0x8d, 0x11 }
    };

    constexpr UINT_PTR kScrollTimerId = 1;
    constexpr UINT kScrollTimerMs = 35;
    constexpr int kDotSize = 2;
    constexpr int kDotPitchX = 3;
    constexpr int kDotPitchY = 3;
    constexpr int kMaximumRenderWidth = 32768;
}

dotmatrix_panel::dotmatrix_panel(
    ui_element_config::ptr config,
    ui_element_instance_callback::ptr callback
) :
    play_callback_impl_base(
        play_callback::flag_on_playback_new_track |
        play_callback::flag_on_playback_stop |
        play_callback::flag_on_playback_edited |
        play_callback::flag_on_playback_dynamic_info_track
    ),
    m_callback(callback)
{
    set_configuration(config);

    static_api_ptr_t<titleformat_compiler>()->compile_safe_ex(
        m_titleFormat,
        "%artist% - %title%"
    );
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

    RefreshFromCurrentTrack();
    SetTimer(kScrollTimerId, kScrollTimerMs);
}

HWND dotmatrix_panel::get_wnd()
{
    return m_hWnd;
}

ui_element_min_max_info dotmatrix_panel::get_min_max_info()
{
    ui_element_min_max_info info;
    info.m_min_height = 10;
    info.m_max_height = 60;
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
    const config_t config{};
    return ui_element_config::g_create(g_get_guid(), &config, sizeof(config));
}

void dotmatrix_panel::set_configuration(ui_element_config::ptr config)
{
    m_forceScroll = false;

    if (config.is_valid() && config->get_data_size() == sizeof(config_t)) {
        config_t stored{};
        std::memcpy(&stored, config->get_data(), sizeof(stored));

        if (stored.version == 1) {
            m_forceScroll = stored.forceScroll != 0;
        }
    }

    m_scrollOffset = 0;
    if (m_hWnd != nullptr) Invalidate();
}

ui_element_config::ptr dotmatrix_panel::get_configuration()
{
    config_t config{};
    config.forceScroll = m_forceScroll ? 1u : 0u;

    return ui_element_config::g_create(g_get_guid(), &config, sizeof(config));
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
        if (m_hWnd != nullptr) Invalidate();
    }
}

void dotmatrix_panel::RefreshFromCurrentTrack()
{
    metadb_handle_ptr track;
    if (playback_control::get()->get_now_playing(track)) {
        RefreshFromTrack(track);
    } else {
        SetDisplayText(L"Nothing playing");
    }
}

void dotmatrix_panel::RefreshFromTrack(metadb_handle_ptr track)
{
    if (!track.is_valid() || !m_titleFormat.is_valid()) {
        SetDisplayText(L"Nothing playing");
        return;
    }

    pfc::string8 formatted;
    track->format_title(nullptr, formatted, m_titleFormat, nullptr);

    if (formatted.is_empty()) {
        SetDisplayText(L"Unknown track");
        return;
    }

    const pfc::stringcvt::string_wide_from_utf8 wide(formatted.get_ptr());
    SetDisplayText(wide.get_ptr());
}

void dotmatrix_panel::SetDisplayText(const wchar_t* text)
{
    const std::wstring next = (text != nullptr) ? text : L"";

    if (next != m_text) {
        m_text = next;
        m_scrollOffset = 0;
        if (m_hWnd != nullptr) Invalidate();
    }
}

void dotmatrix_panel::on_playback_new_track(metadb_handle_ptr track)
{
    RefreshFromTrack(track);
}

void dotmatrix_panel::on_playback_stop(play_control::t_stop_reason)
{
    SetDisplayText(L"Nothing playing");
}

void dotmatrix_panel::on_playback_edited(metadb_handle_ptr track)
{
    RefreshFromTrack(track);
}

void dotmatrix_panel::on_playback_dynamic_info_track(const file_info&)
{
    RefreshFromCurrentTrack();
}

BOOL dotmatrix_panel::OnEraseBackground(CDCHandle)
{
    // The background is painted in OnPaint to avoid flicker.
    return TRUE;
}

void dotmatrix_panel::OnTimer(UINT_PTR timerId)
{
    if (timerId != kScrollTimerId) return;

    RECT client{};
    GetClientRect(&client);
    const int clientWidth = client.right - client.left;

    if (m_forceScroll || m_lastTextWidth > clientWidth) {
        ++m_scrollOffset;
        if (m_scrollOffset > m_lastTextWidth + clientWidth) {
            m_scrollOffset = 0;
        }
        Invalidate(FALSE);
    } else if (m_scrollOffset != 0) {
        m_scrollOffset = 0;
        Invalidate(FALSE);
    }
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
        MF_STRING | (m_forceScroll ? MF_CHECKED : 0),
        1,
        L"Force scrolling"
    );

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

    if (command == 1) {
        m_forceScroll = !m_forceScroll;
        m_scrollOffset = 0;
        Invalidate(FALSE);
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

    const COLORREF background = m_callback->query_std_color(ui_color_background);
    const COLORREF foreground = m_callback->query_std_color(ui_color_text);

    HBRUSH backgroundBrush = CreateSolidBrush(background);
    if (backgroundBrush != nullptr) {
        FillRect(paintDC, &client, backgroundBrush);
        DeleteObject(backgroundBrush);
    }

    if (m_text.empty()) return;

    // Render the title-format text to a small top-down 32-bit bitmap.
    // The bitmap is then sampled into a grid of individually drawn dots.
    HDC memoryDC = CreateCompatibleDC(paintDC);
    if (memoryDC == nullptr) return;

    const int fontHeight = std::max(9, std::min(18, height - 4));
    HFONT font = CreateFontW(
        -fontHeight, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas"
    );

    if (font == nullptr) {
        DeleteDC(memoryDC);
        return;
    }

    HGDIOBJ oldFont = SelectObject(memoryDC, font);

    SIZE textSize{};
    GetTextExtentPoint32W(
        memoryDC,
        m_text.c_str(),
        static_cast<int>(m_text.size()),
        &textSize
    );

    const int measuredTextWidth = static_cast<int>(textSize.cx);
    const int bitmapWidth = std::max(
        1,
        std::min(kMaximumRenderWidth, measuredTextWidth + 4)
    );
    const int bitmapHeight = std::max(1, fontHeight + 4);

    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = bitmapWidth;
    bitmapInfo.bmiHeader.biHeight = -bitmapHeight; // Top-down DIB.
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    void* pixelData = nullptr;
    HBITMAP bitmap = CreateDIBSection(
        memoryDC,
        &bitmapInfo,
        DIB_RGB_COLORS,
        &pixelData,
        nullptr,
        0
    );

    if (bitmap == nullptr || pixelData == nullptr) {
        if (bitmap != nullptr) DeleteObject(bitmap);
        SelectObject(memoryDC, oldFont);
        DeleteObject(font);
        DeleteDC(memoryDC);
        return;
    }

    HGDIOBJ oldBitmap = SelectObject(memoryDC, bitmap);
    std::memset(pixelData, 0, static_cast<size_t>(bitmapWidth) * bitmapHeight * 4);

    SetBkMode(memoryDC, TRANSPARENT);
    SetTextColor(memoryDC, RGB(255, 255, 255));

    const int textY = std::max(0, (bitmapHeight - fontHeight) / 2);
    TextOutW(
        memoryDC,
        1,
        textY,
        m_text.c_str(),
        static_cast<int>(m_text.size())
    );

    const auto* pixels = static_cast<const unsigned char*>(pixelData);
    const int textWidth = std::min(bitmapWidth, measuredTextWidth + 2);
    m_lastTextWidth = textWidth;

    const int scroll = (m_forceScroll || textWidth > width) ? m_scrollOffset : 0;
    const int verticalDots = std::max(1, bitmapHeight / kDotPitchY);
    const int verticalUsed = verticalDots * kDotPitchY;
    const int top = std::max(0, (height - verticalUsed) / 2);

    HBRUSH dotBrush = CreateSolidBrush(foreground);
    if (dotBrush != nullptr) {
        HGDIOBJ oldBrush = SelectObject(paintDC, dotBrush);

        for (int destX = 0; destX < width; destX += kDotPitchX) {
            const int sourceX = scroll + destX;
            if (sourceX < 0 || sourceX >= textWidth) continue;

            for (int row = 0; row < verticalDots; ++row) {
                const int sourceY = row * kDotPitchY;
                if (sourceY >= bitmapHeight) continue;

                const size_t offset =
                    (static_cast<size_t>(sourceY) * bitmapWidth +
                     static_cast<size_t>(sourceX)) * 4;

                // GDI's antialiased white glyphs appear as bright RGB pixels.
                const unsigned int brightness =
                    static_cast<unsigned int>(pixels[offset]) +
                    static_cast<unsigned int>(pixels[offset + 1]) +
                    static_cast<unsigned int>(pixels[offset + 2]);

                if (brightness > 300) {
                    const int x = destX;
                    const int y = top + row * kDotPitchY;
                    RECT dot{ x, y, x + kDotSize, y + kDotSize };
                    FillRect(paintDC, &dot, dotBrush);
                }
            }
        }

        SelectObject(paintDC, oldBrush);
        DeleteObject(dotBrush);
    }

    SelectObject(memoryDC, oldBitmap);
    SelectObject(memoryDC, oldFont);
    DeleteObject(bitmap);
    DeleteObject(font);
    DeleteDC(memoryDC);
}

// Register the element with the foobar2000 Default User Interface.
namespace {
    using dotmatrix_element_impl = ui_element_impl<dotmatrix_panel>;
    static service_factory_single_t<dotmatrix_element_impl> g_dotmatrix_element_factory;
}
