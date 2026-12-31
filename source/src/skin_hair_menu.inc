// skin_hair_menu.inc - the small F7 menu of SkinHairColor, drawn with VISE's HUD and keyboard callbacks.
// The callbacks run on other threads than the game's scripts: they only touch g_shm under its mutex.
// The file is written and the game is called from sh_tick alone.
struct ShSide {
    int tone = 0, warmth = 0;             // -100..100
    std::wstring hair, beard;             // "#RRGGBB" or empty: the game's own
};
struct ShState {
    std::mutex lock;
    ShSide side[2];                       // 0 Lucia, 1 Jason
    bool keep = true;                     // on: what is chosen is saved and comes back every time the game starts
    bool open = false, dirty = false, keep_changed = false;
    int row = 0, who = 0;
    int menu_key = VK_F7;
    bool binding = false, key_changed = false;  // waiting for the new menu key; it was just chosen
};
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
enum { SH_WHO, SH_TONE, SH_WARMTH, SH_HAIR, SH_BEARD, SH_RESET, SH_KEEP, SH_KEY, SH_ROWS };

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
    case VK_NUMPAD2: case VK_NUMPAD4: case VK_NUMPAD6: case VK_NUMPAD8:
    case VK_SHIFT: case VK_CONTROL: case VK_MENU: case VK_LSHIFT: case VK_RSHIFT: case VK_LCONTROL: case VK_RCONTROL:
    case VK_LMENU: case VK_RMENU: case VK_LWIN: case VK_RWIN:
        return true;
    }
    return vk < 8 || vk > 254;  // mouse buttons and no key at all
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
            g_shm.open = !g_shm.open;
        return;
    }
    if (!g_shm.open)
        return;
    if (vk == VK_BACK) {
        g_shm.open = false;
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
    if (!dir && !enter)
        return;
    ShSide& s = g_shm.side[g_shm.who];
    const int step = (mods & VISE_KEY_MOD_SHIFT) ? 1 : 5;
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
    case SH_HAIR:
        if (dir) cycle(s.hair);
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

void VISE_CALL sh_on_hud(void*, const vise_draw_api_v1* d)
{
    if (!d || !d->draw_rect || !d->draw_text)
        return;
    ShSide s;
    int row = 0, who = 0, key = 0;
    bool keep = true, binding = false;
    {
        std::lock_guard<std::mutex> hold(g_shm.lock);
        if (!g_shm.open)
            return;
        row = g_shm.row, who = g_shm.who, keep = g_shm.keep, key = g_shm.menu_key, binding = g_shm.binding;
        s = g_shm.side[who];
    }
    const float k = std::max(0.75f, d->viewport_height / 1080.f);
    const float x = 40 * k, y = 120 * k, w = 430 * k, line = 36 * k;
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
    const char* labels[SH_ROWS] = {"Character", "Skin tone", "Skin warmth", "Hair color", "Beard & brows", "Reset character", "Keep settings", "Menu key"};
    const std::string values[SH_ROWS] = {who ? "Jason" : "Lucia", std::to_string(s.tone), std::to_string(s.warmth), colour_name(s.hair),
                                         colour_name(s.beard),     "Press Enter",          keep ? "ON" : "OFF",
                                         binding ? "Press a key..." : sh_key_name(key)};
    for (int i = 0; i < SH_ROWS; ++i) {
        const float ry = y + line * (i + 1.2f);
        if (i == row)
            d->draw_rect(d->ctx, x + 8 * k, ry - 4 * k, w - 16 * k, line - 4 * k, 0.85f, 0.25f, 0.55f, 0.55f, 4 * k);
        text(x + 16 * k, ry + 3 * k, labels[i], 0.95f, VISE_TEXT_ALIGN_LEFT);
        text(x + w - 52 * k, ry + 3 * k, values[i], 1.f, VISE_TEXT_ALIGN_RIGHT);
        const std::wstring* hex = i == SH_HAIR ? &s.hair : i == SH_BEARD ? &s.beard : nullptr;
        unsigned r = 0, g = 0, b = 0;
        if (hex && swscanf(hex->c_str(), L"#%2x%2x%2x", &r, &g, &b) == 3)
            d->draw_rect(d->ctx, x + w - 42 * k, ry + 2 * k, 24 * k, 22 * k, r / 255.f, g / 255.f, b / 255.f, 1.f, 3 * k);
    }
    const std::string help = binding ? "Press the new menu key (Esc cancels)"
                                     : "Up/Down select  Left/Right change  " + sh_key_name(key) + "/Backspace close";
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
    s.hair = colour(L"hair_color");
    s.beard = colour(L"beard_brow_color");
    return s;
}

bool sh_write_side(const std::wstring& ini, const wchar_t* section, const ShSide& s)
{
    auto put = [&](const wchar_t* key, const std::wstring& v) { return WritePrivateProfileStringW(section, key, v.c_str(), ini.c_str()) != 0; };
    bool ok = put(L"skin_tone", std::to_wstring(s.tone));
    ok = put(L"skin_warmth", std::to_wstring(s.warmth)) && ok;
    ok = put(L"hair_color", s.hair) && ok;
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
        WritePrivateProfileStringW(L"menu", L"key", std::to_wstring(g_shm.menu_key).c_str(), ini.c_str());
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
    const int key = static_cast<int>(GetPrivateProfileIntW(L"menu", L"key", VK_F7, ini.c_str()));
    g_shm.menu_key = key > 0 && key < 256 ? key : VK_F7;
    if (!first || g_shm.keep) {  // with "keep" off the game starts with the original colours
        g_shm.side[0] = sh_read_side(ini, L"lucia");
        g_shm.side[1] = sh_read_side(ini, L"jason");
    }
    first = false;
}

// ---- VISE -----------------------------------------------------------------------------------------------------------
vise_handle_t g_sh_hud{}, g_sh_key{};
bool g_sh_hud_on = false, g_sh_key_on = false;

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

// while the menu is open the arrows do not also work the phone
void sh_menu_hold_phone()
{
    {
        std::lock_guard<std::mutex> hold(g_shm.lock);
        if (!g_shm.open)
            return;
    }
    for (const int action : {27, 172, 173, 174, 175, 176, 177}) {
        vise::NativeCall nc{};
        nc.push_i32(0);
        nc.push_i32(action);
        nc.push_bool(true);
        call(vise::natives::PAD::DISABLE_CONTROL_ACTION, nc);
    }
}
