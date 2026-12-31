// skin_hair_only.inc - build MODMEE_SKIN_HAIR_ONLY: only the skin tone and the hair colour of Jason and Lucia.
// No editor, nothing about bodies or clothes. The choice comes from the F7 menu (skin_hair_menu.inc) or from
// SkinHairColor.ini beside the mod.
struct ShColours {
    int tone = 0, warmth = 0;  // -100..100
    HcSpec hair;               // [0] hair, [1] beard and eyebrows
};

// "#RRGGBB" into a colour of the hair module; empty leaves the game's own
HcCol sh_colour(const std::wstring& hex)
{
    HcCol c;
    unsigned r = 0, g = 0, b = 0;
    if (swscanf(hex.c_str(), L"#%2x%2x%2x", &r, &g, &b) == 3) {
        hc_hsv(static_cast<int>(r), static_cast<int>(g), static_cast<int>(b), c.h, c.s, c.v);
        c.on = true;
        hc_clamp(c);
    }
    return c;
}

ShColours sh_colours(const ShSide& s, int who)
{
    ShColours out;
    out.tone = s.tone;
    out.warmth = s.warmth;
    out.hair.t[0] = sh_hair(s, who);
    out.hair.t[1] = sh_colour(s.beard);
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
    sh_menu_start();
    sh_file_tick();
    if (in_load()) {
        sh_camera_off();
        return;
    }
    sh_menu_hold_controls();
    STEADY("menu camera", sh_camera_tick(););

    sh_own_tick();
    ShColours lucia, jason;
    {
        std::lock_guard<std::mutex> hold(g_shm.lock);
        lucia = sh_colours(g_shm.side[0], 0);
        jason = sh_colours(g_shm.side[1], 1);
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
