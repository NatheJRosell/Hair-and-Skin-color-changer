// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// SkinHairColor: the menu's layout, what the mouse is on, and the history of colours. No game and no Windows here
// (tests/skin_hair_ui.cpp). The draw and the mouse both take their places from this file, so they cannot drift apart.
#include <algorithm>
#include <cmath>
#include <cwctype>
#include <string>
#include <vector>

namespace sh_ui {
constexpr int HISTORY = 5;

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool has(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct Layout {
    float k;     // scale: 1 at 1080 lines
    int rows;
    Layout(float viewport_height, int row_count) : k(std::max(0.75f, viewport_height / 1080.f)), rows(row_count) {}
    Rect menu() const { return {40 * k, 120 * k, 470 * k, 36 * k * (rows + 2.4f)}; }
    Rect row(int i) const { const Rect m = menu(); return {m.x + 8 * k, m.y + 36 * k * (i + 1.2f) - 4 * k, m.w - 16 * k, 32 * k}; }
    Rect less(int i) const { const Rect r = row(i); return {r.x + r.w - 228 * k, r.y, 30 * k, r.h}; }   // "<"
    Rect more(int i) const { const Rect r = row(i); return {r.x + r.w - 32 * k, r.y, 30 * k, r.h}; }    // ">"
    Rect picker() const { const Rect m = menu(); return {m.x + m.w + 16 * k, m.y, 540 * k, 370 * k}; }
    float wheel_x() const { return picker().x + 135 * k; }
    float wheel_y() const { return picker().y + 140 * k; }
    float wheel_inner() const { return 78 * k; }
    float wheel_outer() const { return 112 * k; }
    Rect square() const { const Rect p = picker(); return {p.x + 280 * k, p.y + 28 * k, 224 * k, 224 * k}; }
    Rect history(int i) const { const Rect p = picker(); return {p.x + 25 * k + i * 46 * k, p.y + 292 * k, 36 * k, 30 * k}; }
    Rect ok() const { const Rect p = picker(); return {p.x + 290 * k, p.y + 292 * k, 100 * k, 30 * k}; }
    Rect cancel() const { const Rect p = picker(); return {p.x + 404 * k, p.y + 292 * k, 100 * k, 30 * k}; }

    bool on_wheel(float px, float py) const {
        const float d = std::hypot(px - wheel_x(), py - wheel_y());
        return d >= wheel_inner() - 4 * k && d <= wheel_outer() + 8 * k;
    }
    // the hue under the mouse, 0..359, counted like the draw: 0 to the right, up is 90
    int hue_at(float px, float py) const {
        const float deg = std::atan2(wheel_y() - py, px - wheel_x()) * 180.f / 3.14159265f;
        return (static_cast<int>(std::lround(deg)) + 360) % 360;
    }
    // strength (across) and brightness (up); outside the square: its nearest edge
    void square_at(float px, float py, int& sat, int& val) const {
        const Rect q = square();
        sat = std::clamp(static_cast<int>(std::lround((px - q.x) / q.w * 100)), 0, 100);
        val = std::clamp(100 - static_cast<int>(std::lround((py - q.y) / q.h * 100)), 0, 100);
    }
};

inline bool same_colour(const std::wstring& a, const std::wstring& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::towupper(a[i]) != std::towupper(b[i])) return false;
    return true;
}
inline bool is_colour(const std::wstring& s) {
    if (s.size() != 7 || s[0] != L'#') return false;
    for (size_t i = 1; i < 7; ++i)
        if (!std::iswxdigit(s[i])) return false;
    return true;
}
// newest first, no colour twice, at most HISTORY
inline void remember(std::vector<std::wstring>& list, const std::wstring& hex) {
    if (!is_colour(hex)) return;
    list.erase(std::remove_if(list.begin(), list.end(), [&](const std::wstring& x) { return same_colour(x, hex); }), list.end());
    list.insert(list.begin(), hex);
    if (list.size() > HISTORY) list.resize(HISTORY);
}
inline std::wstring join(const std::vector<std::wstring>& list) {
    std::wstring out;
    for (const auto& c : list) out += (out.empty() ? L"" : L",") + c;
    return out;
}
inline std::vector<std::wstring> split(const std::wstring& text) {
    std::vector<std::wstring> all, out;
    for (size_t at = 0; at <= text.size();) {
        const size_t end = std::min(text.find(L',', at), text.size());
        all.push_back(text.substr(at, end - at));
        at = end + 1;
    }
    for (auto it = all.rbegin(); it != all.rend(); ++it) remember(out, *it);  // the file has the newest first
    return out;
}

// ---- the menu key in the ini file: a name (F7, INSERT, PAGE UP, K, KEY5, NUMPAD0) or, as before, a Windows key code
struct KeyName { const wchar_t* name; int code; };
inline constexpr KeyName KEY_NAMES[] = {  // the first name of a code is the one written to the file
    {L"TAB", 0x09}, {L"PAUSE", 0x13}, {L"CAPSLOCK", 0x14}, {L"SPACE", 0x20},
    {L"PAGEUP", 0x21}, {L"PGUP", 0x21}, {L"PAGEDOWN", 0x22}, {L"PGDN", 0x22},
    {L"END", 0x23}, {L"HOME", 0x24}, {L"INSERT", 0x2D}, {L"INS", 0x2D}, {L"DELETE", 0x2E}, {L"DEL", 0x2E},
    {L"MULTIPLY", 0x6A}, {L"ADD", 0x6B}, {L"SUBTRACT", 0x6D}, {L"DECIMAL", 0x6E}, {L"DIVIDE", 0x6F},
    {L"NUMLOCK", 0x90}, {L"SCROLLLOCK", 0x91}};

// 0: not a key we know
inline int key_code(const std::wstring& text) {
    std::wstring t;
    for (wchar_t c : text)
        if (c != L' ' && c != L'_' && c != L'\t') t += static_cast<wchar_t>(std::towupper(c));
    if (t.empty()) return 0;
    auto number = [](const std::wstring& s) {  // 1..999, else -1
        if (s.empty() || s.size() > 3) return -1;
        int n = 0;
        for (wchar_t c : s) {
            if (c < L'0' || c > L'9') return -1;
            n = n * 10 + (c - L'0');
        }
        return n;
    };
    if (const int n = number(t); n >= 0) return n > 0 && n < 256 ? n : 0;
    if (t.size() == 1 && t[0] >= L'A' && t[0] <= L'Z') return t[0];
    if (t[0] == L'F') {
        const int n = number(t.substr(1));
        if (n >= 1 && n <= 24) return 0x70 + n - 1;
    }
    if (t.size() == 4 && t.starts_with(L"KEY") && number(t.substr(3)) >= 0) return t[3];
    if (t.size() == 7 && t.starts_with(L"NUMPAD") && number(t.substr(6)) >= 0) return 0x60 + (t[6] - L'0');
    for (const auto& k : KEY_NAMES)
        if (t == k.name) return k.code;
    return 0;
}
// what is written to the file; a key without a name here keeps its code
inline std::wstring key_text(int code) {
    if (code >= 'A' && code <= 'Z') return std::wstring(1, static_cast<wchar_t>(code));
    if (code >= '0' && code <= '9') return L"KEY" + std::wstring(1, static_cast<wchar_t>(code));
    if (code >= 0x60 && code <= 0x69) return L"NUMPAD" + std::to_wstring(code - 0x60);
    if (code >= 0x70 && code <= 0x87) return L"F" + std::to_wstring(code - 0x70 + 1);
    for (const auto& k : KEY_NAMES)
        if (k.code == code) return k.name;
    return std::to_wstring(code);
}
}  // namespace sh_ui
