#include "stdafx.h"
#include "DotRenderer.h"

namespace {
    // Upper bound for the width of the text mask, in dot columns.
    constexpr int kMaxMaskColumns = 30000;

    inline int ClampByte(int value)
    {
        return value < 0 ? 0 : (value > 255 ? 255 : value);
    }

    // Horizontal box blur with zero padding. Works on the B, G and R channels
    // of a 32-bit pixel buffer; `reciprocal` is 65536 / window size.
    void BlurHorizontal(
        const uint8_t* source, uint8_t* destination,
        int width, int height, int radius, int reciprocal)
    {
        for (int y = 0; y < height; ++y) {
            const size_t row = static_cast<size_t>(y) * width * 4;

            for (int channel = 0; channel < 3; ++channel) {
                int sum = 0;
                for (int i = 0; i <= radius && i < width; ++i) {
                    sum += source[row + static_cast<size_t>(i) * 4 + channel];
                }

                for (int x = 0; x < width; ++x) {
                    destination[row + static_cast<size_t>(x) * 4 + channel] =
                        static_cast<uint8_t>((sum * reciprocal) >> 16);

                    const int entering = x + radius + 1;
                    if (entering < width) {
                        sum += source[row + static_cast<size_t>(entering) * 4 + channel];
                    }
                    const int leaving = x - radius;
                    if (leaving >= 0) {
                        sum -= source[row + static_cast<size_t>(leaving) * 4 + channel];
                    }
                }
            }
        }
    }

    // Vertical box blur with zero padding, processed row by row so memory is
    // read sequentially.
    void BlurVertical(
        const uint8_t* source, uint8_t* destination,
        int width, int height, int radius, int reciprocal)
    {
        std::vector<int> sums(static_cast<size_t>(width) * 3, 0);
        const size_t stride = static_cast<size_t>(width) * 4;

        for (int y = 0; y <= radius && y < height; ++y) {
            const uint8_t* row = source + static_cast<size_t>(y) * stride;
            for (int x = 0; x < width; ++x) {
                sums[static_cast<size_t>(x) * 3 + 0] += row[static_cast<size_t>(x) * 4 + 0];
                sums[static_cast<size_t>(x) * 3 + 1] += row[static_cast<size_t>(x) * 4 + 1];
                sums[static_cast<size_t>(x) * 3 + 2] += row[static_cast<size_t>(x) * 4 + 2];
            }
        }

        for (int y = 0; y < height; ++y) {
            uint8_t* out = destination + static_cast<size_t>(y) * stride;
            for (int x = 0; x < width; ++x) {
                out[static_cast<size_t>(x) * 4 + 0] =
                    static_cast<uint8_t>((sums[static_cast<size_t>(x) * 3 + 0] * reciprocal) >> 16);
                out[static_cast<size_t>(x) * 4 + 1] =
                    static_cast<uint8_t>((sums[static_cast<size_t>(x) * 3 + 1] * reciprocal) >> 16);
                out[static_cast<size_t>(x) * 4 + 2] =
                    static_cast<uint8_t>((sums[static_cast<size_t>(x) * 3 + 2] * reciprocal) >> 16);
            }

            const int entering = y + radius + 1;
            if (entering < height) {
                const uint8_t* row = source + static_cast<size_t>(entering) * stride;
                for (int x = 0; x < width; ++x) {
                    sums[static_cast<size_t>(x) * 3 + 0] += row[static_cast<size_t>(x) * 4 + 0];
                    sums[static_cast<size_t>(x) * 3 + 1] += row[static_cast<size_t>(x) * 4 + 1];
                    sums[static_cast<size_t>(x) * 3 + 2] += row[static_cast<size_t>(x) * 4 + 2];
                }
            }

            const int leaving = y - radius;
            if (leaving >= 0) {
                const uint8_t* row = source + static_cast<size_t>(leaving) * stride;
                for (int x = 0; x < width; ++x) {
                    sums[static_cast<size_t>(x) * 3 + 0] -= row[static_cast<size_t>(x) * 4 + 0];
                    sums[static_cast<size_t>(x) * 3 + 1] -= row[static_cast<size_t>(x) * 4 + 1];
                    sums[static_cast<size_t>(x) * 3 + 2] -= row[static_cast<size_t>(x) * 4 + 2];
                }
            }
        }
    }
}

DotRenderer::~DotRenderer()
{
    ReleaseSurface();
    if (m_dc != nullptr) {
        DeleteDC(m_dc);
        m_dc = nullptr;
    }
}

void DotRenderer::SetSettings(const settings_t& settings)
{
    m_settings = settings;
    m_settings.Sanitize();
    m_layoutDirty = true;
    m_maskDirty = true;
    m_spriteDirty = true;
}

void DotRenderer::SetColors(COLORREF dot, COLORREF background)
{
    m_dotColor = dot;
    m_backgroundColor = background;
}

void DotRenderer::SetSize(int width, int height)
{
    width = std::max(0, width);
    height = std::max(0, height);
    if (width == m_width && height == m_height) return;

    m_width = width;
    m_height = height;
    m_layoutDirty = true;
}

void DotRenderer::SetText(const std::wstring& text)
{
    if (text == m_text) return;
    m_text = text;
    m_maskDirty = true;
}

void DotRenderer::EnsureLayout()
{
    if (!m_layoutDirty) return;
    m_layoutDirty = false;

    const int previousRows = m_rows;

    m_pitchX = m_settings.dotWidth + m_settings.gapX;
    m_pitchY = m_settings.dotHeight + m_settings.gapY;

    if (m_width <= 0 || m_height <= 0) {
        m_columns = 0;
        m_rows = 0;
        m_originX = 0;
        m_originY = 0;
    } else {
        // The last dot of a row/column has no gap behind it, hence "+ gap".
        m_columns = std::max(1, (m_width + m_settings.gapX) / m_pitchX);
        m_rows = std::max(1, (m_height + m_settings.gapY) / m_pitchY);

        const int usedWidth = m_columns * m_pitchX - m_settings.gapX;
        const int usedHeight = m_rows * m_pitchY - m_settings.gapY;
        m_originX = std::max(0, (m_width - usedWidth) / 2);
        m_originY = std::max(0, (m_height - usedHeight) / 2);
    }

    // The mask has one row per dot row, so it has to be rebuilt when the row
    // count changes.
    if (m_rows != previousRows) m_maskDirty = true;
}

void DotRenderer::EnsureMask()
{
    EnsureLayout();
    if (!m_maskDirty) return;
    m_maskDirty = false;

    m_mask.clear();
    m_maskColumns = 0;

    if (m_text.empty() || m_rows <= 0) return;

    HDC dc = CreateCompatibleDC(nullptr);
    if (dc == nullptr) return;

    const int quality = m_settings.smooth ? ANTIALIASED_QUALITY : NONANTIALIASED_QUALITY;

    // Pick the font. In automatic mode choose the largest em height whose
    // complete cell (ascent + descent) still fits into the available rows.
    HFONT font = nullptr;
    HGDIOBJ defaultFont = nullptr;
    TEXTMETRICW metrics{};
    const int startHeight = m_settings.fontSize > 0 ? m_settings.fontSize : m_rows;

    for (int emHeight = startHeight; emHeight >= 1; --emHeight) {
        HFONT candidate = CreateFontW(
            -emHeight, 0, 0, 0,
            m_settings.fontWeight,
            m_settings.fontItalic ? TRUE : FALSE,
            FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            quality, DEFAULT_PITCH | FF_DONTCARE,
            m_settings.fontFace.c_str());
        if (candidate == nullptr) break;

        HGDIOBJ previous = SelectObject(dc, candidate);
        if (defaultFont == nullptr) defaultFont = previous;
        if (font != nullptr) DeleteObject(font);
        font = candidate;

        GetTextMetricsW(dc, &metrics);
        if (m_settings.fontSize > 0 || metrics.tmHeight <= m_rows) break;
    }

    if (font == nullptr) {
        DeleteDC(dc);
        return;
    }

    SIZE extent{};
    GetTextExtentPoint32W(dc, m_text.c_str(), static_cast<int>(m_text.size()), &extent);

    const int columns = std::clamp(static_cast<int>(extent.cx) + 3, 1, kMaxMaskColumns);
    const int rows = m_rows;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = columns;
    info.bmiHeader.biHeight = -rows; // top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (bitmap == nullptr || pixels == nullptr) {
        if (bitmap != nullptr) DeleteObject(bitmap);
        SelectObject(dc, defaultFont);
        DeleteObject(font);
        DeleteDC(dc);
        return;
    }

    HGDIOBJ defaultBitmap = SelectObject(dc, bitmap);
    std::memset(pixels, 0, static_cast<size_t>(columns) * rows * 4);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));

    const int top = (rows - static_cast<int>(metrics.tmHeight)) / 2;
    TextOutW(dc, 1, top, m_text.c_str(), static_cast<int>(m_text.size()));
    GdiFlush();

    std::vector<uint8_t> originalMask(static_cast<size_t>(columns) * rows, 0);

    const uint8_t* source = static_cast<const uint8_t*>(pixels);
    for (size_t i = 0; i < originalMask.size(); ++i) {
        const int value = std::max(
            source[i * 4 + 0], std::max(source[i * 4 + 1], source[i * 4 + 2]));
        originalMask[i] = m_settings.smooth
            ? static_cast<uint8_t>(value)
            : static_cast<uint8_t>(value >= 128 ? 255 : 0);
    }

    // Correct the visible glyph height as well as its width. GDI may map
    // neighbouring requested font sizes to the same hinted bitmap height
    // (notably with pixel-oriented fonts such as MS Mincho). Measure the
    // actual ink bounds, then resample them to the selected number of dot rows.
    int glyphTop = rows;
    int glyphBottom = -1;
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            if (originalMask[static_cast<size_t>(y) * columns + x] != 0) {
                glyphTop = std::min(glyphTop, y);
                glyphBottom = std::max(glyphBottom, y);
            }
        }
    }

    const int sourceGlyphHeight = glyphBottom >= glyphTop
        ? glyphBottom - glyphTop + 1
        : 0;
    const int targetGlyphHeight = sourceGlyphHeight > 0
        ? (m_settings.fontSize > 0
            ? std::clamp(m_settings.fontSize, 1, rows)
            : sourceGlyphHeight)
        : 0;

    // A rectangular LED dot changes the apparent proportions of every glyph.
    // Compensate horizontally by the inverse dot aspect ratio. The dots
    // themselves remain at the exact width and height selected by the user.
    const double horizontalScale =
        static_cast<double>(m_settings.dotHeight) / m_settings.dotWidth;
    const int adjustedColumns = std::max(1, static_cast<int>(
        std::lround(columns * horizontalScale)));
    m_mask.assign(static_cast<size_t>(adjustedColumns) * rows, 0);
    m_maskColumns = adjustedColumns;

    if (sourceGlyphHeight > 0 && targetGlyphHeight > 0) {
        const int destinationTop = (rows - targetGlyphHeight) / 2;

        for (int y = 0; y < targetGlyphHeight; ++y) {
            const double sourceY = std::clamp(
                (y + 0.5) * sourceGlyphHeight / targetGlyphHeight - 0.5,
                0.0, static_cast<double>(sourceGlyphHeight - 1));
            const int y0 = static_cast<int>(std::floor(sourceY));
            const int y1 = std::min(y0 + 1, sourceGlyphHeight - 1);
            const double fractionY = sourceY - y0;

            for (int x = 0; x < adjustedColumns; ++x) {
                const double sourceX = std::clamp(
                    (x + 0.5) / horizontalScale - 0.5, 0.0,
                    static_cast<double>(columns - 1));
                const int x0 = static_cast<int>(std::floor(sourceX));
                const int x1 = std::min(x0 + 1, columns - 1);
                const double fractionX = sourceX - x0;

                const size_t row0 = static_cast<size_t>(glyphTop + y0) * columns;
                const size_t row1 = static_cast<size_t>(glyphTop + y1) * columns;
                const double topLeft = originalMask[row0 + x0] +
                    (originalMask[row0 + x1] - originalMask[row0 + x0]) * fractionX;
                const double bottomLeft = originalMask[row1 + x0] +
                    (originalMask[row1 + x1] - originalMask[row1 + x0]) * fractionX;
                const double value = topLeft + (bottomLeft - topLeft) * fractionY;

                m_mask[static_cast<size_t>(destinationTop + y) * adjustedColumns + x] =
                    static_cast<uint8_t>(std::clamp(std::lround(value), 0l, 255l));
            }
        }
    }

    SelectObject(dc, defaultBitmap);
    SelectObject(dc, defaultFont);
    DeleteObject(bitmap);
    DeleteObject(font);
    DeleteDC(dc);
}

void DotRenderer::EnsureSprite()
{
    if (!m_spriteDirty) return;
    m_spriteDirty = false;

    const int w = m_settings.dotWidth;
    const int h = m_settings.dotHeight;
    m_sprite.assign(static_cast<size_t>(w) * h, 255);

    // Tiny dots stay square; anything bigger gets an anti-aliased ellipse.
    if (m_settings.dotShape != 1 || w < 3 || h < 3) return;

    constexpr int kSamples = 4;
    const double radiusX = w / 2.0;
    const double radiusY = h / 2.0;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int inside = 0;
            for (int sy = 0; sy < kSamples; ++sy) {
                for (int sx = 0; sx < kSamples; ++sx) {
                    const double px = x + (sx + 0.5) / kSamples;
                    const double py = y + (sy + 0.5) / kSamples;
                    const double dx = (px - radiusX) / radiusX;
                    const double dy = (py - radiusY) / radiusY;
                    if (dx * dx + dy * dy <= 1.0) ++inside;
                }
            }
            m_sprite[static_cast<size_t>(y) * w + x] =
                static_cast<uint8_t>(inside * 255 / (kSamples * kSamples));
        }
    }
}

void DotRenderer::ReleaseSurface()
{
    if (m_dc != nullptr && m_oldBitmap != nullptr) {
        SelectObject(m_dc, m_oldBitmap);
        m_oldBitmap = nullptr;
    }
    if (m_bitmap != nullptr) {
        DeleteObject(m_bitmap);
        m_bitmap = nullptr;
    }
    m_bits = nullptr;
    m_surfaceWidth = 0;
    m_surfaceHeight = 0;
}

void DotRenderer::EnsureSurface()
{
    if (m_width <= 0 || m_height <= 0) return;
    if (m_bitmap != nullptr && m_surfaceWidth == m_width && m_surfaceHeight == m_height) return;

    ReleaseSurface();

    if (m_dc == nullptr) {
        m_dc = CreateCompatibleDC(nullptr);
        if (m_dc == nullptr) return;
    }

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = m_width;
    info.bmiHeader.biHeight = -m_height; // top-down
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* pixels = nullptr;
    m_bitmap = CreateDIBSection(m_dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (m_bitmap == nullptr || pixels == nullptr) {
        ReleaseSurface();
        return;
    }

    m_bits = static_cast<uint8_t*>(pixels);
    m_oldBitmap = SelectObject(m_dc, m_bitmap);
    m_surfaceWidth = m_width;
    m_surfaceHeight = m_height;

    const size_t bytes = static_cast<size_t>(m_width) * m_height * 4;
    m_glow.assign(bytes, 0);
    m_glowScratch.assign(bytes, 0);
}

int DotRenderer::ScrollPeriod(bool forceScroll)
{
    EnsureMask();

    if (m_maskColumns <= 0 || m_columns <= 0) return 0;

    const bool scrolls = forceScroll || m_maskColumns > m_columns;
    if (!scrolls) return 0;

    int period = m_maskColumns + m_settings.scrollGap;

    // A short text that is scrolled by force must leave the panel completely
    // before it comes back in from the other side.
    if (m_maskColumns <= m_columns) period = std::max(period, m_columns);

    return std::max(1, period);
}

// Paints one dot (using the shape sprite) at pixel position (x, y).
// blend == true  : the colour is alpha-blended over what is already there.
// blend == false : the colour scaled by the coverage is written (glow layer).
void DotRenderer::PaintDot(
    uint8_t* base, int x, int y, int red, int green, int blue, bool blend) const
{
    const int w = m_settings.dotWidth;
    const int h = m_settings.dotHeight;

    for (int row = 0; row < h; ++row) {
        const int py = y + row;
        if (py < 0 || py >= m_surfaceHeight) continue;

        for (int column = 0; column < w; ++column) {
            const int px = x + column;
            if (px < 0 || px >= m_surfaceWidth) continue;

            const int coverage = m_sprite[static_cast<size_t>(row) * w + column];
            if (coverage == 0) continue;

            uint8_t* pixel = base + (static_cast<size_t>(py) * m_surfaceWidth + px) * 4;

            if (blend) {
                pixel[0] = static_cast<uint8_t>(pixel[0] + (blue - pixel[0]) * coverage / 255);
                pixel[1] = static_cast<uint8_t>(pixel[1] + (green - pixel[1]) * coverage / 255);
                pixel[2] = static_cast<uint8_t>(pixel[2] + (red - pixel[2]) * coverage / 255);
            } else {
                pixel[0] = static_cast<uint8_t>(blue * coverage / 255);
                pixel[1] = static_cast<uint8_t>(green * coverage / 255);
                pixel[2] = static_cast<uint8_t>(red * coverage / 255);
            }
        }
    }
}

void DotRenderer::ApplyBloom()
{
    const int radius = m_settings.bloomRadius;
    const int window = 2 * radius + 1;
    const int reciprocal = 65536 / window;

    // Two box-blur iterations approximate a Gaussian. Each H/V pair ping-pongs
    // between the two buffers, so the result ends up in m_glow.
    for (int iteration = 0; iteration < 2; ++iteration) {
        BlurHorizontal(m_glow.data(), m_glowScratch.data(),
            m_surfaceWidth, m_surfaceHeight, radius, reciprocal);
        BlurVertical(m_glowScratch.data(), m_glow.data(),
            m_surfaceWidth, m_surfaceHeight, radius, reciprocal);
    }

    // A blurred dot loses most of its energy, so the glow is scaled up by the
    // inverse of the dot fill factor. 100 % strength lets a densely lit area
    // glow at about half the brightness of its dots.
    const double fill =
        static_cast<double>(m_settings.dotWidth * m_settings.dotHeight) /
        static_cast<double>(m_pitchX * m_pitchY);
    const double gain = std::min(12.0, 0.5 * (m_settings.bloomStrength / 100.0) / fill);
    const int gainQ8 = static_cast<int>(gain * 256.0);

    const size_t pixelCount = static_cast<size_t>(m_surfaceWidth) * m_surfaceHeight;
    for (size_t i = 0; i < pixelCount; ++i) {
        uint8_t* pixel = m_bits + i * 4;
        const uint8_t* glow = m_glow.data() + i * 4;
        pixel[0] = static_cast<uint8_t>(ClampByte(pixel[0] + ((glow[0] * gainQ8) >> 8)));
        pixel[1] = static_cast<uint8_t>(ClampByte(pixel[1] + ((glow[1] * gainQ8) >> 8)));
        pixel[2] = static_cast<uint8_t>(ClampByte(pixel[2] + ((glow[2] * gainQ8) >> 8)));
    }
}

void DotRenderer::Render(HDC target, int scrollOffset, int scrollPeriod)
{
    EnsureLayout();
    EnsureMask();
    EnsureSprite();
    EnsureSurface();

    if (m_bits == nullptr || m_dc == nullptr || m_width <= 0 || m_height <= 0) return;

    const int backgroundRed = GetRValue(m_backgroundColor);
    const int backgroundGreen = GetGValue(m_backgroundColor);
    const int backgroundBlue = GetBValue(m_backgroundColor);
    const int dotRed = GetRValue(m_dotColor);
    const int dotGreen = GetGValue(m_dotColor);
    const int dotBlue = GetBValue(m_dotColor);

    // Background.
    const size_t pixelCount = static_cast<size_t>(m_width) * m_height;
    for (size_t i = 0; i < pixelCount; ++i) {
        m_bits[i * 4 + 0] = static_cast<uint8_t>(backgroundBlue);
        m_bits[i * 4 + 1] = static_cast<uint8_t>(backgroundGreen);
        m_bits[i * 4 + 2] = static_cast<uint8_t>(backgroundRed);
        m_bits[i * 4 + 3] = 0;
    }

    const bool bloom = m_settings.bloom && m_settings.bloomStrength > 0;
    if (bloom) std::fill(m_glow.begin(), m_glow.end(), static_cast<uint8_t>(0));

    // Colour of a switched-off dot.
    int unlitRed = backgroundRed;
    int unlitGreen = backgroundGreen;
    int unlitBlue = backgroundBlue;
    if (m_settings.showUnlit) {
        const int percent = m_settings.unlitPercent;
        unlitRed += (dotRed - backgroundRed) * percent / 100;
        unlitGreen += (dotGreen - backgroundGreen) * percent / 100;
        unlitBlue += (dotBlue - backgroundBlue) * percent / 100;
    }

    // Where the text starts. Scrolling text always starts at the left edge,
    // except a short text that is scrolled by force, which starts aligned.
    const bool scrolling = scrollPeriod > 0;
    int home = 0;
    if (!(scrolling && m_maskColumns > m_columns)) {
        const int spare = std::max(0, m_columns - m_maskColumns);
        home = (m_settings.alignment == 1) ? spare / 2
             : (m_settings.alignment == 2) ? spare
             : 0;
    }

    for (int row = 0; row < m_rows; ++row) {
        const int y = m_originY + row * m_pitchY;

        for (int column = 0; column < m_columns; ++column) {
            const int x = m_originX + column * m_pitchX;

            int source = column - home;
            if (scrolling) {
                source = (source + scrollOffset) % scrollPeriod;
                if (source < 0) source += scrollPeriod;
            }

            int intensity = 0;
            if (source >= 0 && source < m_maskColumns) {
                intensity = m_mask[static_cast<size_t>(row) * m_maskColumns + source];
            }

            if (intensity == 0) {
                if (m_settings.showUnlit) {
                    PaintDot(m_bits, x, y, unlitRed, unlitGreen, unlitBlue, true);
                }
                continue;
            }

            const int red = unlitRed + (dotRed - unlitRed) * intensity / 255;
            const int green = unlitGreen + (dotGreen - unlitGreen) * intensity / 255;
            const int blue = unlitBlue + (dotBlue - unlitBlue) * intensity / 255;
            PaintDot(m_bits, x, y, red, green, blue, true);

            if (bloom) {
                PaintDot(
                    m_glow.data(), x, y,
                    dotRed * intensity / 255,
                    dotGreen * intensity / 255,
                    dotBlue * intensity / 255,
                    false);
            }
        }
    }

    if (bloom) ApplyBloom();

    GdiFlush();

    if (!m_settings.verticalMode) {
        BitBlt(target, 0, 0, m_width, m_height, m_dc, 0, 0, SRCCOPY);
        return;
    }

    // The renderer works in its normal landscape coordinate system. Rotate
    // the completed frame clockwise only at presentation time. Because the
    // panel supplies swapped dimensions in vertical mode, the logical X axis
    // becomes the physical top-to-bottom scrolling axis.
    const int outputWidth = m_height;
    const int outputHeight = m_width;
    std::vector<uint8_t> rotated(
        static_cast<size_t>(outputWidth) * outputHeight * 4);

    for (int y = 0; y < m_height; ++y) {
        for (int x = 0; x < m_width; ++x) {
            const int outputX = m_height - 1 - y;
            const int outputY = x;
            const uint8_t* source = m_bits +
                (static_cast<size_t>(y) * m_width + x) * 4;
            uint8_t* destination = rotated.data() +
                (static_cast<size_t>(outputY) * outputWidth + outputX) * 4;
            std::memcpy(destination, source, 4);
        }
    }

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = outputWidth;
    info.bmiHeader.biHeight = -outputHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    StretchDIBits(
        target, 0, 0, outputWidth, outputHeight,
        0, 0, outputWidth, outputHeight,
        rotated.data(), &info, DIB_RGB_COLORS, SRCCOPY);
}
