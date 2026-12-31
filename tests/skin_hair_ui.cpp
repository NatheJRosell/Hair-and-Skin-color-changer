// SPDX-License-Identifier: GPL-3.0-or-later
// g++ -std=c++20 -I source/src tests/skin_hair_ui.cpp -o t && ./t
#include "core/skin_hair_ui.hpp"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); return 1; }
int main()
{
    using namespace sh_ui;
    std::vector<std::wstring> h;
    for (const wchar_t* c : {L"#000001", L"#000002", L"#000003", L"#000004", L"#000005", L"#000006"}) remember(h, c);
    CHECK(h.size() == 5 && h.front() == L"#000006" && h.back() == L"#000002");
    remember(h, L"#000004");
    CHECK(h.size() == 5 && h[0] == L"#000004" && h[1] == L"#000006");
    remember(h, L"");
    remember(h, L"#zzzzzz");
    CHECK(h.size() == 5);
    CHECK(split(join(h)) == h);
    CHECK(split(L"").empty() && split(L"junk,,#ABCDEF").size() == 1);
    for (const float lines : {720.f, 1080.f, 1440.f, 2160.f}) {
        const Layout at(lines, 10);
        const float width = lines * 16 / 9;
        CHECK(at.picker().x >= at.menu().x + at.menu().w);
        CHECK(at.picker().x + at.picker().w < width);
        CHECK(at.menu().y + at.menu().h < lines);
        CHECK(at.history(4).x + at.history(4).w < at.ok().x);
        CHECK(at.history(0).y > at.wheel_y() + at.wheel_outer());
        CHECK(at.cancel().x + at.cancel().w <= at.picker().x + at.picker().w);
        for (int i = 0; i < 10; ++i)
            CHECK(at.row(i).has(at.less(i).x + 1, at.less(i).y + 1) && at.row(i).has(at.more(i).x + 1, at.more(i).y + 1));
    }
    const Layout at(1080, 10);
    const float cx = at.wheel_x(), cy = at.wheel_y();
    CHECK(at.hue_at(cx + 90, cy) == 0 && at.hue_at(cx, cy - 90) == 90 && at.hue_at(cx - 90, cy) == 180 && at.hue_at(cx, cy + 90) == 270);
    CHECK(at.on_wheel(cx + 95, cy) && !at.on_wheel(cx, cy));
    int s = -1, v = -1;
    const Rect q = at.square();
    at.square_at(q.x, q.y, s, v);
    CHECK(s == 0 && v == 100);
    at.square_at(q.x + q.w + 500, q.y + q.h + 500, s, v);
    CHECK(s == 100 && v == 0);
    std::puts("ok");
    return 0;
}
