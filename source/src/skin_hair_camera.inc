// skin_hair_camera.inc - while the menu is open the picture is of the played character from the chest up, standing in
// the right part of the screen, clear of the menu. It uses the editor's own view hook (creator.inc: g_cv); no script
// camera is made and the character is not moved: the camera goes around them.
void sh_camera_off()
{
    g_cv.on = 0;
}

void sh_camera_tick()
{
    static uintptr_t held = 0;
    static float face = 0, at[3] = {};
    static bool failed = false;
    bool open = false;
    float yaw = 0, dist = 1.3f, aspect = 16.f / 9.f;
    {
        std::lock_guard<std::mutex> hold(g_shm.lock);
        open = g_shm.open;
        yaw = g_shm.yaw, dist = g_shm.dist;
        if (g_shm.view_h > 0)
            aspect = g_shm.view_w / g_shm.view_h;
    }
    const uintptr_t me = open ? real_player_ptr() : 0;
    StSkel s;
    float head[3] = {};
    bool ok = me && site_ok(S_BONE_ID_TO_IDX) && site_ok(S_SKEL_WORLD_POS) && st_open(me, s);
    if (ok) {
        const int b = un_bone_idx(s.obj, st_bone_id("skel_head"));
        StV4 w;
        ok = b >= 0 && st_world_pos(s.obj, b, w) && std::isfinite(w.x + w.y + w.z);
        if (ok)
            head[0] = w.x, head[1] = w.y, head[2] = w.z - 0.13f;  // the middle of a chest-up picture
    }
    if (!ok) {
        sh_camera_off();
        held = 0;
        return;
    }
    if (held != me) {
        const std::string why = cv_hooks_install();
        float em[8] = {};
        if (!why.empty() || !safe_read(s.emtx, em, sizeof em) || std::hypot(em[0], em[1]) < .001f) {
            if (!failed)
                logf("menu camera: not on - %s", why.empty() ? "the character's facing cannot be read" : why.c_str());
            failed = true;
            return;
        }
        face = std::atan2(em[1], em[0]) + 1.5707963f;
        std::copy_n(head, 3, at);
        held = me;
        ++g_cv.cut;
    }
    for (int i = 0; i < 3; ++i)  // the body breathes and sways; the picture follows slowly
        at[i] += (head[i] - at[i]) * 0.08f;
    constexpr float FOV = 32.f, RIGHT = 0.75f;  // where the character stands, as a part of the screen's width
    g_cv.tx = at[0], g_cv.ty = at[1], g_cv.tz = at[2];
    g_cv.head = face + yaw * 0.01745329f;
    g_cv.pitch = 2.f * 0.01745329f;
    g_cv.dist = dist;
    g_cv.fov = FOV;
    g_cv.side = -std::tan(FOV * 0.5f * 0.01745329f) * aspect * (2 * RIGHT - 1);  // the camera steps left
    g_cv.farc = 0.f;
    g_cv.nearc = 0.05f;
    g_cv.on = 1;
}
