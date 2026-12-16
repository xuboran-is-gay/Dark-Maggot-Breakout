#pragma once
#include "core.h"
#include "data.h"
#include "font.h"
#include "audio.h"
#include "ui.h"
#include "profile.h"
#include "raid.h"
#include "updater.h"

enum class Screen { HUB, DEPLOY, LOADOUT, STASH, MISSIONS, SHOP, SETTINGS, RAID, RESULT };

struct GameOptions {
    bool screenshot = false;
    std::string shot;          // hub / deploy / stash / missions / shop / settings / raid / result
    std::string out;           // BMP output
    int map = 0;
    u64 seed = 0;
    bool noSave = false;
    bool keydebug = false;
    bool forceTouch = false; // --touch: preview the mobile HUD on desktop
};

class Game {
public:
    bool init(const GameOptions& opts);
    int run();
    void shutdown();

private:
    struct Notice {
        std::string text;
        Col color;
        float life = 0.f;
    };

    void update(float dt);
    void render();
    void renderMenuScene();
    void setScreen(Screen s);
    void beginRaid();
    void applyResult();
    bool screenshotSetup();
    bool screenshotSave();
    void saveGame(bool quiet = false);
    void notify(const std::string& text, Col color = C_TEXT);
    void updateNotices(float dt);
    void drawNotices();
    void drawBackdrop(float t, Col accent);
    void drawTopBar(bool back, const std::string& title, const std::string& sub = "",
                    Screen backTo = Screen::HUB);
    void drawWorm(float x, float y, float scale, float t, Col body, Col dark, bool crown = false);
    void drawStatCard(Rect rc, const std::string& label, const std::string& value, Col accent);
    void drawGearLine(float x, float y, float w);

    void drawHub();
    void drawDeploy();
    void drawLoadout();
    void drawStash();
    void drawMissions();
    void drawShop();
    void drawSettings();
    void drawResult();
    void drawTutorial();

    // Device / control-mode plumbing.
    DeviceKind detectDevice() const;
    ControlMode effectiveControl() const;
    void applyControlMode();
    void setupInputForControl();
    void setupAdaptiveViewport();
    void handleResize(int w, int h);

    void buyAmmo(AmmoId a);
    void buyMeds(int kind);
    void buyWeapon(WeaponId w);
    void buyArmor(ArmorId a);
    void buyBackpack(int b);
    void buyHelmet(ArmorId a);
    void buyBody(ArmorId a);
    void buyRig(ArmorId a);
    bool mapUnlocked(int i) const;

    // ---- 更新检查 ----
    void startUpdateCheck(bool force = false);  // 启动后台检查（非强制时按冷却时间跳过）
    void updateUpdater();        // 每帧推进：消费安装请求、提示发现新版本
    void drawUpdateSection(float x, float y, float w);  // 设置页顶部的更新条

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    Font font_;
    Audio audio_;
    UI ui_;
    Visual visual_;
    Input input_;
    Profile profile_;
    Raid raid_;
    Updater updater_;

    GameOptions opts_;
    Screen screen_ = Screen::HUB;
    bool running_ = true;
    bool loadedSave_ = false;
    bool resultApplied_ = false;
    bool confirmReset_ = false;
    bool screenshotMode_ = false;
    bool knifeRun_ = false;
    bool loadoutConfigured_ = false;
    int loadoutTab_ = 0;
    bool raidKnife_ = false;
    bool resultKnife_ = false;
    DeviceKind device_ = DeviceKind::DESKTOP;
    bool touchMode_ = false;
    bool tutorialOpen_ = false;
    int tutorialStep_ = 0;
    bool confirmBuy_ = false;      // auto-buy confirm dialog open
    int confirmBuyId_ = -1;        // weapon / armor / backpack index pending confirm
    int confirmBuyKind_ = 0;       // 0 weapon, 1 armor, 2 backpack
    // 更新提示：新版本第一次出现时弹一次 toast，之后不再重复打扰。
    std::string updateToasted_;    // 已经提示过的 tag
    bool updateInstallPending_ = false;  // 玩家点了安装，等这一帧结束就退出

    // ---- touch layer state ----
    SDL_FingerID touchMove_ = -1;  // finger id driving the left joystick
    SDL_FingerID touchAim_ = -1;   // finger id driving the right joystick
    Vec2 moveOrigin_{0, 0};        // where the left joystick anchor was placed
    Vec2 moveCur_{0, 0};           // current finger position on the left joystick
    Vec2 aimOrigin_{0, 0};         // right joystick anchor
    Vec2 aimCur_{0, 0};            // right joystick finger position
    bool touchFire_ = false;       // fire ring held => firing
    SDL_FingerID touchFireBtn_ = -1; // finger id holding the fire ring
    SDL_FingerID touchActionBtn_ = -1; // finger id holding 搜索/撤离
    float touchFireLatch_ = 0.f;       // keeps a tapped fire ring firing one frame
    void applyTouchSticks();
    SDL_FingerID touchMouseId_ = 0; // virtual finger id used by the mouse in touch mode
    int touchBtnW_ = 0, touchBtnH_ = 0; // cached logical screen size for layout

    // Device / control-mode plumbing.
    void drawTouchOverlay();
    void handleTouch(SDL_Event& e);

    int deployMap_ = 0;
    int stashSel_ = -1;
    int stashScroll_ = 0;
    int shopTab_ = 0;
    int lastXp_ = 0;
    float time_ = 0.f;
    float hoverTime_ = 0.f;
    u64 raidSeed_ = 0;

    std::string savePath_ = "save.dat";
    std::string assetPath_ = "assets/font.bin";
    std::string updateWorkDir_ = ".";   // 更新包的下载/解压目录（可写）
    RaidResult result_;
    std::vector<Notice> notices_;
};
