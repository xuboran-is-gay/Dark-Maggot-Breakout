#include "game.h"
#include <ctime>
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
        updateWorkDir_ = saveDir;
    }
#else
    savePath_ = pathJoin(base, "save.dat");
    updateWorkDir_ = base.empty() ? "." : base;
#endif
    if (opts_.noSave) savePath_.clear();

    // 更新检查只需要 GitHub 官方接口，不需要自建服务器。安装目录就是可执行
    // 文件旁边（桌面）或 APK 自己（Android 交给系统安装器）。
    updater_.init(updateWorkDir_, base.empty() ? "." : base);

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
#ifdef __ANDROID__
    // On Android the game must own the whole surface: a windowed SDL window
    // gets letterboxed into a smaller SurfaceView, and then SDL_FINGER
    // coordinates are normalised against that sub-surface while
    // GetRendererOutputSize still reports the display size - every tap lands
    // offset.  Fullscreen keeps surface == window == renderer output.
    if (!screenshotMode_) SDL_SetWindowFullscreen(window_, SDL_WINDOW_FULLSCREEN_DESKTOP);
#else
    if (profile_.settings.fullscreen && !screenshotMode_) {
        SDL_SetWindowFullscreen(window_, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
#endif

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

    // 后台查一次更新（有冷却时间，不会每次启动都打接口）。
    startUpdateCheck();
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
                    int lw = 0, lh = 0;
                    SDL_RenderGetLogicalSize(renderer_, &lw, &lh);
                    te.tfinger.x = lw > 0 ? lx / (float)lw : 0.f;
                    te.tfinger.y = lh > 0 ? ly / (float)lh : 0.f;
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
                    int lw = 0, lh = 0;
                    SDL_RenderGetLogicalSize(renderer_, &lw, &lh);
                    te.tfinger.x = lw > 0 ? lx / (float)lw : 0.f;
                    te.tfinger.y = lh > 0 ? ly / (float)lh : 0.f;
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
                    int lw = 0, lh = 0;
                    SDL_RenderGetLogicalSize(renderer_, &lw, &lh);
                    te.tfinger.x = lw > 0 ? lx / (float)lw : 0.f;
                    te.tfinger.y = lh > 0 ? ly / (float)lh : 0.f;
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
    updateUpdater();
    if (updateInstallPending_) {
        // 已经拉起更新脚本，让它拿到干净的进程退出：先存盘再走。
        updateInstallPending_ = false;
        running_ = false;
        return;
    }

    if (screen_ == Screen::RAID) {
        raid_.touchHold = (touchActionBtn_ != -1);
        touchFireLatch_ = std::max(0.f, touchFireLatch_ - dt);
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
        raid_.touchUi = touchMode_;
        raid_.render(ui_, visual_, time_);
    } else {
        renderMenuScene();
    }

    drawNotices();
    if (tutorialOpen_) drawTutorial();
    if (touchMode_ && screen_ == Screen::RAID && !raid_.touchBlocked()) drawTouchOverlay();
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

void Game::startUpdateCheck(bool force) {
    if (screenshotMode_ || opts_.noSave) return;
    const double cooldown = 6.0 * 3600.0;  // 6 小时查一次，够新又不至于天天打 GitHub
    double now = (double)std::time(nullptr);
    if (!force && profile_.settings.lastUpdateCheck > 0.0 &&
        now - profile_.settings.lastUpdateCheck < cooldown) {
        return;
    }
    if (updater_.busy()) return;
    profile_.settings.lastUpdateCheck = now;
    updater_.startCheck();
}

void Game::updateUpdater() {
    if (screenshotMode_) return;
    if (updater_.takeApplyRequest()) {
        // 更新脚本已经接管：正常保存并退出，脚本会在进程结束后替换文件再拉起。
        running_ = false;
        return;
    }
    UpdateStatus st = updater_.status();
    if (st.state == UpdateState::AVAILABLE && !st.latestTag.empty() &&
        st.latestTag != updateToasted_ &&
        normalizeVersion(st.latestTag) != normalizeVersion(profile_.settings.skipVersion)) {
        updateToasted_ = st.latestTag;
        notify("发现新版本 " + st.latestTag + "，去设置里更新", C_CYAN);
        audio_.play(SFX_MISSION);
    }
}

void Game::drawUpdateSection(float x, float y, float w) {
    UpdateStatus st = updater_.status();
    const float bw = 132.f, bx = x + w - bw;
    Col tone = C_TEXT;
    if (st.state == UpdateState::AVAILABLE || st.state == UpdateState::READY) tone = C_CYAN;
    else if (st.state == UpdateState::FAILED) tone = C_DANGER;
    else if (st.state == UpdateState::UP_TO_DATE) tone = C_ACCENT;

    // 左侧状态文字
    std::string line;
    switch (st.state) {
        case UpdateState::IDLE:        line = "当前版本 v" + std::string(kGameVersion); break;
        case UpdateState::CHECKING:    line = "正在检查更新…"; break;
        case UpdateState::UP_TO_DATE:  line = "已是最新版本 v" + std::string(kGameVersion); break;
        case UpdateState::AVAILABLE:   line = "发现新版本 " + st.latestTag; break;
        case UpdateState::DOWNLOADING: line = "正在下载更新"; break;
        case UpdateState::VERIFYING:   line = "正在校验下载文件…"; break;
        case UpdateState::READY:       line = "更新已就绪，可以安装"; break;
        case UpdateState::FAILED:      line = st.message.empty() ? "检查失败" : st.message; break;
    }
    ui_.text(line, x, y + 6, 13, tone);

    // 右侧：按钮，或下载时的百分比
    Rect btn{bx, y, bw, 30};
    switch (st.state) {
        case UpdateState::IDLE:
            if (ui_.button(btn, "检查更新", true, false, 13)) startUpdateCheck(true);
            break;
        case UpdateState::FAILED:
            if (ui_.button(btn, "重试", true, false, 13)) startUpdateCheck(true);
            break;
        case UpdateState::CHECKING:
            ui_.button(btn, "检查中…", false, false, 13);
            break;
        case UpdateState::UP_TO_DATE:
            if (ui_.button(btn, "再查一次", true, false, 13)) startUpdateCheck(true);
            break;
        case UpdateState::AVAILABLE:
            if (ui_.button(btn, "下载更新", true, true, 13)) updater_.startDownload();
            break;
        case UpdateState::DOWNLOADING: {
            int pct = (int)std::lround(st.progress * 100.f);
            ui_.text(std::to_string(pct) + "%", bx + bw, y + 8, 13, C_CYAN, ALIGN_RIGHT);
            break;
        }
        case UpdateState::VERIFYING:
            ui_.button(btn, "校验中…", false, false, 13);
            break;
        case UpdateState::READY:
            if (ui_.button(btn, "安装并重启", true, true, 13)) {
                if (updater_.startApply()) updateInstallPending_ = true;
            }
            break;
    }

    // 第二行：下载进度条 / 跳过按钮
    if (st.state == UpdateState::DOWNLOADING) {
        ui_.bar({x, y + 36, w, 8}, st.progress, C_CYAN, Col(8, 11, 8, 220), C_BORDER);
    } else if (st.state == UpdateState::AVAILABLE && !st.latestTag.empty()) {
        if (ui_.button({x, y + 32, 132, 22}, "跳过这个版本", true, false, 11)) {
            profile_.settings.skipVersion = st.latestTag;
            saveGame(true);
            notify("已跳过 " + st.latestTag + "，下个版本还会提醒", C_MUTED);
        }
    }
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
    updater_.shutdown();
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
    if (opts_.forceTouch) return ControlMode::TOUCH;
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

// Touch control geometry.  Layout imitates the mobile HUD of the reference
// build: a fixed move stick bottom-left, an aim stick bottom-right, a big
// amber fire ring above it and a loose arc of round action buttons around the
// right thumb.  Everything lives above y=668 so the raid HUD panels
// (668..776) stay fully readable underneath.
namespace touchui {
struct Stick { Vec2 base; float r; };
struct Layout {
    Stick move, aim;
    Vec2 fire, knife, reload, bag, med1, med2, light, search, pause;
    float fireR = 50.f, btnR = 35.f, searchR = 45.f, pauseR = 24.f;
};
inline Layout layout() {
    Layout t;
    t.move   = {{158.f, 546.f}, 86.f};
    t.aim    = {{1108.f, 552.f}, 74.f};
    t.fire   = {1152.f, 418.f};
    // Right-thumb arc around the fire disc: knife, reload, torch, bag.
    t.knife  = {1000.f, 436.f};
    t.reload = {1030.f, 330.f};
    t.light  = {1112.f, 266.f};
    t.bag    = {1204.f, 300.f};
    // Healing lives under the left thumb so it is usable while moving.
    t.med1   = {338.f, 466.f};
    t.med2   = {338.f, 562.f};
    t.search = {640.f, 468.f};
    t.pause  = {1238.f, 628.f};
    return t;
}
inline bool hit(Vec2 p, Vec2 c, float r) {
    const float dx = p.x - c.x, dy = p.y - c.y;
    return dx * dx + dy * dy <= r * r;
}
} // namespace touchui

// Resolve stick state into the frame's Input.  Called from the touch handler so
// the values are ready before Raid::update sees them (no one-frame lag).
void Game::applyTouchSticks() {
    touchui::Layout t = touchui::layout();
    if (touchMove_ != -1) {
        Vec2 d = moveCur_ - t.move.base;
        float len = length(d);
        float maxR = t.move.r * .72f;
        float m = len > maxR ? maxR / len : 1.f;
        input_.moveAxis = len > 1.f ? d * (m / maxR) : Vec2{0, 0};
        input_.moveActive = len > 1.f;
        input_.sprintHeld = len > maxR * .92f;
    } else {
        input_.moveAxis = {0, 0};
        input_.moveActive = false;
        input_.sprintHeld = false;
    }
    if (touchAim_ != -1) {
        Vec2 d = aimCur_ - t.aim.base;
        float len = length(d);
        if (len > 6.f) { input_.aimActive = true; input_.aimDir = d / len; }
        else input_.aimActive = false;
    } else {
        input_.aimActive = false;
    }
    // The aim stick doubles as the trigger: holding it aims *and* fires, the
    // big fire disc stays a plain trigger.
    input_.fire = touchFire_ || touchFireLatch_ > 0.f || touchAim_ != -1;
}

// Map an SDL normalized finger position into logical UI coordinates.
//
// SDL's Android backend normalises SDL_FINGER coordinates against the game's
// SurfaceView - the letterboxed content area - not against the physical
// display.  The value is therefore already relative to the logical canvas, so
// multiplying by the logical size is exact and independent of window size,
// letterbox offsets and display rotation.  (Doing the letterbox arithmetic
// against SDL_GetRendererOutputSize instead shifted every tap sideways by up
// to 160 px, which made all edge controls unpressable.)
static Vec2 fingerToLogical(SDL_Renderer* r, float fx, float fy) {
    int lw = 0, lh = 0;
    SDL_RenderGetLogicalSize(r, &lw, &lh);
    if (lw <= 0) lw = (int)VIEW_W;
    if (lh <= 0) lh = (int)VIEW_H;
    return {std::clamp(fx, 0.f, 1.f) * (float)lw,
            std::clamp(fy, 0.f, 1.f) * (float)lh};
}

void Game::handleTouch(SDL_Event& e) {
    if (!touchMode_) return;
    touchui::Layout t = touchui::layout();
    const float slop = 10.f;
    switch (e.type) {
        case SDL_FINGERDOWN: {
            Vec2 p = fingerToLogical(renderer_, e.tfinger.x, e.tfinger.y);
            input_.mouse = p;
            // Menus (and full-screen raid overlays) are mouse driven, so a
            // touch there becomes a pointer press.  In live gameplay the touch
            // is a virtual control instead: pressing the pointer down while
            // dragging the move stick would otherwise autofire the weapon.
            if (screen_ != Screen::RAID || raid_.touchBlocked()) {
                input_.pressPos = p;
                input_.down = true;
                input_.pressed = true;
                break;
            }

            // Action buttons take priority over the sticks.
            if (touchui::hit(p, t.fire, t.fireR + slop)) {
                touchFireBtn_ = e.tfinger.fingerId;
                touchFire_ = true;
                touchFireLatch_ = 0.08f; // a quick tap still fires
                break;
            }
            if (touchui::hit(p, t.knife, t.btnR + slop))  { input_.knifePressed = true; break; }
            if (touchui::hit(p, t.reload, t.btnR + slop)) { input_.reloadPressed = true; break; }
            if (touchui::hit(p, t.bag, t.btnR + slop))    { input_.backpackPressed = true; break; }
            if (touchui::hit(p, t.med1, t.btnR + slop))   { input_.med1Pressed = true; break; }
            if (touchui::hit(p, t.med2, t.btnR + slop))   { input_.med2Pressed = true; break; }
            if (touchui::hit(p, t.light, t.btnR + slop))  { input_.lightPressed = true; break; }
            if (touchui::hit(p, t.pause, t.pauseR + slop)) {
                input_.hit[SDL_SCANCODE_ESCAPE] = true;
                break;
            }
            if (touchui::hit(p, t.search, t.searchR + slop)) {
                if (raid_.onExtract()) { input_.extractPressed = true; touchActionBtn_ = e.tfinger.fingerId; }
                else if (raid_.nearLoot()) { input_.interactPressed = true; touchActionBtn_ = e.tfinger.fingerId; }
                break;
            }

            // Sticks: a press on (or near) a base grabs it, otherwise the
            // screen half decides, so players never have to aim for the ring.
            const bool lower = p.y > 360.f;
            if (touchMove_ == -1 && (touchui::hit(p, t.move.base, t.move.r + 30.f) ||
                                     (lower && p.x < 520.f))) {
                touchMove_ = e.tfinger.fingerId;
                moveCur_ = p;
            } else if (touchAim_ == -1 && (touchui::hit(p, t.aim.base, t.aim.r + 30.f) ||
                                           (lower && p.x > 760.f))) {
                touchAim_ = e.tfinger.fingerId;
                aimCur_ = p;
            }
            applyTouchSticks();
            break;
        }
        case SDL_FINGERMOTION: {
            Vec2 p = fingerToLogical(renderer_, e.tfinger.x, e.tfinger.y);
            input_.mouse = p; // keep hover tracking on any screen
            if (e.tfinger.fingerId == touchMove_) moveCur_ = p;
            else if (e.tfinger.fingerId == touchAim_) aimCur_ = p;
            applyTouchSticks();
            break;
        }
        case SDL_FINGERUP: {
            const SDL_FingerID id = e.tfinger.fingerId;
            const bool virtualControl = (id == touchFireBtn_ || id == touchActionBtn_ ||
                                         id == touchMove_ || id == touchAim_);
            if (!virtualControl) {
                input_.released = true;
                input_.down = false;
            }
            if (e.tfinger.fingerId == touchMove_) touchMove_ = -1;
            if (e.tfinger.fingerId == touchAim_) touchAim_ = -1;
            if (e.tfinger.fingerId == touchFireBtn_) {
                touchFireBtn_ = -1;
                touchFire_ = false;
            }
            if (e.tfinger.fingerId == touchActionBtn_) touchActionBtn_ = -1;
            applyTouchSticks();
            break;
        }
        default: break;
    }
}

// Render the touch controls, styled after the reference build's mobile HUD.
void Game::drawTouchOverlay() {
    if (!touchMode_) return;
    touchui::Layout t = touchui::layout();

    // ---- sticks ----------------------------------------------------------
    auto stick = [&](const touchui::Stick& s, Vec2 cur, bool active, const char* label, Col accent) {
        ui_.circle(s.base, s.r, active ? Col(22, 19, 9, 130) : Col(10, 15, 11, 120));
        ui_.ring(s.base, s.r, withAlpha(accent, active ? 180 : 74), active ? 1.8f : 1.2f, 46);
        ui_.ring(s.base, s.r * .72f, withAlpha(accent, active ? 58 : 24), 1.f, 40);
        Vec2 d = cur - s.base;
        float len = length(d), maxR = s.r * .72f;
        if (len > maxR) d = d * (maxR / len);
        Vec2 k = s.base + d;
        ui_.circle(k, s.r * .38f, withAlpha(accent, active ? 62 : 26));
        ui_.ring(k, s.r * .38f, withAlpha(accent, active ? 220 : 120),
                 active ? 2.2f : 1.3f, 32);
        ui_.text(label, s.base.x, s.base.y + s.r + 10, 10,
                 active ? withAlpha(accent, 235) : withAlpha(C_MUTED, 200), ALIGN_CENTER);
    };
    const bool aimFiring = touchAim_ != -1;
    stick(t.move, touchMove_ != -1 ? moveCur_ : t.move.base, touchMove_ != -1, "移动", C_ACCENT);
    stick(t.aim,  aimFiring ? aimCur_ : t.aim.base,  aimFiring,
          aimFiring ? "瞄准开火" : "瞄准", aimFiring ? C_GOLD : C_ACCENT);

    // ---- round action buttons --------------------------------------------
    auto rbtn = [&](Vec2 c, float r, const char* label, bool lit, int px) {
        ui_.circle(c, r, Col(8, 12, 9, 168));
        if (lit) ui_.circle(c, r - 1, withAlpha(C_ACCENT, 44));
        ui_.ring(c, r, withAlpha(C_ACCENT, lit ? 235 : 104), lit ? 2.4f : 1.2f, 34);
        ui_.text(label, c.x, c.y - px * .55f, px,
                 lit ? C_TEXT : withAlpha(C_TEXT, 225), ALIGN_CENTER);
    };

    // Fire: the one large amber control, like the reference's fire disc.
    const bool firing = touchFire_ && touchFireBtn_ != -1;
    ui_.circle(t.fire, t.fireR, Col(26, 19, 9, 130));
    if (firing) ui_.circle(t.fire, t.fireR - 2, withAlpha(C_GOLD, 66));
    ui_.ring(t.fire, t.fireR, withAlpha(C_GOLD, firing ? 245 : 186), firing ? 3.f : 1.8f, 46);
    ui_.ring(t.fire, t.fireR * .82f, withAlpha(C_GOLD, 54), 1.f, 40);
    ui_.text("开火", t.fire.x, t.fire.y - 9, 16, firing ? C_GOLD : C_TEXT, ALIGN_CENTER);

    rbtn(t.knife,  t.btnR, "刀", false, 14);
    rbtn(t.reload, t.btnR, "换", false, 14);
    rbtn(t.bag,    t.btnR, "包", false, 13);
    rbtn(t.med1,   t.btnR, "绷", false, 13);
    rbtn(t.med2,   t.btnR, "针", false, 13);
    rbtn(t.light,  t.btnR, "光", false, 13);

    // Pause: small corner disc, fed through the ESC path.
    ui_.circle(t.pause, t.pauseR, Col(8, 12, 9, 170));
    ui_.ring(t.pause, t.pauseR, withAlpha(C_ACCENT, 96), 1.2f, 26);
    ui_.fillF(t.pause.x - 6.f, t.pause.y - 7.f, 4.f, 14.f, withAlpha(C_TEXT, 225));
    ui_.fillF(t.pause.x + 2.f, t.pause.y - 7.f, 4.f, 14.f, withAlpha(C_TEXT, 225));

    // Contextual search / extract.
    if (screen_ == Screen::RAID) {
        if (raid_.onExtract()) {
            ui_.circle(t.search, t.searchR, Col(10, 20, 12, 170));
            ui_.ring(t.search, t.searchR, withAlpha(C_ACCENT, 220), 2.2f, 40);
            ui_.text("撤离", t.search.x, t.search.y - 7, 15, C_ACCENT, ALIGN_CENTER);
        } else if (raid_.nearLoot()) {
            ui_.circle(t.search, t.searchR, Col(22, 18, 8, 170));
            ui_.ring(t.search, t.searchR, withAlpha(C_GOLD, 220), 2.2f, 40);
            ui_.text("搜索", t.search.x, t.search.y - 7, 15, C_GOLD, ALIGN_CENTER);
        }
    }
}
