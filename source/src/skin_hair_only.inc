// skin_hair_only.inc - build MODMEE_SKIN_HAIR_ONLY: only the skin tone and the hair colour of Jason and Lucia.
// No editor, no keys, nothing about bodies or clothes. The choice is read from SkinHairColor.ini beside the mod
// (again every second, so it can be changed while the game runs).
struct ShColours {
    int tone = 0, warmth = 0;  // -100..100
    HcSpec hair;               // [0] hair, [1] beard and eyebrows
};

// "#RRGGBB" into a colour of the hair module; anything else (also empty) leaves the game's own
HcCol sh_colour(const std::wstring& ini, const wchar_t* section, const wchar_t* key)
{
    wchar_t text[32] = {};
    GetPrivateProfileStringW(section, key, L"", text, 32, ini.c_str());
    HcCol c;
    unsigned r = 0, g = 0, b = 0;
    if (swscanf(text, L" #%2x%2x%2x", &r, &g, &b) == 3) {
        hc_hsv(static_cast<int>(r), static_cast<int>(g), static_cast<int>(b), c.h, c.s, c.v);
        c.on = true;
        hc_clamp(c);
    }
    return c;
}

ShColours sh_read(const std::wstring& ini, const wchar_t* section)
{
    auto number = [&](const wchar_t* key) {
        wchar_t text[16] = {};
        GetPrivateProfileStringW(section, key, L"0", text, 16, ini.c_str());
        return std::clamp(static_cast<int>(wcstol(text, nullptr, 10)), -100, 100);
    };
    ShColours out;
    out.tone = number(L"skin_tone");
    out.warmth = number(L"skin_warmth");
    out.hair.t[0] = sh_colour(ini, section, L"hair_color");
    out.hair.t[1] = sh_colour(ini, section, L"beard_brow_color");
    return out;
}

void sh_tick()
{
    if (!g_base) {
        if (!find_image())
            return;
        g_lucia_model = vise::game::model_hash64("player_lucia");
        logf("skin and hair only: game found");
    }
    if (in_load())
        return;

    static double next_read = 0;
    static ShColours lucia, jason;
    if (g_now >= next_read) {
        next_read = g_now + 1.0;
        const std::wstring ini = (g_dir / L"SkinHairColor.ini").wstring();
        lucia = sh_read(ini, L"lucia");
        jason = sh_read(ini, L"jason");
    }

    // skin: by model, only the story models of the two leads
    g_sk_test.clear();
    auto skin = [](uint64_t model, const ShColours& c) {
        if (model && (c.tone || c.warmth))
            g_sk_test[model] = sk_pair(c.tone, c.warmth);
    };
    skin(g_lucia_model, lucia);
    skin(CC_DOLL_MODEL, lucia);
    skin(CC_DOLL_JASON, jason);

    // hair
    const uintptr_t me = real_player_ptr();
    const uint64_t mine = me ? sk_model_of(me) : 0;
    if (HcMem* m = hc_mem(PERSCHAR_LUCIA)) {
        m->spec = lucia.hair;
        if (mine == g_lucia_model || mine == CC_DOLL_MODEL)
            m->model = mine;
        else if (!m->model)
            m->model = CC_DOLL_MODEL;
    }
    if (HcMem* m = hc_mem(PERSCHAR_JASON)) {
        m->spec = jason.hair;
        m->model = CC_DOLL_JASON;
    }

    STEADY("skin tone", sk_tick(););
    STEADY("hair colour", hc_tick(););
}
