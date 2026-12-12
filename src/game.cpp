#include "game.h"
#include <fstream>
#include <cstdio>

namespace {
std::string pathJoin(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    if (a.back() == '/') return a + b;
    return a + "/" + b;
}

bool fileExists(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return (bool)f;
}
} // namespace

bool Game::init(const GameOptions& opts) {
    opts_ = opts;
    screenshotMode_ = opts.screenshot;

    if (screenshotMode_) {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    }

    // Must be set before video/IME initialization.
    SDL_SetHint(SDL_HINT_IME_SHOW_UI, "0");
    SDL_SetHint(SDL_HINT_IME_INTERNAL_EDITING, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    // This is an action game, not a text field.  Leaving SDL text input active
    // lets desktop IMEs (fcitx/ibus) swallow WASD/E/R and turn them into pinyin.
    Uint32 wflags = screenshotMode_ ? SDL_WINDOW_HIDDEN : (SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    window_ = SDL_CreateWindow("暗蛆突围 · DARK MAGGOT BREAKOUT",
                               SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               (int)VIEW_W, (int)VIEW_H, wflags);
    if (!window_) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_StopTextInput();

    Uint32 rflags = screenshotMode_ ? SDL_RENDERER_SOFTWARE : (SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    renderer_ = SDL_CreateRenderer(window_, -1, rflags);
    if (!renderer_) {
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer_) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_RenderSetLogicalSize(renderer_, (int)VIEW_W, (int)VIEW_H);
    SDL_SetWindowMinimumSize(window_, 960, 600);

    char* baseRaw = SDL_GetBasePath();
    std::string base = baseRaw ? baseRaw : "";
    if (baseRaw) SDL_free(baseRaw);

    const std::string candidates[] = {
        pathJoin(base, "assets/font.bin"),
        pathJoin(base, "../assets/font.bin"),
        "assets/font.bin",
        "../assets/font.bin",
        pathJoin(base, "../../assets/font.bin"),
    };
    bool fontOk = false;
#ifdef __ANDROID__
    // On Android the font lives inside the APK's assets bundle and has no
    // real filesystem path; SDL_RWFromFile with the "assets/" prefix reads it
    // through the native asset manager.
    SDL_RWops* rw = SDL_RWFromFile("font.bin", "rb");
    if (!rw) {
        SDL_Log("font: android asset open failed: %s", SDL_GetError());
    } else {
        Sint64 sz = SDL_RWsize(rw);
        if (sz > 0 && sz < (Sint64)(1 << 30)) {
            std::vector<u8> buf((size_t)sz);
            size_t got = SDL_RWread(rw, buf.data(), 1, (size_t)sz);
            if (got == (size_t)sz && font_.loadMem(buf.data(), buf.size(), renderer_)) {
                assetPath_ = "font.bin";
                fontOk = true;
            } else {
                SDL_Log("font: android asset read failed got=%zu want=%lld", got, (long long)sz);
            }
        }
        SDL_RWclose(rw);
    }
#endif
    for (const auto& c : candidates) {
        if (fileExists(c) && font_.load(c, renderer_)) {
            assetPath_ = c;
            fontOk = true;
            break;
        }
    }
    if (!fontOk) {
        std::fprintf(stderr, "无法加载 assets/font.bin；请先运行 python3 tools/gen_font.py\n");
        return false;
    }

    ui_.init(renderer_, &font_, &input_, &audio_);
    if (!visual_.init(renderer_)) {
        std::fprintf(stderr, "visual init failed: %s\n", SDL_GetError());
        return false;
    }
    if (!audio_.init()) {
        std::fprintf(stderr, "audio disabled: %s\n", SDL_GetError());
    }

#ifdef __ANDROID__
    // On Android the executable directory (SDL_GetBasePath) is read-only; saves
    // must go to the app's private writable data dir via SDL_GetPrefPath, which
    // also creates the directory if missing.
    {
        char* prefRaw = SDL_GetPrefPath("maggot", "breakout");
        std::string saveDir = prefRaw ? prefRaw : base;
        if (prefRaw) SDL_free(prefRaw);
        savePath_ = pathJoin(saveDir, "save.dat");
    }
#else
    savePath_ = pathJoin(base, "save.dat");
#endif
    if (opts_.noSave) savePath_.clear();

    if (!screenshotMode_ && !opts_.noSave) {
        loadedSave_ = profile_.load(savePath_);
    }
    if (screenshotMode_) {
        // A deterministic, lived-in profile makes the documentation screens look real.
        profile_.coins = 12480;
        profile_.weapon = WPN_SMG;
        profile_.armorSlots[ASL_BODY] = ARM_PLATE;
        profile_.armorSlots[ASL_HELMET] = ARM_RIOT;
        profile_.armorSlots[ASL_RIG] = ARM_CHEST;
        profile_.armor = ARM_PLATE;
        profile_.helmet = ARM_RIOT;
        profile_.rig = ARM_CHEST;
        profile_.backpack = 2;
        profile_.ammo[0] = 96;
        profile_.ammo[1] = 12;
        profile_.ammo[2] = 20;
        profile_.ammo[3] = 40;
        profile_.bandages = 4;
        profile_.medkits = 2;
        for (bool& v : profile_.weaponOwned) v = true;
        for (bool& v : profile_.armorOwned) v = true;
        for (bool& v : profile_.bagOwned) v = true;
        profile_.extracted = 7;
        profile_.kills = 34;
        profile_.lootValue = 18600;
        profile_.factoryExtracts = 2;
        profile_.bossKills = 1;
        profile_.raids = 14;
        profile_.deaths = 3;
        profile_.xp = 2140;
        profile_.stash = {
            {IT_SCREW, 4}, {IT_BREAD, 2}, {IT_OIL, 1}, {IT_PHONE, 1},
            {IT_MUSHROOM, 2}, {IT_PROTEIN, 1}, {IT_CHIP, 1}, {IT_EGG, 1},
            {IT_DOGTAG, 2}, {IT_EYE, 1}, {IT_HAIR, 3}, {IT_GLAND, 1},
        };
    }

    audio_.setMaster(profile_.settings.volume);
    audio_.setMuted(profile_.settings.muted);
    audio_.setAmbient(1);
    if (profile_.settings.fullscreen && !screenshotMode_) {
        SDL_SetWindowFullscreen(window_, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }

    // Device detection + control mode resolution.
    device_ = detectDevice();
    applyControlMode();
    setupAdaptiveViewport();

    if (opts_.keydebug) {
        std::fprintf(stderr, "keydebug: driver=%s text_input=%d\n",
                     SDL_GetCurrentVideoDriver(), SDL_IsTextInputActive());
    }
    input_.state = SDL_GetKeyboardState(nullptr);
    input_.mouse = {-100.f, -100.f};
    SDL_ShowCursor(SDL_DISABLE);

    if (screenshotMode_) return screenshotSetup();
    return true;
}

int Game::run() {
    if (!renderer_) return 1;
    if (screenshotMode_) {
        render();
        SDL_RenderPresent(renderer_);
        bool ok = screenshotSave();
        return ok ? 0 : 1;
    }

    // First-launch tutorial: show once per profile unless already seen.
    if (!profile_.settings.tutorialSeen) {
        tutorialStep_ = 0;
        tutorialOpen_ = true;
        profile_.settings.tutorialSeen = true;
        saveGame(true);
    }

    u64 last = SDL_GetPerformanceCounter();
    const double freq = (double)SDL_GetPerformanceFrequency();
    while (running_) {
        u64 now = SDL_GetPerformanceCounter();
        float dt = (float)((double)(now - last) / freq);
        last = now;
        if (dt > .1f) dt = .1f;
        if (dt < 0.f) dt = 0.f;
        hoverTime_ += dt;

        input_.beginFrame();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running_ = false;
            } else if (e.type == SDL_MOUSEMOTION) {
                float lx = (float)e.motion.x, ly = (float)e.motion.y;
                SDL_RenderWindowToLogical(renderer_, e.motion.x, e.motion.y, &lx, &ly);
                input_.mouse = {lx, ly};
                if (touchMode_) {
                    // In touch mode the mouse simulates a finger so the virtual
                    // buttons can be tested on desktop. Feed it through the same
                    // touch path (fingerId 0 / 1 stand in for left/right touch).
                    SDL_Event te;
                    std::memset(&te, 0, sizeof te);
                    te.type = SDL_FINGERMOTION;
                    int ww = 0, wh = 0;
                    SDL_GetWindowSize(window_, &ww, &wh);
                    te.tfinger.x = ww > 0 ? (float)e.motion.x / (float)ww : 0.f;
                    te.tfinger.y = wh > 0 ? (float)e.motion.y / (float)wh : 0.f;
                    te.tfinger.fingerId = touchMouseId_;
                    handleTouch(te);
                }
            } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                float lx = (float)e.button.x, ly = (float)e.button.y;
                SDL_RenderWindowToLogical(renderer_, e.button.x, e.button.y, &lx, &ly);
                input_.mouse = {lx, ly};
                input_.pressPos = input_.mouse;
                input_.down = true;
                input_.pressed = true;
                // Restore keyboard focus when the player clicks back into the
                // window.  Pointer input can keep working while keyboard focus
                // is elsewhere on some compositors.
                SDL_SetWindowInputFocus(window_);
                if (touchMode_) {
                    SDL_Event te;
                    std::memset(&te, 0, sizeof te);
                    te.type = SDL_FINGERDOWN;
                    int ww = 0, wh = 0;
                    SDL_GetWindowSize(window_, &ww, &wh);
                    te.tfinger.x = ww > 0 ? (float)e.button.x / (float)ww : 0.f;
                    te.tfinger.y = wh > 0 ? (float)e.button.y / (float)wh : 0.f;
                    te.tfinger.fingerId = touchMouseId_;
                    handleTouch(te);
                }
            } else if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
                float lx = (float)e.button.x, ly = (float)e.button.y;
                SDL_RenderWindowToLogical(renderer_, e.button.x, e.button.y, &lx, &ly);
                input_.mouse = {lx, ly};
                input_.down = false;
                input_.released = true;
                if (touchMode_) {
                    SDL_Event te;
                    std::memset(&te, 0, sizeof te);
                    te.type = SDL_FINGERUP;
                    int ww = 0, wh = 0;
                    SDL_GetWindowSize(window_, &ww, &wh);
                    te.tfinger.x = ww > 0 ? (float)e.button.x / (float)ww : 0.f;
                    te.tfinger.y = wh > 0 ? (float)e.button.y / (float)wh : 0.f;
                    te.tfinger.fingerId = touchMouseId_;
                    handleTouch(te);
                }
            } else if (e.type == SDL_MOUSEWHEEL) {
                input_.wheel += e.wheel.y;
            } else if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERMOTION || e.type == SDL_FINGERUP) {
                handleTouch(e);
            } else if (e.type == SDL_KEYDOWN) {
                SDL_Scancode sc = e.key.keysym.scancode;
                if (opts_.keydebug) {
                    std::fprintf(stderr, "KEYDOWN sc=%d sym=0x%x name=%s\n",
                                 (int)sc, (unsigned)e.key.keysym.sym,
                                 SDL_GetKeyName(e.key.keysym.sym));
                }
                input_.held[(size_t)sc] = true;
                input_.keysDown.insert(e.key.keysym.sym);
                if (SDL_Keycode kc = SDL_GetKeyFromScancode(sc)) input_.keysDown.insert(kc);
                // Some remote-desktop / layout combinations report an unknown
                // scancode but a valid keycode.  Recover the scancode from the
                // keycode so physical WASD still maps to the right action.
                if (sc == SDL_SCANCODE_UNKNOWN) {
                    SDL_Scancode derived = SDL_GetScancodeFromKey(e.key.keysym.sym);
                    if (derived != SDL_SCANCODE_UNKNOWN) input_.held[(size_t)derived] = true;
                }
                if (!e.key.repeat) {
                    input_.hit[(size_t)sc] = true;
                    if (sc == SDL_SCANCODE_UNKNOWN) {
                        SDL_Scancode derived = SDL_GetScancodeFromKey(e.key.keysym.sym);
                        if (derived != SDL_SCANCODE_UNKNOWN) input_.hit[(size_t)derived] = true;
                    }
                    input_.keysHit.insert(e.key.keysym.sym);
                }
            } else if (e.type == SDL_KEYUP) {
                SDL_Scancode sc = e.key.keysym.scancode;
                if (opts_.keydebug) {
                    std::fprintf(stderr, "KEYUP   sc=%d sym=0x%x name=%s\n",
                                 (int)sc, (unsigned)e.key.keysym.sym,
                                 SDL_GetKeyName(e.key.keysym.sym));
                }
                input_.held[(size_t)sc] = false;
                if (sc == SDL_SCANCODE_UNKNOWN) {
                    SDL_Scancode derived = SDL_GetScancodeFromKey(e.key.keysym.sym);
                    if (derived != SDL_SCANCODE_UNKNOWN) input_.held[(size_t)derived] = false;
                }
                input_.keysDown.erase(e.key.keysym.sym);
                input_.keysDown.erase(SDL_GetKeyFromScancode(sc));
            } else if (e.type == SDL_WINDOWEVENT &&
                       (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                        e.window.event == SDL_WINDOWEVENT_RESIZED)) {
                handleResize((int)e.window.data1, (int)e.window.data2);
            } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                // Do not wipe held movement keys here.  On Wayland/X11 the
                // pointer can keep moving/aiming while keyboard focus is
                // elsewhere; if the player was holding W/A/S/D during a focus
                // change, a later KEYDOWN may never arrive after refocus.
                // Keep held state and let KEYUP clear it, so movement resumes
                // as soon as keyboard focus returns.
                input_.hit.fill(false);
                input_.keysHit.clear();
                input_.down = false;
                input_.pressed = false;
                input_.released = false;
            } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) {
                // Some IMEs re-enable themselves when focus returns.
                SDL_StopTextInput();
                // Re-sync keys that SDL knows are physically down; this also
                // clears stale keycodes without requiring a new KEYDOWN.
                const Uint8* ks = SDL_GetKeyboardState(nullptr);
                if (ks) {
                    for (int i = 0; i < SDL_NUM_SCANCODES; ++i) {
                        if (ks[i]) input_.held[(size_t)i] = true;
                    }
                }
                input_.keysDown.clear();
            }
        }
        input_.state = SDL_GetKeyboardState(nullptr);

        update(dt);
        render();
        SDL_RenderPresent(renderer_);
    }
    if (!opts_.noSave && !savePath_.empty()) profile_.save(savePath_);
    return 0;
}

void Game::update(float dt) {
    time_ += dt;
    updateNotices(dt);

    if (screen_ == Screen::RAID) {
        raid_.update(dt, input_, audio_);
        if (raid_.finished()) {
            result_ = raid_.result();
            applyResult();
            screen_ = Screen::RESULT;
            audio_.setAmbient(1);
        }
        return;
    }

    if (input_.keyHit(SDL_SCANCODE_ESCAPE)) {
        if (screen_ == Screen::LOADOUT && confirmBuy_) {
            confirmBuy_ = false; confirmBuyId_ = -1; confirmBuyKind_ = 0;
            return;
        }
        if (screen_ == Screen::LOADOUT) {
            loadoutConfigured_ = true;
            setScreen(Screen::DEPLOY);
            saveGame(true);
            return;
        }
        if (screen_ == Screen::HUB) {
            running_ = false;
        } else {
            setScreen(Screen::HUB);
        }
        return;
    }

    if (screen_ == Screen::DEPLOY && input_.wheel != 0) {
        int next = std::clamp(deployMap_ + (input_.wheel > 0 ? -1 : 1), 0, 2);
        deployMap_ = next;
    }
    if (screen_ == Screen::STASH && input_.wheel != 0) {
        int rows = (int)profile_.stash.size() / 6 + ((int)profile_.stash.size() % 6 ? 1 : 0);
        int maxScroll = std::max(0, rows - 4);
        stashScroll_ = std::clamp(stashScroll_ - input_.wheel, 0, maxScroll);
    }
}

void Game::render() {
    SDL_SetRenderDrawColor(renderer_, 4, 7, 4, 255);
    SDL_RenderClear(renderer_);

    if (screen_ == Screen::RAID) {
        raid_.touchHud = touchMode_;
        raid_.render(ui_, visual_, time_);
    } else {
        renderMenuScene();
    }

    drawNotices();
    if (tutorialOpen_) drawTutorial();
    if (touchMode_ && screen_ == Screen::RAID) drawTouchOverlay();
    if (!screenshotMode_ && screen_ != Screen::RAID) {
        ui_.cursor(false, input_.mouse);
    }
}

void Game::renderMenuScene() {
    switch (screen_) {
        case Screen::HUB: drawHub(); break;
        case Screen::DEPLOY: drawDeploy(); break;
        case Screen::LOADOUT: drawLoadout(); break;
        case Screen::STASH: drawStash(); break;
        case Screen::MISSIONS: drawMissions(); break;
        case Screen::SHOP: drawShop(); break;
        case Screen::SETTINGS: drawSettings(); break;
        case Screen::RESULT: drawResult(); break;
        default: drawHub(); break;
    }
}

void Game::setScreen(Screen s) {
    screen_ = s;
    if (s == Screen::RAID) audio_.setAmbient(2);
    else audio_.setAmbient(1);
    if (s == Screen::DEPLOY) {
        deployMap_ = std::clamp(deployMap_, 0, 2);
        if (!loadoutConfigured_) { setScreen(Screen::LOADOUT); return; }
    }
    if (s == Screen::STASH && stashSel_ >= (int)profile_.stash.size()) stashSel_ = -1;
}

void Game::beginRaid() {
    if (!loadoutConfigured_ && !knifeRun_) {
        notify("请先在配装终端确认本次装备", C_GOLD);
        setScreen(Screen::LOADOUT);
        return;
    }
    if (!mapUnlocked(deployMap_)) {
        notify("该封锁区尚未解锁", C_DANGER);
        return;
    }
    bool knife = knifeRun_;
    raidKnife_ = knife;
    int effectiveGear = knife ? 0 : profile_.gearValue();
    if (effectiveGear < MAPS[deployMap_].gearReq) {
        notify(std::string(knife ? "跑刀有效战备 0，" : "战备值不足：") + "需要 " +
               formatMoney(MAPS[deployMap_].gearReq) + "，当前 " + formatMoney(effectiveGear), C_DANGER);
        return;
    }
    if (!knife) {
        AmmoId need = WEAPONS[profile_.weapon].ammo;
        if (profile_.weapon == WPN_NONE || profile_.ammo[(int)need] <= 0) {
            notify(std::string("没有") + ammoShort(need) + "弹药，先去黑市补给", C_DANGER);
            return;
        }
    }
    raidSeed_ = opts_.seed ? (opts_.seed + (u64)profile_.raids * 7919u) : (SDL_GetTicks64() ^ 0x9E3779B97F4A7C15ull);
    resultApplied_ = false;
    Profile raidProfile = profile_;
    if (knife) {
        raidProfile.weapon = WPN_NONE;
        for (int i = 0; i < ASL_COUNT; ++i) raidProfile.armorSlots[i] = ARM_NONE;
        raidProfile.armor = ARM_NONE;
        raidProfile.helmet = ARM_NONE;
        raidProfile.rig = ARM_NONE;
        raidProfile.backpack = 0;
        for (auto& a : raidProfile.ammo) a = 0;
        raidProfile.bandages = 0;
        raidProfile.medkits = 0;
    }
    if (!raid_.start(deployMap_, raidSeed_, raidProfile)) {
        notify("封锁区生成失败，请再试一次", C_DANGER);
        return;
    }
    // The click that started the raid must not become the first shot.
    input_.down = false;
    input_.pressed = false;
    input_.released = false;
    audio_.setAmbient(2);
    setScreen(Screen::RAID);
}

void Game::applyResult() {
    if (resultApplied_) return;
    resultApplied_ = true;
    bool knifeRun = raidKnife_;
    resultKnife_ = knifeRun;
    lastXp_ = 0;

    if (result_.success) {
        profile_.raids++;
        profile_.extracted++;
        profile_.kills += result_.kills;
        profile_.lootValue += result_.lootValue;
        if (result_.mapIndex == 2) profile_.factoryExtracts++;
        if (result_.bossKilled) profile_.bossKills++;
        for (auto& st : result_.loot) {
            if (st.id >= 0 && st.id < IT_COUNT && st.count > 0) profile_.addItem((ItemId)st.id, st.count);
        }
        if (!knifeRun) {
            profile_.ammo[0] = result_.ammo[0];
            profile_.ammo[1] = result_.ammo[1];
            profile_.ammo[2] = result_.ammo[2];
            profile_.ammo[3] = result_.ammo[3];
            profile_.bandages = result_.bandages;
            profile_.medkits = result_.medkits;
        }
        lastXp_ = 120 + result_.kills * 18 + result_.lootValue / 40 + (result_.bossKilled ? 300 : 0);
        profile_.addXp(lastXp_);
        audio_.play(SFX_MISSION, .75f, .92f);
    } else if (result_.died) {
        profile_.raids++;
        profile_.deaths++;
        profile_.kills += result_.kills;
        lastXp_ = result_.kills * 6;
        profile_.addXp(lastXp_);
        if (!knifeRun) profile_.loseGearOnDeath();
        audio_.play(SFX_DEATH, .9f, .8f);
    } else {
        profile_.raids++;
        if (!knifeRun) {
            profile_.ammo[0] = result_.ammo[0];
            profile_.ammo[1] = result_.ammo[1];
            profile_.ammo[2] = result_.ammo[2];
            profile_.ammo[3] = result_.ammo[3];
            profile_.bandages = result_.bandages;
            profile_.medkits = result_.medkits;
        }
    }
    raidKnife_ = false;
    saveGame(true);
}

void Game::saveGame(bool quiet) {
    if (screenshotMode_ || opts_.noSave || savePath_.empty()) return;
    if (!profile_.save(savePath_)) {
        notify("存档写入失败", C_DANGER);
    } else if (!quiet) {
        notify("进度已保存", C_ACCENT);
    }
}

void Game::notify(const std::string& text, Col color) {
    notices_.insert(notices_.begin(), Notice{text, color, 3.4f});
    if (notices_.size() > 4) notices_.pop_back();
}

void Game::updateNotices(float dt) {
    for (auto& n : notices_) n.life -= dt;
    notices_.erase(std::remove_if(notices_.begin(), notices_.end(),
                                  [](const Notice& n) { return n.life <= 0.f; }),
                   notices_.end());
}

void Game::drawNotices() {
    float y = 82.f;
    for (auto& n : notices_) {
        float a = clamp01(n.life / .45f);
        ui_.chamfer({926, y, 322, 34}, 6, Col(10, 14, 9, (Uint8)(230 * a)));
        ui_.chamferOutline({926, y, 322, 34}, 6, withAlpha(n.color, (Uint8)(150 * a)), 1.f);
        ui_.fillF(926, y, 3, 34, withAlpha(n.color, (Uint8)(220 * a)));
        ui_.text(n.text, 940, y + 8, 13, withAlpha(n.color, (Uint8)(240 * a)));
        y += 40.f;
    }
}

void Game::drawBackdrop(float t, Col accent) {
    ui_.gradient({0, 0, VIEW_W, VIEW_H}, Col(12, 18, 12), Col(3, 6, 4), 40);
    for (int x = 0; x <= (int)VIEW_W; x += 64) {
        ui_.fillF((float)x, 0, 1, VIEW_H, Col(70, 92, 60, 7));
    }
    for (int y = 0; y <= (int)VIEW_H; y += 64) {
        ui_.fillF(0, (float)y, VIEW_W, 1, Col(70, 92, 60, 7));
    }
    visual_.drawGlow(renderer_, {960.f, 300.f}, 620.f, accent, .13f);
    visual_.drawGlow(renderer_, {160.f, 700.f}, 500.f, Col(120, 155, 75), .08f);
    // slow drifting scanline and a few toxic motes
    float sy = std::fmod(t * 24.f, VIEW_H + 60.f) - 30.f;
    ui_.fillF(0, sy, VIEW_W, 1, withAlpha(accent, 12));
    for (int i = 0; i < 14; ++i) {
        float x = hash01(i, 7) * VIEW_W;
        float y = std::fmod(hash01(i, 19) * VIEW_H + t * (5.f + hash01(i, 3) * 11.f), VIEW_H);
        ui_.circle({x, y}, 1.f + hash01(i, 5) * 1.6f, withAlpha(accent, 22 + (i % 3) * 6), 6);
    }
    visual_.drawGrain(renderer_, .045f);
    visual_.drawVignette(renderer_, .58f);
}

void Game::drawTopBar(bool back, const std::string& title, const std::string& sub, Screen backTo) {
    ui_.fillF(0, 0, VIEW_W, 72, Col(8, 12, 8, 238));
    ui_.fillF(0, 0, VIEW_W, 2, C_ACCENT2);
    ui_.fillF(0, 71, VIEW_W, 1, C_BORDER);
    if (back) {
        if (ui_.button({28, 20, 94, 32}, "< 返回", true, false, 14)) setScreen(backTo);
        ui_.diamond({154, 36}, 7, C_ACCENT);
        ui_.text("暗蛆突围", 170, 18, 18, C_TEXT);
        ui_.text("DARK MAGGOT", 170, 40, 9, C_MUTED);
    } else {
        ui_.diamond({46, 36}, 9, C_ACCENT);
        ui_.fillF(34, 34, 30, 4, C_ACCENT);
        ui_.text("暗蛆突围", 68, 18, 24, C_TEXT);
        ui_.text("DARK MAGGOT BREAKOUT", 68, 46, 9, C_MUTED);
    }
    if (!title.empty()) {
        ui_.fillF(300, 26, 3, 24, C_ACCENT);
        ui_.text(title, 316, 20, 24, C_TEXT);
        if (!sub.empty()) ui_.text(sub, 318, 47, 11, C_MUTED);
    } else if (sub.empty()) {
        ui_.text("在腐败纪元里，活着就是赚到。", 330, 26, 13, C_MUTED);
    }
    // coins
    ui_.chamfer({1012, 16, 240, 40}, 6, Col(20, 27, 18, 240));
    ui_.chamferOutline({1012, 16, 240, 40}, 6, Col(76, 86, 54, 170), 1.f);
    ui_.text("金币", 1026, 28, 12, C_MUTED);
    ui_.text(formatMoney(profile_.coins), 1240, 24, 20, C_GOLD, ALIGN_RIGHT);
    ui_.text("Lv." + std::to_string(profile_.level()), 900, 30, 15, C_ACCENT);
    ui_.text("XP " + std::to_string(profile_.xpIntoLevel()) + "/" + std::to_string(profile_.xpForNext()),
             948, 33, 10, C_MUTED);
}

void Game::drawStatCard(Rect rc, const std::string& label, const std::string& value, Col accent) {
    ui_.panel(rc, Col(13, 19, 12, 220), C_BORDER, 8);
    ui_.fillF(rc.x, rc.y, 3, rc.h, withAlpha(accent, 190));
    ui_.text(label, rc.x + 18, rc.y + 14, 13, C_MUTED);
    ui_.text(value, rc.x + 18, rc.y + 36, 30, accent);
}

void Game::drawWorm(float x, float y, float s, float t, Col body, Col dark, bool crown) {
    float wob = std::sin(t * 2.1f) * .07f;
    float ang = -.52f + wob;
    Vec2 head{x + std::cos(ang) * 36.f * s, y + std::sin(ang) * 36.f * s};
    for (int i = 9; i >= 0; --i) {
        float u = i / 9.f;
        float px = x + std::cos(ang) * (18.f - 30.f * u) * s + std::sin(t * 2.4f + i * .55f) * 5.f * s;
        float py = y + std::sin(ang) * (18.f - 30.f * u) * s + std::cos(t * 2.1f + i * .4f) * 4.f * s;
        float rad = (15.5f - u * 9.f) * s;
        ui_.circle({px, py}, rad, body, 24);
        ui_.circle({px - rad * .28f, py - rad * .32f}, rad * .35f, mixCol(body, C_WHITE, .30f), 12);
        ui_.circle({px + rad * .25f, py + rad * .34f}, rad * .38f, dark, 12);
        if (i > 0 && i % 3 == 0) {
            ui_.circle({px - rad * .7f, py - rad * .2f}, rad * .12f, dark, 6);
            ui_.circle({px - rad * .58f, py - rad * .68f}, rad * .10f, dark, 6);
        }
    }
    float hr = 18.f * s;
    ui_.circle(head, hr, body, 24);
    ui_.circle(head + Vec2{-4.f * s, -5.f * s}, hr * .32f, Col(242, 250, 218), 12);
    ui_.circle(head + Vec2{5.f * s, -4.f * s}, hr * .32f, Col(242, 250, 218), 12);
    ui_.circle(head + Vec2{-3.f * s, -5.f * s}, hr * .14f, C_INK, 8);
    ui_.circle(head + Vec2{6.f * s, -4.f * s}, hr * .14f, C_INK, 8);
    ui_.line(head + Vec2{hr * .4f, hr * .5f}, head + Vec2{hr * 1.2f, hr * .9f}, dark, 2.f * s);
    ui_.line(head + Vec2{-hr * .4f, hr * .5f}, head + Vec2{-hr * 1.1f, hr * 1.0f}, dark, 2.f * s);
    if (crown) {
        Vec2 base{head.x, head.y - hr * .9f};
        ui_.triangle(base + Vec2{0, -22.f * s}, 10.f * s, -RPI * .5f, C_GOLD);
        ui_.triangle(base + Vec2{-16.f * s, -14.f * s}, 8.f * s, -RPI * .5f, C_GOLD);
        ui_.triangle(base + Vec2{16.f * s, -14.f * s}, 8.f * s, -RPI * .5f, C_GOLD);
    }
}

void Game::drawGearLine(float x, float y, float w) {
    const WeaponDef& wp = WEAPONS[profile_.weapon];
    const ArmorDef& ar = ARMORS[profile_.armor];
    const BackpackDef& bp = BACKPACKS[std::clamp(profile_.backpack, 0, 3)];
    ui_.fillF(x, y, w, 1, C_BORDER);
    ui_.text(wp.name, x, y + 9, 17, C_TEXT);
    ui_.text(ammoShort(wp.ammo), x + w, y + 12, 12, C_MUTED, ALIGN_RIGHT);
    ui_.text(ar.name, x, y + 35, 13, C_MUTED);
    ui_.text(bp.name, x + w, y + 35, 13, C_MUTED, ALIGN_RIGHT);
}

bool Game::mapUnlocked(int i) const {
    if (i < 0 || i >= 3) return false;
    return profile_.extracted >= MAPS[i].unlockExtracts;
}

bool Game::screenshotSetup() {
    input_.mouse = {-100.f, -100.f};
    std::string shot = opts_.shot.empty() ? "hub" : opts_.shot;
    if (shot == "hub") {
        screen_ = Screen::HUB;
    } else if (shot == "deploy" || shot == "deploy_knife" || shot == "deploy_loadout") {
        deployMap_ = std::clamp(opts_.map, 0, 2);
        knifeRun_ = shot == "deploy_knife";
        loadoutConfigured_ = true;
        screen_ = shot == "deploy_loadout" ? Screen::LOADOUT : Screen::DEPLOY;
    } else if (shot == "stash") {
        stashSel_ = profile_.stash.empty() ? -1 : 0;
        screen_ = Screen::STASH;
    } else if (shot == "missions") {
        screen_ = Screen::MISSIONS;
    } else if (shot == "shop" || shot == "shop_armor" || shot == "shop_bag" || shot == "shop_supply") {
        shopTab_ = shot == "shop_armor" ? 1 : (shot == "shop_bag" ? 2 : (shot == "shop_supply" ? 3 : 0));
        screen_ = Screen::SHOP;
    } else if (shot == "settings") {
        screen_ = Screen::SETTINGS;
    } else if (shot == "settings_touch" || shot == "raid_touch") {
        profile_.settings.control = ControlMode::TOUCH;
        touchMode_ = true;
        if (shot == "settings_touch") {
            screen_ = Screen::SETTINGS;
        } else {
            deployMap_ = std::clamp(opts_.map, 0, 2);
            raidSeed_ = opts_.seed ? opts_.seed : 0xA11CE;
            if (!raid_.start(deployMap_, raidSeed_, profile_)) return false;
            raid_.debugPrepareShot();
            screen_ = Screen::RAID;
        }
    } else if (shot == "raid" || shot == "knife") {
        deployMap_ = std::clamp(opts_.map, 0, 2);
        raidSeed_ = opts_.seed ? opts_.seed : 0xA11CE;
        if (shot == "knife") {
            for (auto& a : profile_.ammo) a = 0;
        }
        if (!raid_.start(deployMap_, raidSeed_, profile_)) return false;
        raid_.debugPrepareShot();
        screen_ = Screen::RAID;
    } else if (shot == "map" || shot == "pause") {
        deployMap_ = std::clamp(opts_.map, 0, 2);
        raidSeed_ = opts_.seed ? opts_.seed : 0xA11CE;
        if (!raid_.start(deployMap_, raidSeed_, profile_)) return false;
        raid_.debugPrepareShot();
        if (shot == "map") raid_.debugSetMapOpen(true);
        else raid_.debugSetPaused(true);
        screen_ = Screen::RAID;
    } else if (shot == "result") {
        result_.success = true;
        result_.mapIndex = 1;
        result_.kills = 6;
        result_.shots = 41;
        result_.hits = 23;
        result_.lootValue = 4860;
        result_.containersSearched = 7;
        result_.time = 318.f;
        result_.bossKilled = false;
        result_.reason = "从生鲜卸货区成功撤离";
        result_.loot = {{IT_CHIP, 1}, {IT_MUSHROOM, 2}, {IT_PHONE, 1}, {IT_DOGTAG, 1}, {IT_OIL, 2}};
        result_.ammo[0] = 63; result_.ammo[1] = 0; result_.ammo[2] = 20; result_.ammo[3] = 40;
        result_.bandages = 2; result_.medkits = 1;
        lastXp_ = 441;
        screen_ = Screen::RESULT;
    } else {
        std::fprintf(stderr, "unknown screenshot scene '%s'\n", shot.c_str());
        return false;
    }
    return true;
}

bool Game::screenshotSave() {
    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, (int)VIEW_W, (int)VIEW_H, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surf) {
        std::fprintf(stderr, "screenshot surface failed: %s\n", SDL_GetError());
        return false;
    }
    if (SDL_RenderReadPixels(renderer_, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch) != 0) {
        std::fprintf(stderr, "RenderReadPixels failed: %s\n", SDL_GetError());
        SDL_FreeSurface(surf);
        return false;
    }
    std::string out = opts_.out.empty() ? ("build/shot_" + opts_.shot + ".bmp") : opts_.out;
    bool ok = SDL_SaveBMP(surf, out.c_str()) == 0;
    SDL_FreeSurface(surf);
    if (!ok) {
        std::fprintf(stderr, "SDL_SaveBMP failed: %s\n", SDL_GetError());
        return false;
    }
    std::printf("screenshot: %s\n", out.c_str());
    return true;
}

void Game::shutdown() {
    if (!opts_.noSave && !screenshotMode_ && !savePath_.empty()) profile_.save(savePath_);
    raid_ = Raid{};
    audio_.shutdown();
    visual_.destroy();
    font_.destroy();
    if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
    if (window_) { SDL_DestroyWindow(window_); window_ = nullptr; }
    SDL_Quit();
}

DeviceKind Game::detectDevice() const {
    // Android always has a touchscreen.  Pick phone vs tablet from the
    // logical viewport aspect (portrait/taller screens read as phones).
#if defined(__ANDROID__)
    float aspect = VIEW_W / VIEW_H;
    return (aspect < 1.5f) ? DeviceKind::PHONE : DeviceKind::TABLET;
#else
    // Desktop: even if a touch device is attached (2-in-1 laptop etc.) we
    // still default to keyboard+mouse; the player can switch to touch in the
    // settings menu.  SDL doesn't expose "has physical keyboard" portably.
    return DeviceKind::DESKTOP;
#endif
}

ControlMode Game::effectiveControl() const {
    if (profile_.settings.control == ControlMode::KEYBOARD) return ControlMode::KEYBOARD;
    if (profile_.settings.control == ControlMode::TOUCH) return ControlMode::TOUCH;
    // AUTO: touch devices default to touch, desktop defaults to keyboard+mouse.
    DeviceKind d = device_;
    return (d == DeviceKind::PHONE || d == DeviceKind::TABLET) ? ControlMode::TOUCH
                                                               : ControlMode::KEYBOARD;
}

void Game::applyControlMode() {
    touchMode_ = (effectiveControl() == ControlMode::TOUCH);
    setupInputForControl();
}

void Game::setupInputForControl() {
    // Input mapping (joysticks / touch buttons) is fed into Input by the
    // touch layer; here we just record the resolved mode.
    (void)0;
}

// Adaptive viewport: the game is authored at 1280x800.  By default we render
// that at the window's real resolution, centered (SDL's logical size
// letterboxes to keep the aspect ratio on any window / phone).  A manual
// uiScale (0.5..2.0) instead re-anchors the logical size so the UI renders
// larger or smaller while staying centered.
void Game::setupAdaptiveViewport() {
    if (!renderer_) return;
    float s = profile_.settings.uiScale;
    int lw = (int)VIEW_W, lh = (int)VIEW_H;
    if (s > 0.01f) {
        s = std::clamp(s, .4f, 3.f);
        lw = (int)(VIEW_W * s);
        lh = (int)(VIEW_H * s);
    }
    SDL_RenderSetLogicalSize(renderer_, lw, lh);
}

void Game::handleResize(int w, int h) {
    (void)w; (void)h;
    // Keep the logical size anchored; SDL centers/letterboxes the 1280x800
    // viewport inside the new window size.  Input coordinates are converted
    // per-event via SDL_RenderWindowToLogical, so no other work is required.
    setupAdaptiveViewport();
}

// Button layout shared by touch hit-testing and the overlay renderer.
// Buttons live along the right and bottom edges of the logical viewport.
struct TouchBtns {
    Rect fire, backpack, knife, reload, med1, med2, light, sprint;
    Rect search, extract; // context buttons, usually hidden (raid only)
};
static TouchBtns touchButtons() {
    TouchBtns b;
    float s = 60.f;
    b.fire     = Rect{VIEW_W - 86, VIEW_H - 100, s, s};
    b.backpack = Rect{VIEW_W - 96, 120, s, s};
    b.knife    = Rect{VIEW_W - 150, 120, s, s};
    b.reload   = Rect{VIEW_W - 96, 190, s, s};
    b.med1     = Rect{VIEW_W - 150, 190, s, s};
    b.med2     = Rect{VIEW_W - 150, 260, s, s};
    b.light    = Rect{VIEW_W - 96, 260, s, s};
    b.sprint   = Rect{170, VIEW_H - 92, s, s};
    // Context buttons pop up above the fire button (raid).
    b.search   = Rect{VIEW_W - 210, VIEW_H - 100, s, s};
    b.extract  = Rect{VIEW_W - 280, VIEW_H - 100, s, s};
    return b;
}

// Map an SDL normalized finger position (0..1 in window space) into the
// logical viewport (VIEW_W x VIEW_H).  Uses the same rectangle math SDL uses
// internally for logical-size letterboxing.
static Vec2 fingerToLogical(SDL_Renderer* r, float fx, float fy) {
    int ww, wh, lw, lh;
    SDL_GetRendererOutputSize(r, &ww, &wh);
    SDL_RenderGetLogicalSize(r, &lw, &lh);
    if (ww <= 0 || wh <= 0 || lw <= 0 || lh <= 0) return {fx * VIEW_W, fy * VIEW_H};
    // Compute the centered letterbox rect in window pixels.
    float sx = (float)ww / (float)lw, sy = (float)wh / (float)lh;
    float scale = std::min(sx, sy);
    float ox = ((float)ww - scale * lw) * .5f;
    float oy = ((float)wh - scale * lh) * .5f;
    float wx = fx * ww, wy = fy * wh;
    return {(wx - ox) / scale, (wy - oy) / scale};
}

void Game::handleTouch(SDL_Event& e) {
    if (!touchMode_) return;
    switch (e.type) {
        case SDL_FINGERDOWN: {
            Vec2 p = fingerToLogical(renderer_, e.tfinger.x, e.tfinger.y);
            // Every touch is also a pointer press so the mouse-driven UI (menu
            // buttons, dialogs, raid overlays) is tappable on touch devices.
            input_.mouse = p;
            input_.pressPos = p;
            input_.down = true;
            input_.pressed = true;
            if (screen_ != Screen::RAID) break;
            TouchBtns b = touchButtons();
            // Buttons take priority over joysticks.
            if (b.fire.contains(p)) {
                if (touchAim_ == -1) { touchAim_ = e.tfinger.fingerId; aimOrigin_ = p; aimCur_ = p; }
                touchFire_ = true;
                break;
            }
            if (b.sprint.contains(p)) { input_.sprintHeld = true; break; }
            if (b.backpack.contains(p)) { input_.backpackPressed = true; break; }
            if (b.knife.contains(p)) { input_.knifePressed = true; break; }
            if (b.reload.contains(p)) { input_.reloadPressed = true; break; }
            if (b.med1.contains(p)) { input_.med1Pressed = true; break; }
            if (b.med2.contains(p)) { input_.med2Pressed = true; break; }
            if (b.light.contains(p)) { input_.lightPressed = true; break; }
            if (b.search.contains(p)) { input_.interactPressed = true; break; }
            if (b.extract.contains(p)) { input_.extractPressed = true; break; }
            // Otherwise joystick by screen half.
            if (e.tfinger.x < 0.5f && touchMove_ == -1) {
                touchMove_ = e.tfinger.fingerId;
                moveOrigin_ = p;
                moveCur_ = p;
            } else if (touchAim_ == -1) {
                touchAim_ = e.tfinger.fingerId;
                aimOrigin_ = p;
                aimCur_ = p;
                touchFire_ = true;
            }
            break;
        }
        case SDL_FINGERMOTION: {
            Vec2 p = fingerToLogical(renderer_, e.tfinger.x, e.tfinger.y);
            input_.mouse = p; // keep hover tracking on any screen
            if (e.tfinger.fingerId == touchMove_) moveCur_ = p;
            else if (e.tfinger.fingerId == touchAim_) aimCur_ = p;
            break;
        }
        case SDL_FINGERUP: {
            input_.released = true;
            input_.down = false;
            if (e.tfinger.fingerId == touchMove_) {
                touchMove_ = -1;
                input_.sprintHeld = false;
            } else if (e.tfinger.fingerId == touchAim_) {
                touchAim_ = -1;
                touchFire_ = false;
            }
            break;
        }
        default: break;
    }
}

// Render the touch controls and feed the resolved values into the current
// frame's Input so Raid / menu screens can consume them uniformly.
void Game::drawTouchOverlay() {
    if (!touchMode_) return;
    TouchBtns b = touchButtons();
    // Left joystick.
    if (touchMove_ != -1) {
        Vec2 delta = moveCur_ - moveOrigin_;
        float dl = length(delta);
        float maxR = 52.f;
        float m = dl > maxR ? maxR / dl : 1.f;
        input_.moveAxis = delta * m / maxR;
        input_.moveActive = true;
        ui_.fill(Rect{moveOrigin_.x - 56, moveOrigin_.y - 56, 112, 112}, Col(255, 255, 255, 20));
        ui_.fill(Rect{moveOrigin_.x - 30, moveOrigin_.y - 30, 60, 60}, Col(255, 255, 255, 30));
        Vec2 knob = moveOrigin_ + delta * m;
        ui_.fill(Rect{knob.x - 20, knob.y - 20, 40, 40}, Col(255, 255, 255, 80));
    } else {
        input_.moveActive = false;
        input_.moveAxis = {0, 0};
    }
    // Right joystick / aim + fire.
    if (touchAim_ != -1) {
        Vec2 delta = aimCur_ - aimOrigin_;
        float dl = length(delta);
        float maxR = 52.f;
        float m = dl > maxR ? maxR / dl : 1.f;
        if (dl > 8.f) {
            input_.aimActive = true;
            input_.aimDir = delta / dl;
        }
        input_.fire = touchFire_;
        ui_.fill(Rect{aimOrigin_.x - 56, aimOrigin_.y - 56, 112, 112}, Col(255, 255, 255, 18));
        ui_.fill(Rect{aimOrigin_.x - 30, aimOrigin_.y - 30, 60, 60}, Col(255, 255, 255, 26));
        Vec2 knob = aimOrigin_ + delta * m;
        ui_.fill(Rect{knob.x - 20, knob.y - 20, 40, 40}, Col(255, 120, 100, 120));
    } else {
        input_.aimActive = false;
        input_.fire = false;
    }

    // Persistent action buttons.
    auto btn = [&](Rect r, const char* label, Col col, bool fill = true) {
        ui_.fill(r, Col(0, 0, 0, 120));
        if (fill) ui_.fill(Rect{r.x + 3, r.y + 3, r.w - 6, r.h - 6}, col);
        ui_.text(label, r.x + r.w * .5f, r.y + r.h * .5f, 12, C_WHITE, ALIGN_CENTER);
    };
    btn(b.fire,     "开火", Col(190, 70, 55, 200));
    btn(b.backpack, "包",   Col(80, 110, 150, 200));
    btn(b.knife,    "刀",   Col(140, 150, 150, 200));
    btn(b.reload,   "换",   Col(160, 140, 60, 200));
    btn(b.med1,     "绷",   Col(120, 160, 80, 200));
    btn(b.med2,     "针",   Col(120, 160, 80, 200));
    btn(b.light,    "光",   Col(210, 200, 120, 200));
    btn(b.sprint,   "跑",   Col(80, 130, 200, 200));

    // Context search / extract buttons during a raid.
    if (screen_ == Screen::RAID) {
        if (raid_.onExtract()) btn(b.extract, "撤离", Col(60, 150, 90, 210));
        else if (raid_.nearLoot()) btn(b.search, "搜索", Col(210, 180, 80, 210));
    }
}
