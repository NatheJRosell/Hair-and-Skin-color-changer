// skin_hair_menu.inc - the small F7 menu of SkinHairColor, drawn with VISE's HUD and keyboard callbacks.
// The callbacks run on other threads than the game's scripts: they only touch g_shm under its mutex.
// The file is written and the game is called from sh_tick alone.
struct ShSide {
    int tone = 0, warmth = 0;             // -100..100
    std::wstring hair[4], beard;          // "#RRGGBB" or empty: the game's own. hair: roots, upper, middle, tips
};
constexpr const char* SH_PART_NAMES[5] = {"All", "Roots", "Upper", "Middle", "Tips"};
constexpr const wchar_t* SH_PART_KEYS[4] = {L"hair_root", L"hair_upper", L"hair_middle", L"hair_tips"};
struct ShState {
    std::mutex lock;
    ShSide side[2];                       // 0 Lucia, 1 Jason
    bool keep = true;                     // on: what is chosen is saved and comes back every time the game starts
    bool open = false, dirty = false, keep_changed = false;
    int row = 0, who = 0, part = 0;       // part: 0 all of the hair, 1..4 one of SH_PART_NAMES
    bool picking = false;                 // the colour wheel and square are open
    int h = 25, sat = 60, val = 45;       // the picker's colour
    ShSide before;                        // what Backspace goes back to
    int menu_key = VK_F7;
    bool binding = false, key_changed = false;  // waiting for the new menu key; it was just chosen
    std::vector<std::wstring> history;    // the last colours kept in the picker, newest first
    bool history_changed = false;
    int drag = 0;                         // what the held mouse button moves: one of ShDrag
    float drag_x = 0;                     // where the mouse was, while it turns the view
    float view_w = 1920, view_h = 1080;   // the size the menu is drawn at, told by the draw
    float yaw = 0, dist = 1.3f;           // the camera around the character (degrees, 0 = in front) and how far
};
enum ShDrag { SH_DRAG_NONE, SH_DRAG_WHEEL, SH_DRAG_SQUARE, SH_DRAG_VIEW };
enum class ShMouse { Down, Move, Up, Wheel };
ShState g_shm;

struct ShPreset {
    const char* name;
    const wchar_t* hex;
};
constexpr ShPreset SH_PRESETS[] = {
    {"Original", L""},           {"Black", L"#121010"},     {"Dark brown", L"#3B2314"}, {"Brown", L"#6A4128"},
    {"Light brown", L"#9A6B43"}, {"Blonde", L"#C9A26B"},    {"Platinum", L"#E6DCC3"},   {"Auburn", L"#7A2E1D"},
    {"Red", L"#B02A1E"},         {"Gray", L"#8C8C8C"},      {"White", L"#F2F2F2"},      {"Blue", L"#1F6FD1"},
    {"Purple", L"#7A3FB0"},      {"Pink", L"#E0609A"},      {"Green", L"#2F8F4E"},
};
constexpr int SH_PRESET_COUNT = static_cast<int>(sizeof SH_PRESETS / sizeof SH_PRESETS[0]);
enum { SH_WHO, SH_TONE, SH_WARMTH, SH_PART, SH_HAIR, SH_PICK, SH_BEARD, SH_RESET, SH_KEEP, SH_KEY, SH_ROWS };

int sh_preset_of(const std::wstring& hex)
{
    for (int i = 0; i < SH_PRESET_COUNT; ++i)
        if (_wcsicmp(hex.c_str(), SH_PRESETS[i].hex) == 0)
            return i;
    return -1;  // a colour typed into the file
}

// keys the menu itself needs, and keys that would open or close it by accident
bool sh_key_taken(uint32_t vk)
{
    switch (vk) {
    case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_RETURN: case VK_BACK: case VK_ESCAPE:
    case 'Q': case 'E':
    case VK_NUMPAD2: case VK_NUMPAD4: case VK_NUMPAD6: case VK_NUMPAD8:
    case VK_SHIFT: case VK_CONTROL: case VK_MENU: case VK_LSHIFT: case VK_RSHIFT: case VK_LCONTROL: case VK_RCONTROL:
    case VK_LMENU: case VK_RMENU: case VK_LWIN: case VK_RWIN:
        return true;
    }
    return vk < 8 || vk > 254;  // mouse buttons and no key at all
}

void sh_set_hair(ShSide& s, int part, const std::wstring& hex)
{
    for (int i = 0; i < 4; ++i)
        if (!part || part == i + 1)
            s.hair[i] = hex;
}
// the colour of the chosen part; for "All": the common one, and false when the parts differ
bool sh_get_hair(const ShSide& s, int part, std::wstring& hex)
{
    hex = s.hair[part ? part - 1 : 0];
    for (int i = 1; !part && i < 4; ++i)
        if (_wcsicmp(s.hair[i].c_str(), hex.c_str()) != 0)
            return false;
    return true;
}

std::wstring sh_hex(int h, int sat, int val)
{
    float rgb[3];
    hc_rgb(h, sat, val, rgb);
    wchar_t out[8];
    swprintf(out, 8, L"#%02X%02X%02X", static_cast<int>(rgb[0] * 255 + .5f), static_cast<int>(rgb[1] * 255 + .5f), static_cast<int>(rgb[2] * 255 + .5f));
    return out;
}

std::string sh_key_name(int vk)
{
    UINT scan = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC) << 16;
    if ((vk >= VK_PRIOR && vk <= VK_DOWN) || vk == VK_INSERT || vk == VK_DELETE || vk == VK_DIVIDE || vk == VK_NUMLOCK)
        scan |= 1u << 24;  // the extended keys, else Insert is named after the number pad
    char name[32] = {};
    if (GetKeyNameTextA(static_cast<LONG>(scan), name, sizeof name) > 0)
        return name;
    return "Key " + std::to_string(vk);
}

// ---- what keys and mouse do. All of these are called with g_shm.lock held. -------------------------------------------
void sh_apply_picker()
{
    sh_set_hair(g_shm.side[g_shm.who], g_shm.part, sh_hex(g_shm.h, g_shm.sat, g_shm.val));
    g_shm.dirty = true;
}
void sh_picker_close(bool keep_it)
{
    if (!g_shm.picking)
        return;
    g_shm.picking = false, g_shm.drag = SH_DRAG_NONE;
    ShSide& s = g_shm.side[g_shm.who];
    std::wstring now, was;
    const bool same = sh_get_hair(s, g_shm.part, now);
    if (!keep_it) {
        for (int i = 0; i < 4; ++i)
            s.hair[i] = g_shm.before.hair[i];
        g_shm.dirty = true;
        return;
    }
    const bool changed = sh_get_hair(g_shm.before, g_shm.part, was) != same || !sh_ui::same_colour(now, was);
    if (same && changed) {  // opened and closed without a change: not a colour that was used
        sh_ui::remember(g_shm.history, now);
        g_shm.history_changed = true;
    }
}
void sh_picker_load(const std::wstring& hex)
{
    unsigned r = 0, g = 0, b = 0;
    if (swscanf(hex.c_str(), L"#%2x%2x%2x", &r, &g, &b) == 3)
        hc_hsv(static_cast<int>(r), static_cast<int>(g), static_cast<int>(b), g_shm.h, g_shm.sat, g_shm.val);
}
void sh_menu_toggle()
{
    if (g_shm.open) {
        sh_picker_close(true);
        g_shm.open = false, g_shm.binding = false, g_shm.drag = SH_DRAG_NONE;
    } else
        g_shm.open = true, g_shm.yaw = 0, g_shm.dist = 1.3f;  // in front of the character again
}
// the chosen row: dir -1 or 1 changes it, enter presses it
void sh_act(int dir, bool enter, int step, bool repeat)
{
    ShSide& s = g_shm.side[g_shm.who];
    auto cycle = [&](std::wstring& hex) {
        int i = sh_preset_of(hex);
        i = i < 0 ? 0 : (i + dir + SH_PRESET_COUNT) % SH_PRESET_COUNT;
        hex = SH_PRESETS[i].hex;
        g_shm.dirty = true;
    };
    switch (g_shm.row) {
    case SH_WHO:
        g_shm.who ^= 1;
        break;
    case SH_TONE:
        if (dir) s.tone = std::clamp(s.tone + dir * step, -100, 100), g_shm.dirty = true;
        break;
    case SH_WARMTH:
        if (dir) s.warmth = std::clamp(s.warmth + dir * step, -100, 100), g_shm.dirty = true;
        break;
    case SH_PART:
        if (dir) g_shm.part = (g_shm.part + dir + 5) % 5;
        break;
    case SH_HAIR:
        if (dir) {
            std::wstring hex;
            sh_get_hair(s, g_shm.part, hex);
            cycle(hex);
            sh_set_hair(s, g_shm.part, hex);
        }
        break;
    case SH_PICK:
        if (enter) {
            std::wstring hex;
            sh_get_hair(s, g_shm.part, hex);
            sh_picker_load(hex);
            g_shm.before = s;
            g_shm.picking = true;
        }
        break;
    case SH_BEARD:
        if (dir) cycle(s.beard);
        break;
    case SH_RESET:
        if (enter) s = ShSide{}, g_shm.dirty = true;
        break;
    case SH_KEEP:
        if (!repeat) g_shm.keep = !g_shm.keep, g_shm.keep_changed = true;
        break;
    case SH_KEY:
        if (enter) g_shm.binding = true;
        break;
    }
}

// x and y: 0..1 across the game's window
void sh_mouse(ShMouse what, float x, float y, int wheel, bool shift)
{
    std::lock_guard<std::mutex> hold(g_shm.lock);
    if (what == ShMouse::Up) {
        g_shm.drag = SH_DRAG_NONE;
        return;
    }
    if (!g_shm.open || g_shm.binding)
        return;
    const sh_ui::Layout at(g_shm.view_h, SH_ROWS);
    const float px = x * g_shm.view_w, py = y * g_shm.view_h;
    const bool on_menu = at.menu().has(px, py), on_picker = g_shm.picking && at.picker().has(px, py);
    int over = -1;
    for (int i = 0; i < SH_ROWS; ++i)
        if (at.row(i).has(px, py))
            over = i;

    if (what == ShMouse::Wheel) {
        if (on_picker) {
            g_shm.h = (g_shm.h + 360 + wheel * (shift ? 1 : 6)) % 360;
            sh_apply_picker();
        } else if (!on_menu)
            g_shm.dist = std::clamp(g_shm.dist * (wheel > 0 ? 0.9f : 1.f / 0.9f), 0.6f, 3.5f);
        else if (!g_shm.picking && (over == SH_TONE || over == SH_WARMTH || over == SH_PART || over == SH_HAIR || over == SH_BEARD))
            g_shm.row = over, sh_act(wheel, false, shift ? 1 : 5, false);
        return;
    }
    if (what == ShMouse::Down) {
        if (on_picker) {
            if (at.on_wheel(px, py))
                g_shm.drag = SH_DRAG_WHEEL;
            else if (at.square().has(px, py))
                g_shm.drag = SH_DRAG_SQUARE;
            else if (at.ok().has(px, py))
                sh_picker_close(true);
            else if (at.cancel().has(px, py))
                sh_picker_close(false);
            else
                for (int i = 0; i < static_cast<int>(g_shm.history.size()); ++i)
                    if (at.history(i).has(px, py)) {
                        sh_picker_load(g_shm.history[i]);
                        sh_set_hair(g_shm.side[g_shm.who], g_shm.part, g_shm.history[i]);  // the very same code, not a rounded one
                        g_shm.dirty = true;
                    }
        } else if (on_menu) {
            if (over < 0)
                return;
            sh_picker_close(true);  // a click in the list leaves the picker, keeping its colour
            g_shm.row = over;
            const bool value = over == SH_TONE || over == SH_WARMTH || over == SH_PART || over == SH_HAIR || over == SH_BEARD;
            if (value) {
                const int dir = at.less(over).has(px, py) ? -1 : at.more(over).has(px, py) ? 1 : 0;
                if (dir)
                    sh_act(dir, false, shift ? 1 : 5, false);
            } else
                sh_act(0, true, 0, false);
        } else
            g_shm.drag = SH_DRAG_VIEW, g_shm.drag_x = x;
    }
    if (g_shm.drag == SH_DRAG_WHEEL && g_shm.picking)
        g_shm.h = at.hue_at(px, py), sh_apply_picker();
    else if (g_shm.drag == SH_DRAG_SQUARE && g_shm.picking)
        at.square_at(px, py, g_shm.sat, g_shm.val), sh_apply_picker();
    else if (g_shm.drag == SH_DRAG_VIEW) {
        g_shm.yaw = std::remainder(g_shm.yaw - (x - g_shm.drag_x) * 540.f, 360.f);  // the whole width: a turn and a half
        g_shm.drag_x = x;
    }
}

void VISE_CALL sh_on_key(void*, uint32_t vk, int32_t down, uint32_t mods)
{
    if (!down)
        return;
    std::lock_guard<std::mutex> hold(g_shm.lock);
    const bool repeat = (mods & VISE_KEY_MOD_REPEAT) != 0;
    if (g_shm.binding) {  // the next key is the new menu key; Esc or Backspace leave it as it was
        if (repeat)
            return;
        if (vk == VK_ESCAPE || vk == VK_BACK)
            g_shm.binding = false;
        else if (!sh_key_taken(vk))
            g_shm.menu_key = static_cast<int>(vk), g_shm.binding = false, g_shm.key_changed = true;
        return;
    }
    if (static_cast<int>(vk) == g_shm.menu_key) {
        if (!repeat)
            sh_menu_toggle();
        return;
    }
    if (!g_shm.open)
        return;
    const bool fine = (mods & VISE_KEY_MOD_SHIFT) != 0;
    if (g_shm.picking) {
        const int step = fine ? 1 : 4;
        if (vk == VK_BACK) {  // as it was before
            sh_picker_close(false);
            return;
        }
        if (vk == VK_RETURN) {
            if (!repeat)
                sh_picker_close(true);
            return;
        }
        if (vk == VK_LEFT || vk == VK_NUMPAD4)
            g_shm.sat = std::max(0, g_shm.sat - step);
        else if (vk == VK_RIGHT || vk == VK_NUMPAD6)
            g_shm.sat = std::min(100, g_shm.sat + step);
        else if (vk == VK_UP || vk == VK_NUMPAD8)
            g_shm.val = std::min(100, g_shm.val + step);
        else if (vk == VK_DOWN || vk == VK_NUMPAD2)
            g_shm.val = std::max(0, g_shm.val - step);
        else if (vk == 'Q')
            g_shm.h = (g_shm.h + 360 - (fine ? 1 : 6)) % 360;
        else if (vk == 'E')
            g_shm.h = (g_shm.h + (fine ? 1 : 6)) % 360;
        else
            return;
        sh_apply_picker();
        return;
    }
    if (vk == VK_BACK) {
        sh_menu_toggle();
        return;
    }
    if (vk == 'Q' || vk == 'E') {  // turn around the character
        g_shm.yaw = std::remainder(g_shm.yaw + (vk == 'Q' ? 1.f : -1.f) * (fine ? 3.f : 12.f), 360.f);
        return;
    }
    if (vk == VK_UP || vk == VK_NUMPAD8) {
        g_shm.row = (g_shm.row + SH_ROWS - 1) % SH_ROWS;
        return;
    }
    if (vk == VK_DOWN || vk == VK_NUMPAD2) {
        g_shm.row = (g_shm.row + 1) % SH_ROWS;
        return;
    }
    const int dir = vk == VK_LEFT || vk == VK_NUMPAD4 ? -1 : vk == VK_RIGHT || vk == VK_NUMPAD6 ? 1 : 0;
    const bool enter = vk == VK_RETURN && !repeat;
    if (dir || enter)
        sh_act(dir, enter, fine ? 1 : 5, repeat);
}

// the hue wheel and, inside it to the right, the square of strength (across) and brightness (up)
void sh_draw_picker(const vise_draw_api_v1* d, const sh_ui::Layout& at, int h, int sat, int val, const std::vector<std::wstring>& history)
{
    const sh_ui::Rect p = at.picker();
    const float x = p.x, y = p.y, k = at.k, w = p.w, ht = p.h;
    d->draw_rect(d->ctx, x, y, w, ht, 0.05f, 0.05f, 0.07f, 0.92f, 8 * k);
    const float cx = at.wheel_x(), cy = at.wheel_y(), r0 = at.wheel_inner(), r1 = at.wheel_outer();
    float c[3];
    for (int a = 0; a < 360; a += 2) {
        const float t = a * 3.14159265f / 180.f;
        hc_rgb(a, 100, 100, c);
        d->draw_line(d->ctx, cx + std::cos(t) * r0, cy - std::sin(t) * r0, cx + std::cos(t) * r1, cy - std::sin(t) * r1, c[0], c[1], c[2], 1.f, 5 * k);
    }
    const float t = h * 3.14159265f / 180.f, mid = (r0 + r1) / 2;
    d->draw_rect_outline(d->ctx, cx + std::cos(t) * mid - 9 * k, cy - std::sin(t) * mid - 9 * k, 18 * k, 18 * k, 1.f, 1.f, 1.f, 1.f, 9 * k, 3 * k);
    hc_rgb(h, sat, val, c);
    d->draw_rect(d->ctx, cx - 32 * k, cy - 32 * k, 64 * k, 64 * k, c[0], c[1], c[2], 1.f, 32 * k);

    const float qx = at.square().x, qy = at.square().y, q = at.square().w;
    hc_rgb(h, 100, 100, c);
    if (d->size >= offsetof(vise_draw_api_v1, destroy_canvas) + sizeof(void*) && d->draw_rect_gradient) {
        d->draw_rect_gradient(d->ctx, qx, qy, q, q, 1, 1, 1, 1, c[0], c[1], c[2], 1, VISE_GRADIENT_HORIZONTAL);
        d->draw_rect_gradient(d->ctx, qx, qy, q, q, 0, 0, 0, 0, 0, 0, 0, 1, VISE_GRADIENT_VERTICAL);
    } else {  // an older overlay: the square in blocks
        constexpr int N = 28;
        for (int i = 0; i < N; ++i)
            for (int j = 0; j < N; ++j) {
                hc_rgb(h, i * 100 / (N - 1), 100 - j * 100 / (N - 1), c);
                d->draw_rect(d->ctx, qx + q * i / N, qy + q * j / N, q / N + 1, q / N + 1, c[0], c[1], c[2], 1.f, 0);
            }
    }
    const float px = qx + q * sat / 100.f, py = qy + q * (100 - val) / 100.f, dot = val > 60 && sat < 40 ? 0.f : 1.f;
    d->draw_rect_outline(d->ctx, px - 7 * k, py - 7 * k, 14 * k, 14 * k, dot, dot, dot, 1.f, 7 * k, 2.5f * k);
    auto say = [&](float tx, float ty, const std::string& s, float size, float shade, int align) {
        d->draw_text(d->ctx, tx, ty, vise_str_view_t{s.data(), s.size()}, size * k, shade, shade, shade, 1.f, align);
    };
    say(at.history(0).x, y + 268 * k, "Recent colors", 0.85f, 0.9f, VISE_TEXT_ALIGN_LEFT);
    for (int i = 0; i < sh_ui::HISTORY; ++i) {
        const sh_ui::Rect r = at.history(i);
        unsigned cr = 0, cg = 0, cb = 0;
        if (i < static_cast<int>(history.size()) && swscanf(history[i].c_str(), L"#%2x%2x%2x", &cr, &cg, &cb) == 3)
            d->draw_rect(d->ctx, r.x, r.y, r.w, r.h, cr / 255.f, cg / 255.f, cb / 255.f, 1.f, 4 * k);
        else
            d->draw_rect(d->ctx, r.x, r.y, r.w, r.h, 1.f, 1.f, 1.f, 0.08f, 4 * k);  // still empty
    }
    for (const auto& [r, name] : {std::pair{at.ok(), "OK"}, std::pair{at.cancel(), "Cancel"}}) {
        d->draw_rect(d->ctx, r.x, r.y, r.w, r.h, 0.85f, 0.25f, 0.55f, 0.55f, 4 * k);
        say(r.x + r.w / 2, r.y + 5 * k, name, 1.f, 1.f, VISE_TEXT_ALIGN_CENTER);
    }
    say(x + 16 * k, y + 342 * k, "Mouse or arrows: square   Q/E: wheel   Shift: fine   Enter: OK   Backspace: cancel", 0.75f, 0.75f, VISE_TEXT_ALIGN_LEFT);
}

void VISE_CALL sh_on_hud(void*, const vise_draw_api_v1* d)
{
    if (!d || !d->draw_rect || !d->draw_text)
        return;
    ShSide s;
    int row = 0, who = 0, key = 0;
    bool keep = true, binding = false, picking = false;
    int part = 0, ph = 0, ps = 0, pv = 0;
    std::vector<std::wstring> history;
    {
        std::lock_guard<std::mutex> hold(g_shm.lock);
        g_shm.view_w = d->viewport_width, g_shm.view_h = d->viewport_height;
        if (!g_shm.open)
            return;
        row = g_shm.row, who = g_shm.who, keep = g_shm.keep, key = g_shm.menu_key, binding = g_shm.binding;
        picking = g_shm.picking, part = g_shm.part, ph = g_shm.h, ps = g_shm.sat, pv = g_shm.val;
        s = g_shm.side[who];
        history = g_shm.history;
    }
    const sh_ui::Layout at(d->viewport_height, SH_ROWS);
    const float k = at.k;
    const float x = at.menu().x, y = at.menu().y, w = at.menu().w, line = 36 * k;
    auto text = [&](float tx, float ty, const std::string& t, float shade, int align) {
        d->draw_text(d->ctx, tx, ty, vise_str_view_t{t.data(), t.size()}, 1.15f * k, shade, shade, shade, 1.f, align);
    };
    d->draw_rect(d->ctx, x, y, w, line * (SH_ROWS + 2.4f), 0.05f, 0.05f, 0.07f, 0.9f, 8 * k);
    text(x + 16 * k, y + 10 * k, "SkinHairColor", 1.f, VISE_TEXT_ALIGN_LEFT);

    auto colour_name = [](const std::wstring& hex) -> std::string {
        const int i = sh_preset_of(hex);
        if (i >= 0)
            return SH_PRESETS[i].name;
        std::string out;
        for (const wchar_t c : hex)
            out += static_cast<char>(c);
        return out;
    };
    const char* labels[SH_ROWS] = {"Character", "Skin tone", "Skin warmth", "Hair part", "Hair color", "Custom color", "Beard & brows", "Reset character", "Keep settings", "Menu key"};
    std::wstring chosen;
    const bool same = sh_get_hair(s, part, chosen);
    const std::string values[SH_ROWS] = {who ? "Jason" : "Lucia", std::to_string(s.tone), std::to_string(s.warmth), SH_PART_NAMES[part],
                                         same ? colour_name(chosen) : "Mixed", "Press Enter", colour_name(s.beard),     "Press Enter",          keep ? "ON" : "OFF",
                                         binding ? "Press a key..." : sh_key_name(key)};
    for (int i = 0; i < SH_ROWS; ++i) {
        const float ry = y + line * (i + 1.2f);
        if (i == row)
            d->draw_rect(d->ctx, x + 8 * k, ry - 4 * k, w - 16 * k, line - 4 * k, 0.85f, 0.25f, 0.55f, 0.55f, 4 * k);
        text(x + 16 * k, ry + 3 * k, labels[i], 0.95f, VISE_TEXT_ALIGN_LEFT);
        text(x + w - 76 * k, ry + 3 * k, values[i], 1.f, VISE_TEXT_ALIGN_RIGHT);
        if (i == SH_TONE || i == SH_WARMTH || i == SH_PART || i == SH_HAIR || i == SH_BEARD) {  // for the mouse
            text(at.less(i).x + 15 * k, ry + 3 * k, "<", 0.8f, VISE_TEXT_ALIGN_CENTER);
            text(at.more(i).x + 15 * k, ry + 3 * k, ">", 0.8f, VISE_TEXT_ALIGN_CENTER);
        }
        const std::wstring* hex = i == SH_HAIR && same ? &chosen : i == SH_BEARD ? &s.beard : nullptr;
        unsigned r = 0, g = 0, b = 0;
        if (hex && swscanf(hex->c_str(), L"#%2x%2x%2x", &r, &g, &b) == 3)
            d->draw_rect(d->ctx, x + w - 66 * k, ry + 2 * k, 24 * k, 22 * k, r / 255.f, g / 255.f, b / 255.f, 1.f, 3 * k);
    }
    for (int i = 0; i < 4; ++i) {  // the four parts side by side, roots first, beside "Hair part"
        unsigned r = 0, g = 0, b = 0;
        if (swscanf(s.hair[i].c_str(), L"#%2x%2x%2x", &r, &g, &b) == 3)
            d->draw_rect(d->ctx, x + w - 204 * k + i * 16 * k, y + line * (SH_PART + 1.2f) + 4 * k, 14 * k, 18 * k, r / 255.f, g / 255.f, b / 255.f, 1.f, 2 * k);
    }
    if (picking && d->draw_line && d->draw_rect_outline)
        sh_draw_picker(d, at, ph, ps, pv, history);
    const std::string help = binding ? "Press the new menu key (Esc cancels)"
                                     : "Q/E or drag: turn   Wheel: zoom   " + sh_key_name(key) + "/Backspace: close";
    d->draw_text(d->ctx, x + 16 * k, y + line * (SH_ROWS + 1.4f), vise_str_view_t{help.data(), help.size()}, 0.85f * k, 0.65f, 0.65f, 0.7f, 1.f,
                 VISE_TEXT_ALIGN_LEFT);
}

// ---- the file -------------------------------------------------------------------------------------------------------
std::wstring sh_ini() { return (g_dir / L"SkinHairColor.ini").wstring(); }

ShSide sh_read_side(const std::wstring& ini, const wchar_t* section)
{
    auto text = [&](const wchar_t* key) {
        wchar_t t[32] = {};
        GetPrivateProfileStringW(section, key, L"", t, 32, ini.c_str());
        return std::wstring(t);
    };
    auto number = [&](const wchar_t* key) { return std::clamp(static_cast<int>(wcstol(text(key).c_str(), nullptr, 10)), -100, 100); };
    auto colour = [&](const wchar_t* key) {
        const std::wstring t = text(key);
        unsigned r = 0, g = 0, b = 0;
        return t.size() == 7 && swscanf(t.c_str(), L"#%2x%2x%2x", &r, &g, &b) == 3 ? t : std::wstring();
    };
    ShSide s;
    s.tone = number(L"skin_tone");
    s.warmth = number(L"skin_warmth");
    const std::wstring all = colour(L"hair_color");  // one colour for all of it, as the first version wrote it
    for (int i = 0; i < 4; ++i) {
        s.hair[i] = colour(SH_PART_KEYS[i]);
        if (s.hair[i].empty())
            s.hair[i] = all;
    }
    s.beard = colour(L"beard_brow_color");
    return s;
}

bool sh_write_side(const std::wstring& ini, const wchar_t* section, const ShSide& s)
{
    auto put = [&](const wchar_t* key, const std::wstring& v) { return WritePrivateProfileStringW(section, key, v.c_str(), ini.c_str()) != 0; };
    bool ok = put(L"skin_tone", std::to_wstring(s.tone));
    ok = put(L"skin_warmth", std::to_wstring(s.warmth)) && ok;
    ok = put(L"hair_color", L"") && ok;  // else it would fill a part set back to "Original" again
    for (int i = 0; i < 4; ++i)
        ok = put(SH_PART_KEYS[i], s.hair[i]) && ok;
    return put(L"beard_brow_color", s.beard) && ok;
}

// The file is read at the start and again when somebody else changes it; the menu's choices are written while "keep" is on.
void sh_file_tick()
{
    static bool first = true;
    static std::filesystem::file_time_type seen{};
    static double next = 0, save_at = -1;
    const std::wstring ini = sh_ini();
    auto stamp = [&] {
        std::error_code ec;
        const auto t = std::filesystem::last_write_time(ini, ec);
        return ec ? std::filesystem::file_time_type{} : t;
    };
    std::lock_guard<std::mutex> hold(g_shm.lock);
    if (g_shm.keep_changed) {
        g_shm.keep_changed = false;
        WritePrivateProfileStringW(L"menu", L"keep", g_shm.keep ? L"1" : L"0", ini.c_str());
        if (g_shm.keep)
            g_shm.dirty = true;
        seen = stamp();
    }
    if (g_shm.key_changed) {  // saved also with "keep" off: it is not a colour
        g_shm.key_changed = false;
        WritePrivateProfileStringW(L"menu", L"key", sh_ui::key_text(g_shm.menu_key).c_str(), ini.c_str());
        seen = stamp();
    }
    if (g_shm.history_changed) {  // saved also with "keep" off: it is not what the character wears
        g_shm.history_changed = false;
        WritePrivateProfileStringW(L"menu", L"history", sh_ui::join(g_shm.history).c_str(), ini.c_str());
        seen = stamp();
    }
    if (g_shm.dirty) {
        g_shm.dirty = false;
        save_at = g_shm.keep ? g_now + 0.5 : -1;  // half a second after the last press, not at every step of a slider
    }
    if (save_at >= 0 && g_now >= save_at) {
        save_at = -1;
        if (!sh_write_side(ini, L"lucia", g_shm.side[0]) || !sh_write_side(ini, L"jason", g_shm.side[1]))
            logf("menu: the settings could not be saved (error %lu) - is the file read-only?", GetLastError());
        seen = stamp();
    }
    if (g_now < next || save_at >= 0)
        return;
    next = g_now + 1.0;
    const auto now = stamp();
    if (!first && now == seen)
        return;
    seen = now;
    g_shm.keep = GetPrivateProfileIntW(L"menu", L"keep", 1, ini.c_str()) != 0;
    wchar_t key_name[32] = {};
    GetPrivateProfileStringW(L"menu", L"key", L"F7", key_name, 32, ini.c_str());
    const int key = sh_ui::key_code(key_name);
    const bool usable = key && !sh_key_taken(static_cast<uint32_t>(key));
    if (!usable)
        logf("menu: the key in the ini file cannot be used, F7 opens the menu");
    g_shm.menu_key = usable ? key : VK_F7;
    wchar_t history[64] = {};
    GetPrivateProfileStringW(L"menu", L"history", L"", history, 64, ini.c_str());
    g_shm.history = sh_ui::split(history);
    if (!first || g_shm.keep) {  // with "keep" off the game starts with the original colours
        g_shm.side[0] = sh_read_side(ini, L"lucia");
        g_shm.side[1] = sh_read_side(ini, L"jason");
    }
    first = false;
}

// ---- the hair's own colours ------------------------------------------------------------------------------------------
// A part left at "Original" needs the colours the game gave this hair. They are read from the game's set for it: the one
// named on the hair, or, when ours is on it, the one kept from before (g_hc_orig).
HcMapColours g_sh_own[2];
bool g_sh_have_own[2] = {};

bool sh_read_own(uintptr_t ped, HcMapColours& out)
{
    static std::vector<HcHair> hair;
    if (!hc_walk(ped, hair))
        return false;
    uint32_t key = 0;
    for (const auto& x : hair) {
        uint32_t name = 0;
        if (x.target != 0 || !rd(x.inst + 0x1F0, name) || !name)
            continue;
        if (hc_is_ours(name)) {
            const auto it = g_hc_orig.find(x.handle);
            if (it == g_hc_orig.end())
                continue;
            name = it->second.orig;
        }
        if (!key || x.place == 0x864B03AEu)  // the hairstyle itself decides
            key = name;
        if (x.place == 0x864B03AEu)
            break;
    }
    uintptr_t node = 0;
    uint32_t names[4];
    if (!key || hc_find(HC_SET_MAP, key, node) != 1 || !safe_read(node + HC_SET_MAP.rec + 4, names, sizeof names))
        return false;
    HcMapColours fresh;
    for (int i = 0; i < 4; ++i)
        if (hc_find(HC_RAMP_MAP, names[i], node) != 1 || !safe_read(node + HC_RAMP_MAP.rec + HC_R_PX, fresh.px[i], sizeof fresh.px[i]))
            return false;
    out = fresh;
    return true;
}

void sh_own_tick()
{
    static double next = 0;
    if (g_hc_state != 1 || g_now < next)
        return;
    next = g_now + 0.5;
    sk_each_ped([&](uintptr_t p, uint64_t m) {
        const int who = m == CC_DOLL_JASON ? 1 : m == CC_DOLL_MODEL || m == g_lucia_model ? 0 : -1;
        if (who >= 0 && sh_read_own(p, g_sh_own[who]))
            g_sh_have_own[who] = true;
    });
}

// The colours of the head's hair: the game's own, with the chosen parts painted over. Off when nothing is chosen, and
// for the moment until the game's own are known when only some parts are.
HcCol sh_hair(const ShSide& s, int who)
{
    int set = 0;
    for (const auto& hex : s.hair)
        set += !hex.empty();
    HcCol c;
    if (!set || (set < 4 && !g_sh_have_own[who]))
        return c;
    c.on = c.mapped = true;
    if (g_sh_have_own[who])
        c.colours = g_sh_own[who];
    for (int i = 0; i < 4; ++i) {
        unsigned r = 0, g = 0, b = 0;
        if (swscanf(s.hair[i].c_str(), L"#%2x%2x%2x", &r, &g, &b) != 3)
            continue;
        int h = 0, sat = 0, val = 0;
        hc_hsv(static_cast<int>(r), static_cast<int>(g), static_cast<int>(b), h, sat, val);
        hc_paint(c, {0, i + 1}, h, sat, val);
    }
    return c;
}

// ---- VISE -----------------------------------------------------------------------------------------------------------
vise_handle_t g_sh_hud{}, g_sh_key{};
bool g_sh_hud_on = false, g_sh_key_on = false;

void sh_mouse_start();  // skin_hair_mouse.inc
void sh_menu_start()
{
    static bool tried = false;
    if (tried)
        return;
    tried = true;
    const auto hud = g_host.register_hud(sh_on_hud, nullptr, &g_sh_hud);
    g_sh_hud_on = hud == VISE_OK;
    vise_status_t key = VISE_ERR_NOT_SUPPORTED;
    if (g_sh_hud_on)  // no keys for a menu nobody can see
        key = g_host.register_key(sh_on_key, nullptr, &g_sh_key);
    g_sh_key_on = key == VISE_OK;
    if (g_sh_hud_on && g_sh_key_on)
        sh_mouse_start();
    logf("menu: %s (draw %d, keys %d)", g_sh_hud_on && g_sh_key_on ? "ready" : "not available, use the ini file", static_cast<int>(hud), static_cast<int>(key));
}

void sh_menu_stop()
{
    if (g_sh_key_on)
        g_host.unregister_key(g_sh_key);
    if (g_sh_hud_on)
        g_host.unregister_hud(g_sh_hud);
    g_sh_key_on = g_sh_hud_on = false;
}

// While the menu is open the character stands and looks ahead: no walking, attacking or turning the game's camera.
// This game names its controls by the hash of their name (as cc_menu_controls in creator.inc does), not by GTA V's
// numbers. A request lasts one frame, so nothing can stay blocked after the menu closes. Pausing is left alone.
vise::NativeHandle g_sh_still{};  // whose head we hold, until it is given back

void sh_release_player()
{
    const auto ped = g_sh_still;
    g_sh_still = {};
    if (ped.valid() && exists(ped))
        ent_call(vise::natives::PED::SET_PED_CAN_HEAD_IK, ped, 1);
}

void sh_menu_hold_controls()
{
    bool open = false;
    {
        std::lock_guard<std::mutex> hold(g_shm.lock);
        open = g_shm.open;
    }
    if (!open) {
        sh_release_player();
        return;
    }
    static constexpr const char* GAME[] = {
        "input_move_lr", "input_move_ud", "input_move_up_only", "input_move_down_only", "input_move_left_only",
        "input_move_right_only", "input_look_lr", "input_look_ud", "input_look_behind", "input_next_camera",
        "input_next_camera_alt", "input_sprint", "input_jump", "input_duck", "input_cover", "input_enter", "input_reload",
        "input_aim", "input_attack", "input_melee_attack", "input_context", "input_context_secondary", "input_context_a",
        "input_context_b", "input_phone", "input_map", "input_open_wheel_menu", "input_character_wheel",
        "input_show_switch_character", "input_switch_character", "input_switch_character_alt", "input_vehicle_accelerate",
        "input_vehicle_brake", "input_vehicle_move_lr", "input_vehicle_handbrake", "input_vehicle_exit",
        "input_vehicle_attack", "input_frontend_up", "input_frontend_down", "input_frontend_left", "input_frontend_right",
        "input_frontend_accept", "input_frontend_cancel",
    };
    static constexpr const char* MENUS[] = {  // game menus and scripts read group 2
        "input_game_menu_up", "input_game_menu_down", "input_game_menu_left", "input_game_menu_right",
        "input_game_menu_accept", "input_game_menu_cancel", "input_script_pad_up", "input_script_pad_down",
        "input_script_pad_left", "input_script_pad_right",
    };
    auto disable = [](int group, const char* name) {
        vise::NativeCall nc{};
        nc.push_i32(group);
        nc.push_u32(cc_input_hash(name));
        nc.push_bool(true);
        call(vise::natives::PAD::DISABLE_CONTROL_ACTION, nc);
    };
    for (const char* name : GAME)
        disable(0, name);
    for (const char* name : MENUS)
        disable(2, name);

    // the head follows where the game's camera looks: not while the menu is open
    const auto me = real_player_ped();
    if (!me.valid() || !exists(me))
        return;
    if (g_sh_still.valid() && !same_h(g_sh_still, me))
        sh_release_player();  // another character is played now
    g_sh_still = me;
    ent_call(vise::natives::PED::SET_PED_CAN_HEAD_IK, me, 0);
    vise::NativeCall look{};
    look.push_handle(me);
    call(vise::natives::TASK::TASK_CLEAR_LOOK_AT, look);
}
