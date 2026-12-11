#include "stdafx.h"
#include "Settings.h"

std::wstring Utf8ToWide(const std::string& text)
{
    if (text.empty()) return std::wstring();

    const int length = MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) return std::wstring();

    std::wstring wide(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()), &wide[0], length);
    return wide;
}

std::string WideToUtf8(const std::wstring& text)
{
    if (text.empty()) return std::string();

    const int length = WideCharToMultiByte(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
        nullptr, 0, nullptr, nullptr);
    if (length <= 0) return std::string();

    std::string utf8(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
        &utf8[0], length, nullptr, nullptr);
    return utf8;
}

namespace {
    constexpr uint32_t kSettingsVersion = 3;

    // Little-endian byte writer for the persisted blob.
    struct ByteWriter {
        std::vector<uint8_t> bytes;

        void U32(uint32_t value)
        {
            for (int i = 0; i < 4; ++i) {
                bytes.push_back(static_cast<uint8_t>((value >> (8 * i)) & 0xFF));
            }
        }

        void I32(int value) { U32(static_cast<uint32_t>(value)); }
        void Bool(bool value) { U32(value ? 1u : 0u); }

        void Str(const std::string& value)
        {
            U32(static_cast<uint32_t>(value.size()));
            bytes.insert(bytes.end(), value.begin(), value.end());
        }
    };

    // Bounds-checked reader; `ok` turns false on any short read.
    struct ByteReader {
        const uint8_t* data;
        size_t size;
        size_t position = 0;
        bool ok = true;

        ByteReader(const void* source, size_t length) :
            data(static_cast<const uint8_t*>(source)), size(length) {}

        uint32_t U32()
        {
            if (!ok || size - position < 4) {
                ok = false;
                return 0;
            }
            uint32_t value = 0;
            for (int i = 0; i < 4; ++i) {
                value |= static_cast<uint32_t>(data[position + i]) << (8 * i);
            }
            position += 4;
            return value;
        }

        int I32() { return static_cast<int>(U32()); }
        bool Bool() { return U32() != 0; }

        std::string Str()
        {
            const uint32_t length = U32();
            if (!ok || length > size - position) {
                ok = false;
                return std::string();
            }
            std::string value(reinterpret_cast<const char*>(data + position), length);
            position += length;
            return value;
        }
    };
}

void settings_t::Sanitize()
{
    if (titleFormat.empty()) titleFormat = "%artist% - %title%";
    if (fontFace.empty()) fontFace = L"Consolas";
    if (fontFace.size() > 31) fontFace.resize(31);

    fontWeight = std::clamp(fontWeight, 100, 900);
    fontSize = std::clamp(fontSize, 0, 64);
    unlitPercent = std::clamp(unlitPercent, 0, 60);

    dotWidth = std::clamp(dotWidth, 1, 16);
    dotHeight = std::clamp(dotHeight, 1, 16);
    gapX = std::clamp(gapX, 0, 16);
    gapY = std::clamp(gapY, 0, 16);
    dotShape = std::clamp(dotShape, 0, 1);

    alignment = std::clamp(alignment, 0, 2);

    scrollSpeed = std::clamp(scrollSpeed, 1, 400);
    scrollPauseMs = std::clamp(scrollPauseMs, 0, 30000);
    scrollGap = std::clamp(scrollGap, 0, 2000);

    bloomStrength = std::clamp(bloomStrength, 0, 100);
    bloomRadius = std::clamp(bloomRadius, 1, 40);
}

std::vector<uint8_t> settings_t::Serialize() const
{
    ByteWriter w;
    w.U32(kSettingsVersion);

    w.Str(titleFormat);
    w.Str(idleText);

    w.Str(WideToUtf8(fontFace));
    w.I32(fontWeight);
    w.Bool(fontItalic);
    w.I32(fontSize);
    w.Bool(false); // Reserved legacy smooth-edges field; always disabled.

    w.Bool(useTheme);
    w.U32(static_cast<uint32_t>(dotColor));
    w.U32(static_cast<uint32_t>(backgroundColor));
    w.Bool(showUnlit);
    w.I32(unlitPercent);

    w.I32(dotWidth);
    w.I32(dotHeight);
    w.I32(gapX);
    w.I32(gapY);
    w.I32(dotShape);

    w.I32(alignment);
    w.Bool(verticalMode);

    w.I32(scrollSpeed);
    w.I32(scrollPauseMs);
    w.I32(scrollGap);
    w.Bool(forceScroll);

    w.Bool(bloom);
    w.I32(bloomStrength);
    w.I32(bloomRadius);

    return w.bytes;
}

bool settings_t::Deserialize(const void* data, size_t size, settings_t& out)
{
    if (data == nullptr) return false;

    ByteReader r(data, size);
    const uint32_t version = r.U32();
    if (!r.ok) return false;

    settings_t s;

    if (version == 1) {
        // The first milestone only stored the force-scroll flag.
        s.forceScroll = r.Bool();
        if (!r.ok) return false;
        s.Sanitize();
        out = s;
        return true;
    }

    if (version != 2 && version != kSettingsVersion) return false;

    s.titleFormat = r.Str();
    s.idleText = r.Str();

    s.fontFace = Utf8ToWide(r.Str());
    s.fontWeight = r.I32();
    s.fontItalic = r.Bool();
    s.fontSize = r.I32();
    (void)r.Bool(); // Consume the legacy smooth-edges field.

    s.useTheme = r.Bool();
    s.dotColor = static_cast<COLORREF>(r.U32());
    s.backgroundColor = static_cast<COLORREF>(r.U32());
    s.showUnlit = r.Bool();
    s.unlitPercent = r.I32();

    s.dotWidth = r.I32();
    s.dotHeight = r.I32();
    s.gapX = r.I32();
    s.gapY = r.I32();
    s.dotShape = r.I32();

    if (version == 2) {
        // Discard the old fixed panel dimensions; DUI layout now controls size.
        (void)r.I32();
        (void)r.I32();
    }
    s.alignment = r.I32();
    if (version >= 3) s.verticalMode = r.Bool();

    s.scrollSpeed = r.I32();
    s.scrollPauseMs = r.I32();
    s.scrollGap = r.I32();
    s.forceScroll = r.Bool();

    s.bloom = r.Bool();
    s.bloomStrength = r.I32();
    s.bloomRadius = r.I32();

    if (!r.ok) return false;

    s.Sanitize();
    out = s;
    return true;
}
