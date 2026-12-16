#pragma once
#include "core.h"
#include "data.h"
#include <unordered_map>

struct ItemStack {
    int id = 0;
    int count = 0;
};

// How the player wants to control the game.
enum class ControlMode { AUTO = 0, KEYBOARD = 1, TOUCH = 2 };

// Physical device the game is running on (detected at startup).
enum class DeviceKind { DESKTOP = 0, PHONE = 1, TABLET = 2 };

struct Settings {
    float volume = .8f;
    bool muted = false;
    bool shake = true;
    bool fullscreen = false;
    bool autofire = true;
    ControlMode control = ControlMode::AUTO;  // 0 auto, 1 keyboard+mouse, 2 touch
    float uiScale = 0.f;                       // 0 = auto (fit window), else multiplier
    bool tutorialSeen = false;                 // has the player finished the intro tutorial
    float deadzone = .18f;                     // touch joystick deadzone (0..1)
    bool showJoysticks = true;                 // show virtual sticks when in touch mode
    // 更新检查的偏好（随存档一起保存，不需要单独的文件）
    double lastUpdateCheck = 0.0;              // 上次检查更新的 Unix 时间戳，0 = 从没查过
    std::string skipVersion;                   // 玩家点过「跳过这个版本」的 tag
};

// Persistent save. Everything the player owns outside a raid lives here.
struct Profile {
    int coins = 1800;
    WeaponId weapon = WPN_PISTOL;
    ArmorId armor = ARM_NONE;   // body armour (kept in sync with armorSlots[ASL_BODY])
    ArmorId helmet = ARM_NONE;
    ArmorId rig = ARM_NONE;
    ArmorId armorSlots[ASL_COUNT] = {ARM_NONE, ARM_NONE, ARM_NONE};
    int backpack = 0;
    int ammo[AMMO_COUNT] = {24, 0, 0, 0};
    int bandages = 2;
    int medkits = 0;

    // Permanent unlocks. Gear is only lost when carried into a raid and dies.
    bool weaponOwned[WPN_COUNT] = {};
    bool armorOwned[ARM_COUNT] = {};
    bool bagOwned[4] = {true, false, false, false};

    std::vector<ItemStack> stash;
    int extracted = 0;
    int kills = 0;
    int lootValue = 0;
    int factoryExtracts = 0;
    int bossKills = 0;
    int raids = 0;
    int deaths = 0;
    int xp = 0;

    bool missionClaimed[5] = {false, false, false, false, false};
    Settings settings;

    int level() const { return 1 + xp / 700; }
    int xpIntoLevel() const { return xp % 700; }
    int xpForNext() const { return 700; }
    int backpackCapacity() const { return BACKPACKS[std::clamp(backpack, 0, 3)].capacity; }
    int gearValue() const;   // value of the gear + supplies currently carried
    bool ownsWeapon(WeaponId w) const { return (int)w >= 0 && (int)w < WPN_COUNT && weaponOwned[(int)w]; }
    bool ownsArmor(ArmorId a) const { return (int)a >= 0 && (int)a < ARM_COUNT && armorOwned[(int)a]; }
    bool ownsBackpack(int b) const { return b >= 0 && b < 4 && bagOwned[b]; }
    ArmorId equippedIn(ArmorSlot slot) const { return armorSlots[slot]; }
    void equip(ArmorId a) {
        if ((int)a < 0 || (int)a >= ARM_COUNT) return;
        ArmorSlot sl = armorSlot(a);
        armorSlots[sl] = a;
        if (sl == ASL_BODY) armor = a;
        else if (sl == ASL_HELMET) helmet = a;
        else rig = a;
    }

    int stashCount() const;
    int stashWeight() const;
    int stashValue() const;
    int countOf(ItemId id) const;
    int addItem(ItemId id, int count = 1);
    bool removeItem(ItemId id, int count = 1);
    int sellStack(int index, int count = -1);       // returns coins gained
    int sellAll();                                   // sells everything in the stash
    int sellJunk();                                  // sells rarity <= 1, returns coins
    void loseGearOnDeath();
    int missionProgress(int index) const;
    bool claimMission(int index);
    void addXp(int amount);
    std::string gearSummary() const;

    bool load(const std::string& path);
    bool save(const std::string& path) const;
};

std::string itemSummary(const std::vector<ItemStack>& items);
