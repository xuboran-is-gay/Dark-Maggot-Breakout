#include "profile.h"
#include <fstream>
#include <sstream>
#include <cstdio>

int Profile::gearValue() const {
    int v = WEAPONS[std::clamp((int)weapon, 0, (int)WPN_COUNT - 1)].price;
    for (int i = 0; i < ASL_COUNT; ++i)
        v += ARMORS[std::clamp((int)armorSlots[i], 0, (int)ARM_COUNT - 1)].price;
    v += BACKPACKS[std::clamp(backpack, 0, 3)].price;
    for (int i = 0; i < AMMO_COUNT; ++i) {
        int box = ammoBox((AmmoId)i);
        if (box > 0) v += (int)std::lround((double)ammo[i] * ammoPrice((AmmoId)i) / box);
    }
    v += bandages * 60 + medkits * 420;
    return v;
}

int Profile::stashCount() const {
    int n = 0;
    for (auto& s : stash) n += s.count;
    return n;
}

int Profile::stashWeight() const {
    float w = 0.f;
    for (auto& s : stash) if (s.id >= 0 && s.id < IT_COUNT) w += ITEMS[s.id].weight * s.count;
    return (int)std::lround(w * 1000.f);
}

int Profile::stashValue() const {
    int v = 0;
    for (auto& s : stash) if (s.id >= 0 && s.id < IT_COUNT) v += ITEMS[s.id].value * s.count;
    return v;
}

int Profile::countOf(ItemId id) const {
    for (auto& s : stash) if (s.id == (int)id) return s.count;
    return 0;
}

int Profile::addItem(ItemId id, int count) {
    if (count <= 0) return 0;
    for (auto& s : stash) if (s.id == (int)id) { s.count += count; return count; }
    stash.push_back({(int)id, count});
    return count;
}

bool Profile::removeItem(ItemId id, int count) {
    if (count <= 0) return true;
    for (size_t i = 0; i < stash.size(); ++i) {
        if (stash[i].id == (int)id) {
            if (stash[i].count < count) return false;
            stash[i].count -= count;
            if (stash[i].count <= 0) stash.erase(stash.begin() + (long)i);
            return true;
        }
    }
    return false;
}

int Profile::sellStack(int index, int count) {
    if (index < 0 || index >= (int)stash.size()) return 0;
    ItemStack& s = stash[(size_t)index];
    if (s.id < 0 || s.id >= IT_COUNT) return 0;
    int n = count <= 0 ? s.count : std::min(count, s.count);
    int gained = ITEMS[s.id].value * n;
    coins += gained;
    s.count -= n;
    if (s.count <= 0) stash.erase(stash.begin() + index);
    return gained;
}

int Profile::sellAll() {
    int gained = 0;
    for (auto& s : stash) if (s.id >= 0 && s.id < IT_COUNT) gained += ITEMS[s.id].value * s.count;
    coins += gained;
    stash.clear();
    return gained;
}

int Profile::sellJunk() {
    int gained = 0;
    for (auto& s : stash) if (s.id >= 0 && s.id < IT_COUNT && ITEMS[s.id].rarity <= 0)
        gained += ITEMS[s.id].value * s.count;
    coins += gained;
    for (size_t i = 0; i < stash.size();) {
        if (stash[i].id >= 0 && stash[i].id < IT_COUNT && ITEMS[stash[i].id].rarity <= 0)
            stash.erase(stash.begin() + (long)i);
        else ++i;
    }
    return gained;
}

void Profile::loseGearOnDeath() {
    if (weapon > WPN_NONE && weapon < WPN_COUNT && weapon != WPN_PISTOL)
        weaponOwned[(int)weapon] = false;
    for (int i = 0; i < ASL_COUNT; ++i) {
        ArmorId a = armorSlots[i];
        if ((int)a > 0 && (int)a < ARM_COUNT) armorOwned[(int)a] = false;
        armorSlots[i] = ARM_NONE;
    }
    if (backpack > 0 && backpack < 4) bagOwned[backpack] = false;
    weapon = WPN_PISTOL;
    armor = ARM_NONE;
    helmet = ARM_NONE;
    rig = ARM_NONE;
    backpack = 0;
    for (int i = 0; i < AMMO_COUNT; ++i) ammo[i] = 0;
    ammo[0] = 18;
    bandages = 1;
    medkits = 0;
}

int Profile::missionProgress(int index) const {
    if (index < 0 || index >= 5) return 0;
    switch (MISSIONS[index].metric) {
        case MM_EXTRACTS: return extracted;
        case MM_KILLS: return kills;
        case MM_LOOT: return lootValue;
        case MM_FACTORY: return factoryExtracts;
        case MM_BOSS: return bossKills;
    }
    return 0;
}

bool Profile::claimMission(int index) {
    if (index < 0 || index >= 5 || missionClaimed[index]) return false;
    const MissionDef& m = MISSIONS[index];
    if (missionProgress(index) < m.target) return false;
    missionClaimed[index] = true;
    coins += m.rewardCoins;
    if (m.weapon != WPN_NONE) {
        if ((int)weapon < (int)m.weapon) {
            weapon = m.weapon;
            weaponOwned[(int)m.weapon] = true;
        } else coins += WEAPONS[m.weapon].price;
    }
    if (m.armor != ARM_NONE) {
        ArmorId cur = armorSlots[armorSlot(m.armor)];
        if (ARMORS[cur].price < ARMORS[m.armor].price) {
            equip(m.armor);
            armorOwned[(int)m.armor] = true;
        } else coins += ARMORS[m.armor].price;
    }
    return true;
}

void Profile::addXp(int amount) {
    if (amount <= 0) return;
    xp += amount;
}

std::string Profile::gearSummary() const {
    return std::string(WEAPONS[weapon].name) + " · " + ARMORS[armorSlots[ASL_HELMET]].name +
           " · " + ARMORS[armorSlots[ASL_BODY]].name + " · " + ARMORS[armorSlots[ASL_RIG]].name +
           " · " + BACKPACKS[std::clamp(backpack, 0, 3)].name;
}

bool Profile::save(const std::string& path) const {
    std::string tmp = path + ".tmp";
    std::ofstream f(tmp, std::ios::trunc);
    if (!f) return false;
    f << "MAGGOT_SAVE 8\n";
    f << "coins " << coins << "\n";
    f << "gear " << (int)weapon << " " << (int)armor << " " << backpack << "\n";
    f << "armors " << (int)armorSlots[0] << " " << (int)armorSlots[1] << " " << (int)armorSlots[2] << "\n";
    f << "ammo";
    for (int i = 0; i < AMMO_COUNT; ++i) f << " " << ammo[i];
    f << "\n";
    f << "meds " << bandages << " " << medkits << "\n";
    f << "stats " << extracted << " " << kills << " " << lootValue << " " << factoryExtracts
      << " " << bossKills << " " << raids << " " << deaths << " " << xp << "\n";
    f << "settings " << settings.volume << " " << settings.muted << " " << settings.shake << " " << settings.fullscreen << "\n";
    f << "autofire " << (settings.autofire ? 1 : 0) << "\n";
    f << "ctrl " << (int)settings.control << " " << settings.uiScale << " "
      << (settings.tutorialSeen ? 1 : 0) << " " << settings.deadzone << " "
      << (settings.showJoysticks ? 1 : 0) << "\n";
    f << "missions";
    for (int i = 0; i < 5; ++i) f << " " << (missionClaimed[i] ? 1 : 0);
    f << "\n";
    f << "owned";
    for (bool v : weaponOwned) f << " " << (v ? 1 : 0);
    for (bool v : armorOwned) f << " " << (v ? 1 : 0);
    for (bool v : bagOwned) f << " " << (v ? 1 : 0);
    f << "\n";
    f << "upd " << (long long)settings.lastUpdateCheck << " "
      << (settings.skipVersion.empty() ? "-" : settings.skipVersion) << "\n";
    for (auto& s : stash) if (s.count > 0) f << "item " << s.id << " " << s.count << "\n";
    f.close();
    if (!f) return false;
    std::remove(path.c_str());
    if (std::rename(tmp.c_str(), path.c_str()) != 0) {
        std::remove(tmp.c_str());
        return false;
    }
    return true;
}

bool Profile::load(const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    std::string header;
    int version = 0;
    if (!(f >> header >> version) || header != "MAGGOT_SAVE" || version < 1) return false;
    std::string key;
    Profile def;
    *this = def;
    stash.clear();
    int rawArmor = -1;
    while (f >> key) {
        if (key == "coins") f >> coins;
        else if (key == "gear") {
            int w = 0, a = 0;
            f >> w >> a >> backpack;
            weapon = (WeaponId)std::clamp(w, 0, (int)WPN_COUNT - 1);
            armor = (ArmorId)std::clamp(a, 0, (int)ARM_COUNT - 1);
            rawArmor = a;
        } else if (key == "armors") {
            int h = 0, b = 0, r = 0;
            f >> h >> b >> r;
            armorSlots[ASL_HELMET] = (ArmorId)std::clamp(h, 0, (int)ARM_COUNT - 1);
            armorSlots[ASL_BODY] = (ArmorId)std::clamp(b, 0, (int)ARM_COUNT - 1);
            armorSlots[ASL_RIG] = (ArmorId)std::clamp(r, 0, (int)ARM_COUNT - 1);
        } else if (key == "ammo") {
            for (int i = 0; i < AMMO_COUNT; ++i) f >> ammo[i];
        } else if (key == "meds") f >> bandages >> medkits;
        else if (key == "stats") f >> extracted >> kills >> lootValue >> factoryExtracts >> bossKills >> raids >> deaths >> xp;
        else if (key == "settings") f >> settings.volume >> settings.muted >> settings.shake >> settings.fullscreen;
        else if (key == "autofire") { int v = 1; f >> v; settings.autofire = v != 0; }
        else if (key == "ctrl") {
            int c = 0, tut = 0, joy = 1;
            float scale = 0.f, dz = settings.deadzone;
            f >> c >> scale >> tut >> dz >> joy;
            settings.control = (ControlMode)std::clamp(c, 0, 2);
            settings.uiScale = std::clamp(scale, 0.f, 3.f);
            settings.tutorialSeen = tut != 0;
            settings.deadzone = std::clamp(dz, 0.f, .6f);
            settings.showJoysticks = joy != 0;
        }
        else if (key == "missions") for (int i = 0; i < 5; ++i) { int v = 0; f >> v; missionClaimed[i] = v != 0; }
        else if (key == "owned") {
            if (version >= 5) {
                for (bool& v : weaponOwned) { int n = 0; f >> n; v = n != 0; }
                for (bool& v : armorOwned) { int n = 0; f >> n; v = n != 0; }
                for (bool& v : bagOwned) { int n = 0; f >> n; v = n != 0; }
            } else {
                // v2-v4 stored 5 weapon, 4 body armour and 4 backpack flags.
                bool ow[5]{}, oa[4]{}, ob[4]{};
                for (bool& v : ow) { int n = 0; f >> n; v = n != 0; }
                for (bool& v : oa) { int n = 0; f >> n; v = n != 0; }
                for (bool& v : ob) { int n = 0; f >> n; v = n != 0; }
                for (int i = 0; i < 5; ++i) weaponOwned[i] = ow[i];
                armorOwned[ARM_NONE] = oa[0];
                armorOwned[ARM_LIGHT] = oa[1];
                armorOwned[ARM_PLATE] = oa[2];
                armorOwned[ARM_CARAPACE] = oa[3];
                for (int i = 0; i < 4; ++i) bagOwned[i] = ob[i];
            }
        } else if (key == "item") {
            int id = 0, n = 0;
            f >> id >> n;
            if (id >= 0 && id < IT_COUNT && n > 0) addItem((ItemId)id, n);
        } else if (key == "upd") {
            long long ts = 0;
            std::string skip;
            f >> ts >> skip;
            settings.lastUpdateCheck = (double)ts;
            if (skip != "-") settings.skipVersion = skip;
        } else {
            std::string rest;
            std::getline(f, rest);
        }
    }
    coins = std::clamp(coins, 0, 100000000);
    backpack = std::clamp(backpack, 0, 3);
    if (version == 5) {
        // v5 saves written before the v4->v5 ownership fix may have their
        // owned flags corrupted.  Restore the legacy item set once so an old
        // save can still swap between the gear it used to have; new v6 saves
        // keep normal ownership.
        for (int i = 1; i <= 4; ++i) weaponOwned[i] = true;
        armorOwned[ARM_LIGHT] = true;
        armorOwned[ARM_PLATE] = true;
        armorOwned[ARM_CARAPACE] = true;
        for (int i = 0; i < 4; ++i) bagOwned[i] = true;
    }
    if (version < 5) {
        // v4 body armour ids 1/2/3 became the new body-armour ids 5/6/7.
        ArmorId body = ARM_NONE;
        if (rawArmor == 1) body = ARM_LIGHT;
        else if (rawArmor == 2) body = ARM_PLATE;
        else if (rawArmor >= 3) body = ARM_CARAPACE;
        for (int i = 0; i < ASL_COUNT; ++i) armorSlots[i] = ARM_NONE;
        armorSlots[ASL_BODY] = body;
    }
    // Drop any item that sits in the wrong slot (e.g. a helmet saved in the
    // body slot by an older build).
    for (int i = 0; i < ASL_COUNT; ++i) {
        ArmorId id = armorSlots[i];
        if (id != ARM_NONE && (int)armorSlot(id) != i) armorSlots[i] = ARM_NONE;
    }
    // Starters and the currently equipped set must always be usable.
    weaponOwned[WPN_PISTOL] = true;
    armorOwned[ARM_NONE] = true;
    bagOwned[0] = true;
    if (weapon >= 0 && weapon < WPN_COUNT) weaponOwned[(int)weapon] = true;
    for (int i = 0; i < ASL_COUNT; ++i) armorOwned[(int)armorSlots[i]] = true;
    bagOwned[backpack] = true;
    // Keep the legacy alias fields in sync with the slot table.
    helmet = armorSlots[ASL_HELMET];
    rig = armorSlots[ASL_RIG];
    armor = armorSlots[ASL_BODY];
    for (int i = 0; i < AMMO_COUNT; ++i) ammo[i] = std::clamp(ammo[i], 0, 99999);
    bandages = std::clamp(bandages, 0, 999);
    medkits = std::clamp(medkits, 0, 999);
    settings.volume = clampF(settings.volume, 0.f, 1.f);
    return true;
}

std::string itemSummary(const std::vector<ItemStack>& items) {
    std::string out;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i) out += " · ";
        out += ITEMS[std::clamp(items[i].id, 0, IT_COUNT - 1)].name;
        if (items[i].count > 1) out += "×" + std::to_string(items[i].count);
    }
    return out;
}
