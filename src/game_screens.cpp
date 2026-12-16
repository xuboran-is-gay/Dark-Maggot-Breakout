#include "game.h"
#include "art.h"
#include <cstdio>

namespace {
std::string kgText(int grams) {
    int whole = grams / 1000;
    int frac = (grams % 1000) / 100;
    return std::to_string(whole) + "." + std::to_string(frac) + " kg";
}

std::string kindName(ItemKind k) {
    switch (k) {
        case IK_JUNK: return "废料";
        case IK_FOOD: return "食物";
        case IK_TECH: return "电子";
        case IK_ORGANIC: return "有机";
        case IK_TREASURE: return "珍藏";
        case IK_AMMO: return "弹药";
        case IK_MED: return "医疗";
    }
    return "未知";
}

int sellPrice(int id, int count) {
    if (id < 0 || id >= IT_COUNT) return 0;
    return ITEMS[id].value * count;
}
} // namespace

void Game::drawHub() {
    drawBackdrop(time_, C_ACCENT);
    drawTopBar(false, "", "");

    // ---- operator panel -------------------------------------------------
    ui_.panel({48, 96, 372, 682}, Col(12, 18, 11, 228), C_BORDER, 12);
    ui_.fillF(48, 96, 4, 682, C_ACCENT);
    visual_.drawGlow(renderer_, {130.f, 200.f}, 170.f, C_ACCENT, .10f);
    drawWorm(126.f, 196.f, 1.45f, time_, Col(178, 213, 112), Col(74, 98, 48));
    ui_.text("无名蛆", 200, 142, 26, C_TEXT);
    ui_.text("Lv." + std::to_string(profile_.level()) + "  ·  腐化新贵", 200, 176, 13, C_ACCENT);
    ui_.text("经验  " + std::to_string(profile_.xpIntoLevel()) + " / " + std::to_string(profile_.xpForNext()),
             200, 202, 11, C_MUTED);
    ui_.bar({200, 220, 190, 6}, (float)profile_.xpIntoLevel() / (float)profile_.xpForNext(),
            C_ACCENT, Col(8, 11, 8, 220), C_BORDER);

    ui_.text("当前配装", 72, 292, 12, C_MUTED);
    drawGearLine(72, 310, 324);
    ui_.text("备弹  " + std::to_string(profile_.ammo[0]) + " / " + std::to_string(profile_.ammo[1]) +
             " / " + std::to_string(profile_.ammo[2]), 72, 368, 11, C_MUTED);

    // ---- menu -----------------------------------------------------------
    struct Entry { const char* label; Screen to; bool primary; const char* note; };
    const Entry entries[] = {
        {"潜入行动", Screen::DEPLOY, true, "进入封锁区"},
        {"黑市交易", Screen::SHOP, false, "装备与补给"},
        {"蛆巢仓库", Screen::STASH, false, "战利品与销赃"},
        {"任务委托", Screen::MISSIONS, false, "领取悬赏"},
        {"设置", Screen::SETTINGS, false, "音量与存档"},
        {"退出", Screen::HUB, false, "回到黑暗"},
    };
    int y = 394;
    for (int i = 0; i < 6; ++i) {
        Rect r{72, (float)y, 324, 46};
        bool clicked = ui_.button(r, entries[i].label, true, entries[i].primary, 18);
        ui_.text(entries[i].note, r.right() - 14, r.y + 16, 10,
                 entries[i].primary ? C_INK.withA(150) : C_MUTED, ALIGN_RIGHT);
        if (clicked) {
            if (i == 5) {
                saveGame(true);
                running_ = false;
            } else {
                setScreen(entries[i].to);
            }
        }
        y += 55;
    }
    ui_.text("本地存档 · 自动保存", 72, 752, 10, Col(104, 116, 88));

    // ---- hero -----------------------------------------------------------
    Rect hero{452, 96, 780, 356};
    ui_.panel(hero, Col(11, 17, 10, 224), C_BORDER, 16);
    ui_.fillF(hero.x, hero.y, 5, hero.h, withAlpha(C_ACCENT, 200));
    for (int i = 0; i < 4; ++i) {
        ui_.ring({1000.f, 250.f}, 96.f + i * 28.f, withAlpha(C_ACCENT, 18), 1.f, 40);
    }
    ui_.text("封锁区 · 第 07 区", 486, 126, 12, C_ACCENT);
    ui_.text("在腐败里，", 486, 154, 44, C_TEXT);
    ui_.text("向上蠕动。", 486, 210, 44, C_ACCENT);
    ui_.line({486, 274}, {852, 274}, C_BORDER, 1.f);
    ui_.wrapped("你是一条被丢进封锁区的蛆。这里的每一枚硬币都沾着别人的体液，每一口吃的都可能要命。"
                "带得走的叫战利品，带不走的叫肥料。", 486, 290, 14, C_MUTED, 430, 3);
    ui_.text("“别怕，下面还有更深的。”", 486, 384, 13, C_ACCENT2);
    visual_.drawGlow(renderer_, {1004.f, 250.f}, 160.f, C_ACCENT, .10f);
    drawWorm(1004.f, 250.f, 2.3f, time_ * .9f, Col(166, 204, 102), Col(68, 92, 44));

    // ---- stats ----------------------------------------------------------
    drawStatCard({452, 472, 246, 104}, "成功撤离", std::to_string(profile_.extracted), C_ACCENT);
    drawStatCard({719, 472, 246, 104}, "累计击杀", std::to_string(profile_.kills), C_GOLD);
    drawStatCard({986, 472, 246, 104}, "仓库估值", formatMoney(profile_.stashValue()), C_CYAN);

    // ---- briefing -------------------------------------------------------
    Rect bp{452, 596, 780, 182};
    ui_.panel(bp, Col(12, 18, 11, 228), C_BORDER, 12);
    ui_.text("行动简报", 474, 614, 12, C_MUTED);
    const MapDef& md = MAPS[deployMap_];
    ui_.text(md.name, 474, 636, 30, C_TEXT);
    ui_.text(md.risk + std::string("  ·  ") + md.code, 474, 676, 12,
             deployMap_ == 2 ? C_DANGER : (deployMap_ == 1 ? C_GOLD : C_ACCENT));
    ui_.wrapped(md.desc, 474, 700, 12, C_MUTED, 470, 3);
    ui_.text("敌人 " + std::to_string(md.enemies) + "   ·   容器 " + std::to_string(md.containers) +
             "   ·   限时 " + formatTime((float)md.timer), 474, 750, 11, C_MUTED);

    int nextMission = -1;
    for (int i = 0; i < 5; ++i) {
        if (!profile_.missionClaimed[i] && profile_.missionProgress(i) < MISSIONS[i].target) {
            nextMission = i;
            break;
        }
    }
    ui_.line({966, 620}, {966, 756}, C_BORDER, 1.f);
    ui_.text("当前委托", 990, 616, 11, C_MUTED);
    if (nextMission >= 0) {
        ui_.text(MISSIONS[nextMission].name, 990, 638, 18, C_TEXT);
        float prog = (float)std::min(profile_.missionProgress(nextMission), MISSIONS[nextMission].target) /
                     (float)MISSIONS[nextMission].target;
        ui_.bar({990, 668, 214, 7}, prog, C_GOLD, Col(8, 11, 8, 220), C_BORDER);
        ui_.text(std::to_string(profile_.missionProgress(nextMission)) + " / " +
                 std::to_string(MISSIONS[nextMission].target), 1204, 682, 11, C_MUTED, ALIGN_RIGHT);
    } else {
        ui_.text("没有进行中的委托", 990, 640, 15, C_ACCENT);
    }
    if (ui_.button({990, 710, 214, 40}, "准备潜入", true, true, 16)) {
        setScreen(Screen::DEPLOY);
    }
}

void Game::drawDeploy() {
    drawBackdrop(time_, MAPS[deployMap_].accent);
    drawTopBar(true, "潜入准备", "选择封锁区 · 检查弹药 · 活着回来");

    const float cardY = 96.f, cardH = 208.f, cardW = 252.f;
    for (int i = 0; i < 3; ++i) {
        const MapDef& md = MAPS[i];
        Rect r{48.f + i * 268.f, cardY, cardW, cardH};
        bool unlocked = mapUnlocked(i);
        bool sel = i == deployMap_;
        bool hov = ui_.hovered(r);
        Col acc = i == 0 ? C_ACCENT : (i == 1 ? C_GOLD : C_DANGER);
        Col fill = sel ? Col(24, 34, 21, 245) : (hov && unlocked ? Col(19, 27, 17, 238) : Col(12, 18, 11, 226));
        ui_.chamfer(r, 8, fill);
        ui_.chamferOutline(r, 8, sel ? acc : (hov && unlocked ? C_ACCENT2 : C_BORDER), sel ? 2.f : 1.f);
        ui_.fillF(r.x, r.y, r.w, 4, acc);
        ui_.text(md.risk, r.x + 16, r.y + 18, 12, acc);
        ui_.text(md.name, r.x + 16, r.y + 38, 27, C_TEXT);
        ui_.text(md.code, r.x + 16, r.y + 72, 10, C_MUTED);
        ui_.wrapped(md.desc, r.x + 16, r.y + 96, 11, C_MUTED, r.w - 32, 2);
        ui_.line({r.x + 16, r.y + 142}, {r.right() - 16, r.y + 142}, C_BORDER, 1.f);
        ui_.text("敌人", r.x + 16, r.y + 152, 10, C_MUTED);
        ui_.text(std::to_string(md.enemies), r.x + 16, r.y + 166, 16, C_TEXT);
        ui_.text("容器", r.x + 76, r.y + 152, 10, C_MUTED);
        ui_.text(std::to_string(md.containers), r.x + 76, r.y + 166, 16, C_TEXT);
        ui_.text("限时", r.x + 136, r.y + 152, 10, C_MUTED);
        ui_.text(formatTime((float)md.timer), r.x + 136, r.y + 166, 14, C_TEXT);
        ui_.text("战备", r.x + 196, r.y + 152, 10, C_MUTED);
        ui_.text(md.gearReq == 0 ? "0" : formatMoney(md.gearReq), r.x + 196, r.y + 166, 13,
                 profile_.gearValue() >= md.gearReq ? C_ACCENT : C_DANGER);
        if (md.boss) {
            ui_.chamfer({r.right() - 62, r.y + 14, 46, 22}, 4, withAlpha(C_DANGER, 45));
            ui_.text("BOSS", r.right() - 39, r.y + 17, 10, C_DANGER, ALIGN_CENTER);
        }
        if (!unlocked) {
            ui_.fillF(r.x + 1, r.y + 4, r.w - 2, r.h - 5, Col(6, 8, 6, 205));
            ui_.text("锁 定", r.x + r.w * .5f, r.y + 64, 22, C_MUTED, ALIGN_CENTER);
            ui_.text("需成功撤离 " + std::to_string(md.unlockExtracts) + " 次", r.x + r.w * .5f,
                     r.y + 100, 11, C_MUTED, ALIGN_CENTER);
            ui_.text("当前 " + std::to_string(profile_.extracted) + " 次", r.x + r.w * .5f,
                     r.y + 120, 11, Col(106, 114, 94), ALIGN_CENTER);
        }
        if (unlocked && hov && input_.released && r.contains(input_.pressPos)) {
            deployMap_ = i;
            audio_.play(SFX_UI_CLICK, .55f, 1.1f);
        }
    }

    // ---- selected map detail -------------------------------------------
    const MapDef& md = MAPS[deployMap_];
    Col acc = deployMap_ == 0 ? C_ACCENT : (deployMap_ == 1 ? C_GOLD : C_DANGER);
    Rect det{48, 326, 788, 456};
    ui_.panel(det, Col(12, 18, 11, 230), C_BORDER, 12);
    ui_.fillF(det.x, det.y, 4, det.h, acc);
    ui_.text("目标区域", 72, 344, 11, C_MUTED);
    ui_.text(md.name, 72, 364, 38, C_TEXT);
    ui_.text(std::string(md.risk) + "  ·  " + md.code, 72, 414, 13, acc);
    int effectiveGear = knifeRun_ ? 0 : profile_.gearValue();
    bool gearOk = effectiveGear >= md.gearReq;
    ui_.text("入场战备", 600, 348, 11, C_MUTED);
    ui_.text(md.gearReq == 0 ? "0 · 无门槛" : formatMoney(md.gearReq), 812, 342, 22,
             gearOk ? C_ACCENT : C_DANGER, ALIGN_RIGHT);
    ui_.text(knifeRun_ ? "跑刀 · 有效战备 0" : "当前 " + formatMoney(profile_.gearValue()), 812, 372, 11,
             gearOk ? C_MUTED : C_DANGER, ALIGN_RIGHT);
    ui_.wrapped(md.desc, 72, 444, 14, C_MUTED, 720, 3);
    ui_.line({72, 502}, {812, 502}, C_BORDER, 1.f);
    ui_.text("撤离方式", 72, 522, 13, C_ACCENT);
    ui_.text("2 个随机撤离点 · 绿色信号烟", 72, 546, 12, C_MUTED);
    ui_.diamond({82, 580}, 5, C_ACCENT);
    ui_.text("进入区域后，地图与边缘指示器会标出撤离点", 96, 571, 12, C_MUTED);
    ui_.diamond({82, 604}, 5, C_ACCENT);
    ui_.text("在撤离点内长按 E 三秒，期间不能移动", 96, 595, 12, C_MUTED);
    ui_.diamond({82, 628}, 5, C_ACCENT);
    ui_.text(knifeRun_ ? "跑刀：不携带装备，死亡只失去本次战利品"
                       : "死亡会丢失武器、护甲、背包、弹药与本次战利品",
             96, 619, 12, knifeRun_ ? C_ACCENT.withA(210) : C_DANGER.withA(210));
    ui_.line({72, 660}, {812, 660}, C_BORDER, 1.f);
    ui_.text("行动建议", 72, 676, 12, C_GOLD);
    const char* tip = deployMap_ == 0
        ? "贴着墙走。拾荒蛆的枪法很差，但它们的数量不差。先搜医疗箱，再考虑打架。"
        : (deployMap_ == 1 ? "货架之间没有真正的掩体。听到多把枪声时，先退，再绕。值钱货多在冷库和收银台。"
                           : "蛆王在通风管附近。没有铁皮龟壳以上，别正面对枪。带足 5.56 和止痛针。");
    ui_.wrapped(tip, 72, 700, 13, C_TEXT, 720, 3);
    ui_.text("入场后：WASD 移动 · 长按左键连发 · V 切刀 · E 搜刮/撤离 · TAB 地图", 72, 752, 10, C_MUTED);

    // ---- loadout --------------------------------------------------------
    Rect lo{860, 96, 372, 686};
    ui_.panel(lo, Col(12, 18, 11, 234), C_BORDER, 12);
    ui_.fillF(lo.x, lo.y, 4, lo.h, C_ACCENT);
    ui_.text("本次配装", 882, 110, 21, C_TEXT);
    if (ui_.button({1044, 106, 168, 28}, "更换配装", true, false, 12)) {
        loadoutConfigured_ = true;
        setScreen(Screen::LOADOUT);
        audio_.play(SFX_UI_CLICK, .55f, 1.05f);
        return;
    }

    const WeaponDef& wp = WEAPONS[profile_.weapon];
    const ArmorDef& hd = ARMORS[profile_.armorSlots[ASL_HELMET]];
    const ArmorDef& ar = ARMORS[profile_.armorSlots[ASL_BODY]];
    const ArmorDef& rg = ARMORS[profile_.armorSlots[ASL_RIG]];
    const BackpackDef& bp = BACKPACKS[std::clamp(profile_.backpack, 0, 3)];

    // Animated preview using the same art as the raid.
    Rect pv{882, 138, 330, 112};
    ui_.panel(pv, Col(9, 14, 9, 230), C_BORDER, 8);
    ui_.text("动态预览", pv.x + 10, pv.y + 7, 9, C_ACCENT);
    ui_.text("当前配装", pv.right() - 10, pv.y + 7, 9, C_MUTED, ALIGN_RIGHT);
    float bob = std::sin(time_ * 2.4f) * 2.f;
    Vec2 c{1048.f, 198.f + bob};
    Vec2 bpos = c - Vec2(38, 2);
    float bs = 11.f + profile_.backpack * 1.8f;
    ui_.circle(bpos + Vec2(0, 2), bs + 2, Col(0, 0, 0, 80), 14);
    ui_.circle(bpos, bs, withAlpha(bp.accent, 220), 14);
    drawMaggotArt(ui_, c, 0.f, 1.55f, Col(190, 216, 98), Col(76, 99, 39), time_ * 2.2f, false, false);
    Vec2 head = c + Vec2(23, 0);
    if (ar.armor > 0) {
        ui_.line(c + Vec2(-14, -17), c + Vec2(16, -14), withAlpha(ar.accent, 220), 3.2f);
        ui_.line(c + Vec2(-14, 13), c + Vec2(16, 10), withAlpha(ar.accent, 220), 3.2f);
    }
    if (rg.slots > 0 || rg.armor > 0) {
        for (int k = -1; k <= 1; ++k) {
            ui_.chamfer({c.x + k * 9.f - 3.f, c.y + 2.f, 6, 6}, 1, withAlpha(rg.accent, 235));
        }
    }
    if (hd.armor > 0) {
        ui_.ellipse(head + Vec2(0, -9), 14, 7, withAlpha(hd.accent, 235), 12);
        ui_.line(head + Vec2(-13, -3), head + Vec2(13, -3), withAlpha(hd.accent, 255), 2.f);
    }
    if (knifeRun_) drawKnifeArt(ui_, c + Vec2(34, 5), 0.f, 1.15f, Col(200, 214, 188));
    else drawGunArt(ui_, c + Vec2(32, 3), 0.f, profile_.weapon, 1.15f, Col(112, 100, 76));

    ui_.text(knifeRun_ ? "蛆牙短刀" : wp.name, 882, 258, 18, C_TEXT);
    ui_.text(ammoName(wp.ammo), 1212, 263, 10, C_MUTED, ALIGN_RIGHT);
    ui_.text("伤害 " + std::to_string(wp.damage) + (wp.pellets > 1 ? "×" + std::to_string(wp.pellets) : "") +
             " · 射速 " + std::to_string((int)wp.rpm) + " · 弹匣 " + std::to_string(wp.mag),
             882, 282, 10, C_MUTED);
    int reserve = profile_.ammo[(int)wp.ammo];
    ui_.text("备弹", 882, 304, 10, C_MUTED);
    ui_.text(std::to_string(reserve) + " 发", 1212, 300, 16, reserve > 0 ? C_TEXT : C_DANGER, ALIGN_RIGHT);
    ui_.bar({882, 324, 330, 4}, clamp01(reserve / 120.f), reserve > 0 ? C_ACCENT : C_DANGER,
            Col(8, 11, 8, 220), C_BORDER);

    ui_.text(std::string("头盔 ") + hd.name + " · 护甲 " + ar.name, 882, 336, 10, C_MUTED);
    ui_.text(std::string("胸挂 ") + rg.name + " · 背包 " + bp.name, 882, 352, 10, C_MUTED);
    ui_.text("容量 " + std::to_string(bp.capacity + rg.slots) + " kg", 1212, 352, 10, C_MUTED, ALIGN_RIGHT);

    ui_.line({882, 366}, {1212, 366}, C_BORDER, 1.f);
    ui_.text("弹药补给", 882, 374, 11, C_GOLD);
    for (int a = 0; a < AMMO_COUNT; ++a) {
        float y = 392.f + a * 28.f;
        Col ac = a == 0 ? C_GOLD : (a == 1 ? C_DANGER : C_ACCENT);
        ui_.text(ammoShort((AmmoId)a), 882, y + 5, 12, ac);
        ui_.text(std::to_string(profile_.ammo[a]), 1002, y + 3, 14, C_TEXT);
        std::string price = "¥" + std::to_string(ammoPrice((AmmoId)a));
        if (ui_.button({1070, y, 142, 26}, "+" + std::to_string(ammoBox((AmmoId)a)) + "  " + price,
                       profile_.coins >= ammoPrice((AmmoId)a), false, 11)) {
            buyAmmo((AmmoId)a);
        }
    }
    ui_.line({882, 508}, {1212, 508}, C_BORDER, 1.f);
    ui_.text("医疗补给", 882, 514, 11, C_CYAN);
    ui_.text("绷带", 882, 536, 12, C_MUTED);
    ui_.text("×" + std::to_string(profile_.bandages), 1002, 536, 12, C_TEXT);
    if (ui_.button({1070, 530, 142, 26}, "补 2  ¥120", profile_.coins >= 120, false, 11)) buyMeds(0);
    ui_.text("止痛针", 882, 564, 12, C_MUTED);
    ui_.text("×" + std::to_string(profile_.medkits), 1002, 564, 12, C_TEXT);
    if (ui_.button({1070, 558, 142, 26}, "补 1  ¥420", profile_.coins >= 420, false, 11)) buyMeds(1);

    std::string runLabel = knifeRun_ ? "跑刀模式：开 · 无枪/甲/包/药" : "跑刀模式：关 · 正常装备";
    if (ui_.chip({882, 592, 330, 24}, runLabel, knifeRun_, true, 10)) {
        knifeRun_ = !knifeRun_;
        audio_.play(SFX_UI_CLICK, .55f, 1.05f);
    }
    bool can = mapUnlocked(deployMap_) && (knifeRun_ || (profile_.weapon != WPN_NONE && reserve > 0)) && gearOk;
    if (ui_.button({882, 622, 330, 46}, "开始潜入", can, true, 20)) {
        beginRaid();
    }
    if (!can) {
        std::string why;
        if (!mapUnlocked(deployMap_)) why = "累计撤离 " + std::to_string(md.unlockExtracts) + " 次后解锁";
        else if (!gearOk) {
            why = knifeRun_ ? "跑刀有效战备 0，无法进入该区域"
                            : "战备不足，还差 " + formatMoney(std::max(0, md.gearReq - effectiveGear));
        }
        else if (!knifeRun_ && profile_.weapon == WPN_NONE) why = "先在黑市买一把武器";
        else if (!knifeRun_ && reserve <= 0) why = "至少携带一个弹匣的备弹";
        else why = "无法进入该区域";
        ui_.text(why, 1047, 676, 10, C_DANGER, ALIGN_CENTER);
    } else {
        ui_.text(knifeRun_ ? "跑刀进入：只带蛆牙短刀" : "进入后自动装填弹匣", 1047, 676, 10,
                 knifeRun_ ? C_GOLD : C_MUTED, ALIGN_CENTER);
    }
    ui_.text("成功：战利品入仓并结算经验", 882, 690, 9, C_MUTED);
    ui_.text(knifeRun_ ? "失败：家中装备不受影响" : "失败：装备留在封锁区", 882, 704, 9, C_MUTED);
    ui_.text("放弃：保装备，丢战利品", 882, 718, 9, C_MUTED);
    ui_.text("点击右上「更换配装」调整", 882, 736, 9, Col(92, 100, 82));
}

void Game::drawLoadout() {
    ui_.fillF(0, 0, VIEW_W, VIEW_H, Col(3, 6, 4, 242));
    Rect p{48, 80, 1184, 672};
    ui_.panel(p, Col(11, 17, 10, 252), C_ACCENT2, 12);
    ui_.fillF(p.x, p.y, 4, p.h, C_ACCENT);
    drawTopBar(true, "配装终端", "点击已拥有的装备立即更换 · 右侧实时预览 · 返回时自动保存",
               Screen::DEPLOY);

    ui_.text("装备槽位", 72, 96, 22, C_TEXT);
    ui_.text("战备 " + formatMoney(profile_.gearValue()), 1192, 92, 16, C_GOLD, ALIGN_RIGHT);

    const char* tabs[5] = {"主武器", "头盔", "护甲", "胸挂", "背包"};
    for (int i = 0; i < 5; ++i) {
        bool sel = loadoutTab_ == i;
        Rect t{72.f + i * 118.f, 128.f, 110.f, 30.f};
        bool hov = ui_.hovered(t);
        ui_.chamfer(t, 4, sel ? Col(34, 50, 24, 245) : (hov ? Col(24, 33, 18, 230) : Col(13, 19, 11, 220)));
        ui_.chamferOutline(t, 4, sel ? C_ACCENT : (hov ? C_ACCENT2 : C_BORDER), sel ? 1.8f : 1.f);
        ui_.text(tabs[i], t.x + t.w * .5f, t.y + 8, 12, sel ? C_TEXT : C_MUTED, ALIGN_CENTER);
        if (input_.released && t.contains(input_.pressPos) && !sel) {
            loadoutTab_ = i;
            audio_.play(SFX_UI_CLICK, .45f, 1.12f);
        }
    }

    auto card = [&](float x, float y, const std::string& name, const std::string& sub,
                    Col accent, bool owned, bool equipped, const std::string& price) {
        Rect r{x, y, 580, 48};
        bool hov = ui_.hovered(r);
        ui_.chamfer(r, 4, equipped ? Col(31, 48, 24, 248) : (owned ? Col(17, 26, 16, 242) : Col(10, 14, 9, 224)));
        ui_.chamferOutline(r, 4, equipped ? C_ACCENT : (hov && owned ? C_ACCENT2 : (owned ? C_BORDER : Col(32, 38, 29))),
                           equipped ? 1.8f : 1.f);
        ui_.fillF(r.x, r.y + 5, 3, r.h - 10, owned ? withAlpha(accent, 220) : Col(48, 54, 42));
        ui_.text(name, r.x + 12, r.y + 5, 14, owned ? C_TEXT : C_MUTED);
        ui_.text(sub, r.x + 12, r.y + 26, 10, owned ? C_MUTED : Col(80, 86, 70));
        if (equipped) {
            ui_.text("已装备", r.right() - 12, r.y + 6, 11, C_ACCENT, ALIGN_RIGHT);
            ui_.text("点击更换", r.right() - 12, r.y + 27, 9, C_ACCENT.withA(150), ALIGN_RIGHT);
        } else if (owned) {
            ui_.text("已拥有", r.right() - 12, r.y + 6, 11, C_CYAN, ALIGN_RIGHT);
            ui_.text("点击装备", r.right() - 12, r.y + 27, 9, C_CYAN.withA(150), ALIGN_RIGHT);
        } else {
            ui_.text(price, r.right() - 12, r.y + 6, 12, C_GOLD, ALIGN_RIGHT);
            ui_.text("未拥有 · 黑市购买", r.right() - 12, r.y + 27, 9, C_MUTED, ALIGN_RIGHT);
        }
        return r;
    };

    int row = 0;
    if (loadoutTab_ == 0) {
        for (int i = 1; i < WPN_COUNT; ++i, ++row) {
            const WeaponDef& w = WEAPONS[i];
            bool owned = profile_.ownsWeapon((WeaponId)i);
            bool eq = profile_.weapon == (WeaponId)i;
            std::string sub = "伤害 " + std::to_string(w.damage) +
                              (w.pellets > 1 ? "×" + std::to_string(w.pellets) : std::string()) +
                              " · 射速 " + std::to_string((int)w.rpm) + " · 弹匣 " + std::to_string(w.mag) +
                              " · " + ammoShort(w.ammo);
            Rect r = card(72.f, 174.f + row * 54.f, w.name, sub, w.accent, owned, eq, "¥" + formatMoney(w.price));
            if (input_.released && r.contains(input_.pressPos)) {
                if (!owned) { confirmBuy_ = true; confirmBuyId_ = i; confirmBuyKind_ = 0; }
                else if (!eq) {
                    profile_.weapon = (WeaponId)i;
                    saveGame(true);
                    notify(std::string("已装备 ") + w.name, C_ACCENT);
                    audio_.play(SFX_UI_CLICK, .55f, 1.08f);
                }
            }
        }
    } else if (loadoutTab_ >= 1 && loadoutTab_ <= 3) {
        ArmorSlot sl = loadoutTab_ == 1 ? ASL_HELMET : (loadoutTab_ == 2 ? ASL_BODY : ASL_RIG);
        for (int i = 1; i < ARM_COUNT; ++i) {
            if (armorSlot((ArmorId)i) != sl) continue;
            const ArmorDef& a = ARMORS[i];
            bool owned = profile_.ownsArmor((ArmorId)i);
            bool eq = profile_.armorSlots[sl] == (ArmorId)i;
            std::string sub = "护甲 " + std::to_string(a.armor) +
                              " · 减伤 " + std::to_string((int)std::lround(a.reduction * 100)) + "%" +
                              " · 重量 " + formatMoney((int)std::lround(a.weight * 1000)) + "g";
            if (a.slots > 0) sub += " · 容量 +" + std::to_string(a.slots) + "kg";
            Rect r = card(72.f, 174.f + row++ * 54.f, a.name, sub, a.accent, owned, eq, "¥" + formatMoney(a.price));
            if (input_.released && r.contains(input_.pressPos)) {
                if (!owned) { confirmBuy_ = true; confirmBuyId_ = i; confirmBuyKind_ = 1; }
                else if (!eq) {
                    profile_.equip((ArmorId)i);
                    saveGame(true);
                    notify(std::string("已装备 ") + a.name, C_ACCENT);
                    audio_.play(SFX_UI_CLICK, .55f, 1.08f);
                }
            }
        }
    } else {
        for (int i = 0; i < 4; ++i, ++row) {
            const BackpackDef& b = BACKPACKS[i];
            bool owned = profile_.ownsBackpack(i);
            bool eq = profile_.backpack == i;
            Rect r = card(72.f, 174.f + row * 54.f, b.name,
                          "容量 " + std::to_string(b.capacity) + " kg",
                          b.accent, owned, eq, "¥" + formatMoney(b.price));
            if (input_.released && r.contains(input_.pressPos)) {
                if (!owned) { confirmBuy_ = true; confirmBuyId_ = i; confirmBuyKind_ = 2; }
                else if (!eq) {
                    profile_.backpack = i;
                    saveGame(true);
                    notify(std::string("已装备 ") + b.name, C_ACCENT);
                    audio_.play(SFX_UI_CLICK, .55f, 1.08f);
                }
            }
        }
    }

    // ---- large animated mannequin --------------------------------------
    Rect pv{680, 112, 520, 548};
    ui_.panel(pv, Col(14, 21, 13, 244), C_BORDER, 10);
    ui_.fillF(pv.x, pv.y, 3, pv.h, C_ACCENT);
    ui_.text("当前配装", pv.x + 16, pv.y + 10, 12, C_ACCENT);
    ui_.text("实时预览", pv.right() - 16, pv.y + 12, 10, C_MUTED, ALIGN_RIGHT);

    float bob = std::sin(time_ * 2.2f) * 3.f;
    Vec2 base{930.f, 330.f + bob};
    const ArmorDef& hd = ARMORS[profile_.armorSlots[ASL_HELMET]];
    const ArmorDef& bd = ARMORS[profile_.armorSlots[ASL_BODY]];
    const ArmorDef& rd = ARMORS[profile_.armorSlots[ASL_RIG]];
    const BackpackDef& bpd = BACKPACKS[std::clamp(profile_.backpack, 0, 3)];
    const WeaponDef& wp = WEAPONS[profile_.weapon];
    float phase = time_ * 2.4f;

    ui_.ellipse(base + Vec2(0, 52), 150, 26, Col(0, 0, 0, 90), 20);
    ui_.ring(base + Vec2(0, 8), 112, withAlpha(C_ACCENT, 22), 1.2f, 28);

    // Backpack silhouette behind the body.
    Vec2 bpos = base - Vec2(64, 4);
    float bs = 13.f + profile_.backpack * 2.2f;
    ui_.circle(bpos + Vec2(0, 3), bs + 3, Col(0, 0, 0, 95), 18);
    ui_.circle(bpos, bs, withAlpha(bpd.accent, 230), 18);
    ui_.circle(bpos + Vec2(0, -3), bs * .62f, withAlpha(bpd.accent, 255), 14);
    ui_.line(bpos + Vec2(-bs, -6), bpos + Vec2(bs, -6), withAlpha(C_INK, 120), 1.5f);

    drawMaggotArt(ui_, base, 0.f, 3.0f, Col(190, 216, 98), Col(76, 99, 39), phase, false, false);

    // Body plate straps.
    if (bd.armor > 0) {
        ui_.line(base + Vec2(-34, -38), base + Vec2(38, -32), withAlpha(bd.accent, 225), 7.f);
        ui_.line(base + Vec2(-34, 30), base + Vec2(38, 24), withAlpha(bd.accent, 225), 7.f);
        ui_.line(base + Vec2(2, -34), base + Vec2(8, 28), withAlpha(bd.accent, 150), 4.f);
    }
    // Chest rig pouches.
    if (rd.slots > 0 || rd.armor > 0) {
        for (int k = -1; k <= 1; ++k) {
            ui_.chamfer({base.x + k * 22.f - 7.f, base.y + 4.f, 14, 14}, 2, withAlpha(rd.accent, 235));
            ui_.fillF(base.x + k * 22.f - 4.f, base.y + 7.f, 8, 2, withAlpha(C_INK, 130));
        }
    }
    // Helmet shell over the head.
    Vec2 head = base + Vec2(54, 0);
    if (hd.armor > 0) {
        ui_.ellipse(head + Vec2(0, -20), 32, 16, withAlpha(hd.accent, 235), 20);
        ui_.ellipse(head + Vec2(0, -22), 25, 10, withAlpha(C_INK, 95), 16);
        ui_.line(head + Vec2(-29, -6), head + Vec2(29, -6), withAlpha(hd.accent, 255), 4.f);
        ui_.line(head + Vec2(-27, -6), head + Vec2(-22, -20), withAlpha(hd.accent, 210), 2.5f);
        ui_.line(head + Vec2(27, -6), head + Vec2(22, -20), withAlpha(hd.accent, 210), 2.5f);
    }
    // Weapon / knife in front.
    if (knifeRun_) drawKnifeArt(ui_, base + Vec2(68, 10), 0.f, 2.1f, Col(200, 214, 188));
    else drawGunArt(ui_, base + Vec2(68, 10), 0.f, profile_.weapon, 2.4f, Col(110, 100, 78));

    // Live loadout summary.
    int totalArmor = hd.armor + bd.armor + rd.armor;
    float reduction = std::clamp(hd.reduction + bd.reduction + rd.reduction, 0.f, .88f);
    int capacity = bpd.capacity + rd.slots;
    ui_.text(knifeRun_ ? "蛆牙短刀" : wp.name, pv.x + 16, 466, 20, C_TEXT);
    ui_.text(std::string("头盔  ") + hd.name, pv.x + 16, 494, 11, C_MUTED);
    ui_.text(std::string("护甲  ") + bd.name, pv.x + 16, 514, 11, C_MUTED);
    ui_.text(std::string("胸挂  ") + rd.name, pv.x + 16, 534, 11, C_MUTED);
    ui_.text(std::string("背包  ") + bpd.name, pv.x + 16, 554, 11, C_MUTED);
    ui_.text("护甲 " + std::to_string(totalArmor) + " · 减伤 " + std::to_string((int)std::lround(reduction * 100)) +
             "% · 容量 " + std::to_string(capacity) + " kg", pv.right() - 16, 494, 11, C_GOLD, ALIGN_RIGHT);
    ui_.text("战备 " + formatMoney(profile_.gearValue()), pv.right() - 16, 514, 11, C_GOLD, ALIGN_RIGHT);
    ui_.text("备弹 9mm " + std::to_string(profile_.ammo[0]) + " · 12G " + std::to_string(profile_.ammo[1]),
             pv.x + 16, 586, 10, C_MUTED);
    ui_.text("5.56 " + std::to_string(profile_.ammo[2]) + " · 7.62 " + std::to_string(profile_.ammo[3]),
             pv.x + 16, 604, 10, C_MUTED);
    ui_.text("点击左侧已拥有的装备即可穿戴", pv.x + 16, 630, 10, C_ACCENT.withA(180));

    if (ui_.chip({260, 700, 220, 38}, knifeRun_ ? "跑刀模式：开 · 无装备" : "跑刀模式：关 · 正常装备",
                 knifeRun_, true, 12)) {
        knifeRun_ = !knifeRun_;
        saveGame(true);
        notify(knifeRun_ ? "跑刀模式：只带蛆牙短刀出门" : "已关闭跑刀模式，恢复携带装备", C_GOLD);
    }

    if (ui_.button({72, 700, 168, 38}, "返回", true, false, 14)) {
        loadoutConfigured_ = true;
        setScreen(Screen::DEPLOY);
        saveGame(true);
        return;
    }
    if (ui_.button({1000, 700, 200, 38}, "完成并保存", true, true, 14)) {
        loadoutConfigured_ = true;
        setScreen(Screen::DEPLOY);
        saveGame(true);
        notify("配装已保存", C_ACCENT);
        return;
    }

    // ---- unowned-equipment confirm + auto-buy dialog -------------------
    if (confirmBuy_) {
        ui_.fill(Rect{0, 0, VIEW_W, VIEW_H}, Col(0, 0, 0, 130));
        Rect d{430, 270, 420, 220};
        ui_.panel(d, Col(15, 21, 14, 248), C_BORDER, 12);
        ui_.fillF(d.x, d.y, 4, d.h, C_GOLD);
        ui_.text("黑市购买确认", d.x + 20, d.y + 18, 16, C_TEXT);
        std::string name, cost;
        const char* kindName = confirmBuyKind_ == 0 ? "武器" : (confirmBuyKind_ == 1 ? "护甲" : "背包");
        if (confirmBuyKind_ == 0) { name = WEAPONS[confirmBuyId_].name; cost = formatMoney(WEAPONS[confirmBuyId_].price); }
        else if (confirmBuyKind_ == 1) { name = ARMORS[confirmBuyId_].name; cost = formatMoney(ARMORS[confirmBuyId_].price); }
        else { name = BACKPACKS[confirmBuyId_].name; cost = formatMoney(BACKPACKS[confirmBuyId_].price); }
        ui_.wrapped(std::string("这件") + kindName + "「" + name + "」尚未拥有。",
                    d.x + 20, d.y + 58, 13, C_MUTED, d.w - 40, 2);
        ui_.text("是否以 ¥" + cost + " 从黑市购买并装备？", d.x + 20, d.y + 96, 14, C_GOLD);
        bool affordable = confirmBuyKind_ == 0 ? profile_.coins >= WEAPONS[confirmBuyId_].price
                       : (confirmBuyKind_ == 1 ? profile_.coins >= ARMORS[confirmBuyId_].price
                                               : profile_.coins >= BACKPACKS[confirmBuyId_].price);
        if (!affordable) ui_.text("金币不足", d.x + 20, d.y + 126, 12, C_DANGER);
        if (ui_.button({d.x + 20, d.y + 160, 180, 40}, affordable ? "确认购买" : "金币不足",
                       affordable, false, 14)) {
            if (confirmBuyKind_ == 0) buyWeapon((WeaponId)confirmBuyId_);
            else if (confirmBuyKind_ == 1) buyArmor((ArmorId)confirmBuyId_);
            else buyBackpack(confirmBuyId_);
            confirmBuy_ = false; confirmBuyId_ = -1; confirmBuyKind_ = 0;
        }
        if (ui_.button({d.x + d.w - 200, d.y + 160, 180, 40}, "取消", true, false, 14)) {
            confirmBuy_ = false; confirmBuyId_ = -1; confirmBuyKind_ = 0;
        }
        // ESC / 返回 also dismisses.
        if (input_.keyHit(SDL_SCANCODE_ESCAPE) || input_.keyHit(SDL_SCANCODE_BACKSPACE)) {
            confirmBuy_ = false; confirmBuyId_ = -1; confirmBuyKind_ = 0;
        }
        return;
    }
}

void Game::drawStash() {
    drawBackdrop(time_, C_CYAN);
    drawTopBar(true, "蛆巢仓库", "销赃 · 估价 · 清点你的收藏");

    Rect left{48, 96, 720, 682};
    ui_.panel(left, Col(12, 18, 11, 228), C_BORDER, 12);
    ui_.fillF(left.x, left.y, 4, left.h, C_CYAN);
    ui_.text("仓库", 72, 112, 26, C_TEXT);
    ui_.text("库存 " + std::to_string(profile_.stashCount()) + " 件", 760, 122, 12, C_MUTED, ALIGN_RIGHT);
    ui_.text("估值 " + formatMoney(profile_.stashValue()), 72, 148, 12, C_GOLD);
    ui_.text("重量 " + kgText(profile_.stashWeight()), 748, 148, 12, C_MUTED, ALIGN_RIGHT);
    ui_.line({72, 174}, {744, 174}, C_BORDER, 1.f);

    // Current loadout is part of the stash view: gear unlocks plus carried supplies.
    ui_.text("当前配装", 72, 184, 10, C_CYAN);
    {
        Rect wc{68, 202, 160, 62}, ac{236, 202, 160, 62}, bc{404, 202, 160, 62}, sc{572, 202, 160, 62};
        ui_.chamfer(wc, 4, Col(16, 25, 15, 232)); ui_.chamferOutline(wc, 4, Col(44, 58, 38), 1.f);
        ui_.chamfer(ac, 4, Col(16, 25, 15, 232)); ui_.chamferOutline(ac, 4, Col(44, 58, 38), 1.f);
        ui_.chamfer(bc, 4, Col(16, 25, 15, 232)); ui_.chamferOutline(bc, 4, Col(44, 58, 38), 1.f);
        ui_.chamfer(sc, 4, Col(16, 25, 15, 232)); ui_.chamferOutline(sc, 4, Col(44, 58, 38), 1.f);
        const WeaponDef& wp = WEAPONS[profile_.weapon];
        const ArmorDef& ar = ARMORS[profile_.armor];
        const BackpackDef& bp = BACKPACKS[std::clamp(profile_.backpack, 0, 3)];
        ui_.text(wp.name, wc.x + 8, wc.y + 7, 12, C_TEXT);
        ui_.text("伤害 " + std::to_string(wp.damage) + " · 弹匣 " + std::to_string(wp.mag), wc.x + 8, wc.y + 28, 9, C_MUTED);
        ui_.text("备弹 " + std::to_string(profile_.ammo[(int)wp.ammo]), wc.x + 8, wc.y + 44, 9, C_GOLD);
        ui_.text(ar.name, ac.x + 8, ac.y + 7, 12, C_TEXT);
        ui_.text("护甲 " + std::to_string(ar.armor) + " · 减伤 " +
                 std::to_string((int)std::lround(ar.reduction * 100)) + "%", ac.x + 8, ac.y + 28, 9, C_MUTED);
        ui_.text("重量 " + kgText((int)std::lround(ar.weight * 1000)), ac.x + 8, ac.y + 44, 9, C_MUTED);
        ui_.text(bp.name, bc.x + 8, bc.y + 7, 12, C_TEXT);
        ui_.text("容量 " + std::to_string(bp.capacity) + " kg", bc.x + 8, bc.y + 28, 9, C_MUTED);
        ui_.text("背包已装备", bc.x + 8, bc.y + 44, 9, C_CYAN);
        ui_.text("补给", sc.x + 8, sc.y + 7, 12, C_TEXT);
        ui_.text("弹 " + std::to_string(profile_.ammo[0]) + "/" + std::to_string(profile_.ammo[1]) +
                 "/" + std::to_string(profile_.ammo[2]) + "/" + std::to_string(profile_.ammo[3]), sc.x + 8, sc.y + 28, 9, C_GOLD);
        ui_.text("绷带 " + std::to_string(profile_.bandages) + " · 止痛针 " + std::to_string(profile_.medkits),
                 sc.x + 8, sc.y + 44, 9, C_MUTED);
    }

    const int cols = 6, visibleRows = 4;
    int rows = (int)profile_.stash.size() / cols + ((int)profile_.stash.size() % cols ? 1 : 0);
    int maxScroll = std::max(0, rows - visibleRows);
    stashScroll_ = std::clamp(stashScroll_, 0, maxScroll);
    if (profile_.stash.empty()) {
        ui_.text("仓库里只有空气和霉味。", 408, 360, 18, C_MUTED, ALIGN_CENTER);
        ui_.text("带点东西回来吧。", 408, 390, 13, Col(102, 114, 92), ALIGN_CENTER);
    }
    for (int vis = 0; vis < visibleRows * cols; ++vis) {
        int idx = stashScroll_ * cols + vis;
        if (idx >= (int)profile_.stash.size()) break;
        int row = vis / cols, col = vis % cols;
        Rect cell{68.f + col * 112.f, 288.f + row * 104.f, 104.f, 96.f};
        const ItemStack& st = profile_.stash[(size_t)idx];
        if (st.id < 0 || st.id >= IT_COUNT) continue;
        const ItemDef& it = ITEMS[st.id];
        bool sel = stashSel_ == idx;
        bool hov = ui_.hovered(cell);
        ui_.chamfer(cell, 5, sel ? Col(32, 45, 28, 245) : (hov ? Col(23, 33, 21, 238) : Col(16, 24, 15, 230)));
        ui_.chamferOutline(cell, 5, sel ? C_ACCENT : (hov ? C_ACCENT2 : C_BORDER), sel ? 1.6f : 1.f);
        ui_.fillF(cell.x, cell.y + 5, 3, cell.h - 10, withAlpha(rarityColor(it.rarity), 220));
        ui_.text(it.name, cell.x + 11, cell.y + 12, 13, C_TEXT);
        ui_.text("¥" + std::to_string(it.value), cell.x + 11, cell.y + 62, 12, C_GOLD);
        ui_.text("×" + std::to_string(st.count), cell.right() - 10, cell.y + 12, 12, C_MUTED, ALIGN_RIGHT);
        ui_.text(kindName(it.kind), cell.x + 11, cell.y + 40, 10, withAlpha(it.color, 220));
        if (hov && input_.released && cell.contains(input_.pressPos)) {
            stashSel_ = idx;
            audio_.play(SFX_UI_CLICK, .5f, 1.15f);
        }
    }
    ui_.text("滚轮翻页", 72, 752, 10, C_MUTED);
    ui_.text(std::to_string(stashScroll_ + 1) + " / " + std::to_string(maxScroll + 1),
             744, 752, 10, C_MUTED, ALIGN_RIGHT);

    Rect right{788, 96, 444, 682};
    ui_.panel(right, Col(12, 18, 11, 232), C_BORDER, 12);
    ui_.fillF(right.x, right.y, 4, right.h, C_CYAN);
    ui_.text("物品详情", 812, 112, 20, C_TEXT);
    ui_.text("黑市会按标价收购", 1208, 120, 10, C_MUTED, ALIGN_RIGHT);
    ui_.line({812, 146}, {1208, 146}, C_BORDER, 1.f);

    if (stashSel_ >= 0 && stashSel_ < (int)profile_.stash.size()) {
        const ItemStack& st = profile_.stash[(size_t)stashSel_];
        const ItemDef& it = ITEMS[st.id];
        Col rc = rarityColor(it.rarity);
        ui_.fillF(812, 168, 72, 72, withAlpha(it.color, 36));
        ui_.chamferOutline({812, 168, 72, 72}, 6, rc, 1.5f);
        ui_.diamond({848, 204}, 18, withAlpha(it.color, 220));
        ui_.text(it.name, 902, 168, 25, C_TEXT);
        ui_.text(std::string(rarityName(it.rarity)) + " · " + kindName(it.kind), 902, 204, 12, rc);
        ui_.text("数量 ×" + std::to_string(st.count), 902, 224, 12, C_MUTED);
        ui_.wrapped(it.desc, 812, 260, 14, C_MUTED, 396, 3);

        ui_.line({812, 326}, {1208, 326}, C_BORDER, 1.f);
        ui_.text("单价", 812, 344, 11, C_MUTED);
        ui_.text("¥" + std::to_string(it.value), 1208, 340, 17, C_GOLD, ALIGN_RIGHT);
        ui_.text("重量", 812, 372, 11, C_MUTED);
        ui_.text(std::to_string((int)std::lround(it.weight * 1000)) + " g", 1208, 368, 15, C_TEXT, ALIGN_RIGHT);
        ui_.text("这一组可卖", 812, 400, 11, C_MUTED);
        ui_.text("¥" + std::to_string(sellPrice(st.id, st.count)), 1208, 396, 19, C_GOLD, ALIGN_RIGHT);
        ui_.line({812, 430}, {1208, 430}, C_BORDER, 1.f);

        if (ui_.button({812, 446, 190, 40}, "卖出 1 个", st.count > 0, false, 15)) {
            int gained = profile_.sellStack(stashSel_, 1);
            audio_.play(SFX_COIN, .8f, 1.12f);
            notify("卖出 " + std::string(it.name) + "  +¥" + std::to_string(gained), C_GOLD);
            if (stashSel_ >= (int)profile_.stash.size()) stashSel_ = -1;
            saveGame(true);
        }
        if (ui_.button({1018, 446, 190, 40}, "整组卖出", st.count > 0, true, 15)) {
            int gained = profile_.sellStack(stashSel_, -1);
            audio_.play(SFX_COIN, .9f, 1.0f);
            notify("整组卖出  +¥" + std::to_string(gained), C_GOLD);
            stashSel_ = -1;
            saveGame(true);
        }
        ui_.text("卖出后金币立即入账。稀有物品建议留着做委托。", 812, 500, 10, C_MUTED);
    } else {
        ui_.text("选择一个物品", 1010, 300, 18, C_MUTED, ALIGN_CENTER);
        ui_.text("仓库里的每一件垃圾", 1010, 330, 12, Col(102, 114, 92), ALIGN_CENTER);
        ui_.text("都曾属于某个没爬出来的蛆。", 1010, 350, 12, Col(102, 114, 92), ALIGN_CENTER);
        ui_.diamond({1010, 400}, 24, withAlpha(C_CYAN, 70));
    }

    ui_.line({812, 540}, {1208, 540}, C_BORDER, 1.f);
    ui_.text("库存总值", 812, 558, 11, C_MUTED);
    ui_.text(formatMoney(profile_.stashValue()), 1208, 552, 22, C_GOLD, ALIGN_RIGHT);
    if (ui_.button({812, 586, 396, 40}, "卖出所有垃圾（稀有度 0）", !profile_.stash.empty(), false, 14)) {
        int before = profile_.coins;
        int gained = profile_.sellJunk();
        if (gained > 0) {
            audio_.play(SFX_COIN, .8f, .95f);
            notify("清理垃圾  +¥" + std::to_string(profile_.coins - before), C_GOLD);
            stashSel_ = -1;
            saveGame(true);
        } else {
            notify("没有可清理的垃圾", C_MUTED);
        }
    }
    if (ui_.button({812, 634, 396, 40}, "全部卖出", !profile_.stash.empty(), false, 14)) {
        int gained = profile_.sellAll();
        audio_.play(SFX_COIN, .9f, 1.05f);
        notify("清空仓库  +¥" + std::to_string(gained), C_GOLD);
        stashSel_ = -1;
        saveGame(true);
    }
    ui_.text("金币 " + formatMoney(profile_.coins) + "  ·  卖出后可在黑市升级装备", 812, 692, 11, C_MUTED);
    ui_.text("死亡会重置为初始配装，仓库不受影响。", 812, 714, 11, C_MUTED);
    ui_.text("仓库重量不计入负重，只影响你的强迫症。", 812, 736, 10, Col(94, 106, 86));
}

void Game::drawMissions() {
    drawBackdrop(time_, C_GOLD);
    drawTopBar(true, "任务委托", "蛆巢长老的悬赏 · 完成即可领取");
    ui_.text("完成委托会累计进度，奖励只需领取一次。", 48, 84, 12, C_MUTED);

    for (int i = 0; i < 5; ++i) {
        const MissionDef& m = MISSIONS[i];
        Rect r{48.f, 104.f + i * 110.f, 1184.f, 100.f};
        bool claimed = profile_.missionClaimed[i];
        int prog = profile_.missionProgress(i);
        bool done = prog >= m.target;
        bool claimable = done && !claimed;
        Col acc = claimable ? C_GOLD : (claimed ? Col(82, 92, 70) : (done ? C_ACCENT : C_BORDER));
        ui_.panel(r, claimed ? Col(10, 14, 9, 210) : Col(13, 19, 12, 232), acc, 8);
        ui_.fillF(r.x, r.y, 4, r.h, withAlpha(acc, claimed ? 90 : 210));
        ui_.text("0" + std::to_string(i + 1), r.x + 16, r.y + 12, 11, C_MUTED);
        ui_.text(m.name, r.x + 62, r.y + 12, 21, claimed ? C_MUTED : C_TEXT);
        ui_.text(m.desc, r.x + 62, r.y + 42, 11, C_MUTED);
        float k = clamp01((float)prog / (float)m.target);
        ui_.bar({r.x + 62, r.y + 68, 560, 7}, k, claimed ? Col(72, 80, 60) : (done ? C_GOLD : C_ACCENT),
                Col(7, 9, 7, 220), C_BORDER);
        ui_.text(std::to_string(std::min(prog, m.target)) + " / " + std::to_string(m.target),
                 r.x + 62, r.y + 80, 10, claimed ? C_MUTED : C_TEXT);

        ui_.line({r.x + 650, r.y + 14}, {r.x + 650, r.y + 86}, C_BORDER, 1.f);
        ui_.text("奖励", r.x + 670, r.y + 14, 11, C_MUTED);
        ui_.text("¥" + formatMoney(m.rewardCoins), r.x + 670, r.y + 32, 17, C_GOLD);
        std::string extra;
        if (m.weapon != WPN_NONE) extra += std::string(WEAPONS[m.weapon].name) + " ×" + std::to_string(m.weaponCount);
        if (m.armor != ARM_NONE) {
            if (!extra.empty()) extra += "  ·  ";
            extra += std::string(ARMORS[m.armor].name) + " ×" + std::to_string(m.armorCount);
        }
        if (!extra.empty()) ui_.text(extra, r.x + 670, r.y + 58, 10, C_ACCENT);

        std::string label = claimed ? "已领取" : (claimable ? "领取奖励" : "进行中");
        if (ui_.button({r.right() - 186, r.y + 26, 162, 48}, label, claimable, claimable, 17)) {
            if (profile_.claimMission(i)) {
                audio_.play(SFX_MISSION, .9f, 1.0f);
                notify("委托完成：" + std::string(m.name), C_GOLD);
                saveGame(true);
            }
        }
        if (claimable) {
            ui_.text("可领取", r.right() - 105, r.y + 80, 10, C_GOLD, ALIGN_CENTER);
        }
    }

    int claimable = 0;
    for (int i = 0; i < 5; ++i) {
        if (!profile_.missionClaimed[i] && profile_.missionProgress(i) >= MISSIONS[i].target) claimable++;
    }
    if (claimable > 0) {
        ui_.text("有 " + std::to_string(claimable) + " 项奖励等待领取", 640, 674, 12, C_GOLD, ALIGN_CENTER);
    } else {
        ui_.text("所有能领的都已经领了。剩下的，用命去换。", 640, 674, 12, C_MUTED, ALIGN_CENTER);
    }
    ui_.text("TIP：击杀、撤离与带出价值都会永久累计，死亡不会清零。", 640, 704, 11, C_MUTED, ALIGN_CENTER);
}

void Game::drawShop() {
    drawBackdrop(time_, C_GOLD);
    drawTopBar(true, "黑市交易", "老蛆的摊位 · 概不赊账");
    const char* tabs[4] = {"武器", "护甲", "背包", "补给"};
    for (int i = 0; i < 4; ++i) {
        if (ui_.chip({48.f + i * 154.f, 90.f, 142.f, 34.f}, tabs[i], shopTab_ == i, true, 14)) {
            shopTab_ = i;
        }
    }
    ui_.text("“钱货两清。出了这个门，别说你认识我。”", 1220, 100, 11, C_MUTED, ALIGN_RIGHT);

    if (shopTab_ == 0) {
        for (int i = 1; i < WPN_COUNT; ++i) {
            const WeaponDef& w = WEAPONS[i];
            int col = (i - 1) % 2, row = (i - 1) / 2;
            Rect r{48.f + col * 388.f, 142.f + row * 164.f, 376.f, 150.f};
            bool equipped = profile_.weapon == (WeaponId)i;
            bool owned = profile_.ownsWeapon((WeaponId)i);
            Col acc = w.accent;
            ui_.panel(r, Col(13, 19, 12, 232), equipped ? C_ACCENT2 : (owned ? C_CYAN : C_BORDER), 8);
            ui_.fillF(r.x, r.y, 4, r.h, acc);
            ui_.text(w.name, r.x + 18, r.y + 13, 20, C_TEXT);
            if (equipped) ui_.text("已装备", r.right() - 18, r.y + 18, 14, C_ACCENT, ALIGN_RIGHT);
            else if (owned) ui_.text("已拥有", r.right() - 18, r.y + 18, 14, C_CYAN, ALIGN_RIGHT);
            else ui_.text("¥" + formatMoney(w.price), r.right() - 18, r.y + 18, 18, C_GOLD, ALIGN_RIGHT);
            ui_.text(w.shortName, r.x + 18, r.y + 42, 10, C_MUTED);
            ui_.wrapped(w.desc, r.x + 18, r.y + 58, 9, C_MUTED, 336, 2);
            ui_.text("伤害 " + std::to_string(w.damage) + (w.pellets > 1 ? "×" + std::to_string(w.pellets) : ""),
                     r.x + 18, r.y + 121, 10, C_TEXT);
            ui_.text("射速 " + std::to_string((int)w.rpm), r.x + 94, r.y + 121, 10, C_TEXT);
            ui_.text("弹匣 " + std::to_string(w.mag), r.x + 172, r.y + 121, 10, C_TEXT);
            if (!equipped) {
                const char* label = owned ? "装备" : "购买";
                if (ui_.button({r.right() - 136, r.y + 92, 118, 40}, label,
                               owned || profile_.coins >= w.price, true, 14)) {
                    buyWeapon((WeaponId)i);
                }
            }
        }
    } else if (shopTab_ == 1) {
        for (int i = 1; i < ARM_COUNT; ++i) {
            const ArmorDef& a = ARMORS[i];
            int col = (i - 1) % 2, row = (i - 1) / 2;
            Rect r{48.f + col * 388.f, 142.f + row * 164.f, 376.f, 150.f};
            bool equipped = profile_.armorSlots[armorSlot((ArmorId)i)] == (ArmorId)i;
            bool owned = profile_.ownsArmor((ArmorId)i);
            ui_.panel(r, Col(13, 19, 12, 232), equipped ? C_ACCENT2 : (owned ? C_CYAN : C_BORDER), 8);
            ui_.fillF(r.x, r.y, 4, r.h, a.accent);
            ui_.text(a.name, r.x + 18, r.y + 13, 20, C_TEXT);
            if (equipped) ui_.text("已装备", r.right() - 18, r.y + 18, 14, C_ACCENT, ALIGN_RIGHT);
            else if (owned) ui_.text("已拥有", r.right() - 18, r.y + 18, 14, C_CYAN, ALIGN_RIGHT);
            else ui_.text("¥" + formatMoney(a.price), r.right() - 18, r.y + 18, 18, C_GOLD, ALIGN_RIGHT);
            ui_.wrapped(a.desc, r.x + 18, r.y + 46, 10, C_MUTED, 330, 2);
            ui_.text("护甲 " + std::to_string(a.armor), r.x + 18, r.y + 121, 11, C_CYAN);
            ui_.text("减伤 " + std::to_string((int)std::lround(a.reduction * 100)) + "%", r.x + 94, r.y + 121, 11, C_CYAN);
            ui_.text(kgText((int)std::lround(a.weight * 1000)), r.x + 174, r.y + 121, 10, C_MUTED);
            if (!equipped) {
                const char* label = owned ? "装备" : "购买";
                if (ui_.button({r.right() - 136, r.y + 92, 118, 40}, label,
                               owned || profile_.coins >= a.price, true, 14)) {
                    buyArmor((ArmorId)i);
                }
            }
        }
    } else if (shopTab_ == 2) {
        for (int i = 1; i < 4; ++i) {
            const BackpackDef& b = BACKPACKS[i];
            int col = (i - 1) % 2, row = (i - 1) / 2;
            Rect r{48.f + col * 388.f, 142.f + row * 164.f, 376.f, 150.f};
            bool equipped = profile_.backpack == i;
            bool owned = profile_.ownsBackpack(i);
            ui_.panel(r, Col(13, 19, 12, 232), equipped ? C_ACCENT2 : (owned ? C_CYAN : C_BORDER), 8);
            ui_.fillF(r.x, r.y, 4, r.h, b.accent);
            ui_.text(b.name, r.x + 18, r.y + 13, 20, C_TEXT);
            if (equipped) ui_.text("已装备", r.right() - 18, r.y + 18, 14, C_ACCENT, ALIGN_RIGHT);
            else if (owned) ui_.text("已拥有", r.right() - 18, r.y + 18, 14, C_CYAN, ALIGN_RIGHT);
            else ui_.text("¥" + formatMoney(b.price), r.right() - 18, r.y + 18, 18, C_GOLD, ALIGN_RIGHT);
            ui_.wrapped(b.desc, r.x + 18, r.y + 46, 10, C_MUTED, 330, 2);
            ui_.text("容量 " + std::to_string(b.capacity) + " kg", r.x + 18, r.y + 121, 11, C_GOLD);
            if (!equipped) {
                const char* label = owned ? "装备" : "购买";
                if (ui_.button({r.right() - 136, r.y + 92, 118, 40}, label,
                               owned || profile_.coins >= b.price, true, 14)) {
                    buyBackpack(i);
                }
            }
        }
    } else {
        ui_.text("弹药", 48, 142, 12, C_GOLD);
        for (int a = 0; a < AMMO_COUNT; ++a) {
            Rect r{48.f, 166.f + a * 66.f, 760.f, 56.f};
            ui_.panel(r, Col(13, 19, 12, 228), C_BORDER, 6);
            ui_.text(ammoName((AmmoId)a), r.x + 18, r.y + 10, 16, C_TEXT);
            ui_.text("持有 " + std::to_string(profile_.ammo[a]) + " 发", r.x + 300, r.y + 12, 13, C_MUTED);
            ui_.text("每箱 " + std::to_string(ammoBox((AmmoId)a)) + " 发", r.x + 470, r.y + 12, 12, C_MUTED);
            ui_.text("¥" + std::to_string(ammoPrice((AmmoId)a)), r.x + 580, r.y + 10, 17, C_GOLD, ALIGN_RIGHT);
            if (ui_.button({r.right() - 152, r.y + 8, 134, 38}, "购买", profile_.coins >= ammoPrice((AmmoId)a), true, 14)) {
                buyAmmo((AmmoId)a);
            }
        }
        ui_.text("医疗", 48, 388, 12, C_CYAN);
        Rect b1{48, 412, 760, 56};
        ui_.panel(b1, Col(13, 19, 12, 228), C_BORDER, 6);
        ui_.text("蛆用绷带 ×2", b1.x + 18, b1.y + 10, 16, C_TEXT);
        ui_.text("持有 " + std::to_string(profile_.bandages), b1.x + 300, b1.y + 12, 13, C_MUTED);
        ui_.text("¥120", b1.x + 580, b1.y + 10, 17, C_GOLD, ALIGN_RIGHT);
        if (ui_.button({b1.right() - 152, b1.y + 8, 134, 38}, "购买", profile_.coins >= 120, true, 14)) buyMeds(0);
        Rect b2{48, 480, 760, 56};
        ui_.panel(b2, Col(13, 19, 12, 228), C_BORDER, 6);
        ui_.text("止痛针 ×1", b2.x + 18, b2.y + 10, 16, C_TEXT);
        ui_.text("持有 " + std::to_string(profile_.medkits), b2.x + 300, b2.y + 12, 13, C_MUTED);
        ui_.text("¥420", b2.x + 580, b2.y + 10, 17, C_GOLD, ALIGN_RIGHT);
        if (ui_.button({b2.right() - 152, b2.y + 8, 134, 38}, "购买", profile_.coins >= 420, true, 14)) buyMeds(1);
    }

    Rect note{860, 142, 372, 500};
    ui_.panel(note, Col(11, 17, 10, 220), C_BORDER, 10);
    ui_.fillF(note.x, note.y, 4, note.h, withAlpha(C_GOLD, 170));
    ui_.text("老蛆的忠告", note.x + 20, note.y + 18, 12, C_GOLD);
    const char* tips[4] = {
        "枪是消耗品，命也是。区别是枪可以再买。",
        "别把全部身家带进封锁区。带得走的是钱，带不走的是别人的钱。",
        "听到蛆王的声音就回头。它不缺你这一口。",
        "仓库里的东西不卖，就只是发霉的纪念品。",
    };
    ui_.wrapped(tips[shopTab_], note.x + 20, note.y + 48, 14, C_TEXT, 332, 4);
    ui_.line({note.x + 20, note.y + 200}, {note.right() - 20, note.y + 200}, C_BORDER, 1.f);
    ui_.text("当前配装", note.x + 20, note.y + 220, 11, C_MUTED);
    ui_.text(WEAPONS[profile_.weapon].name, note.x + 20, note.y + 242, 18, C_TEXT);
    ui_.text(ARMORS[profile_.armor].name, note.x + 20, note.y + 270, 13, C_MUTED);
    ui_.text(BACKPACKS[std::clamp(profile_.backpack, 0, 3)].name, note.x + 20, note.y + 292, 13, C_MUTED);
    ui_.text("金币", note.x + 20, note.y + 338, 11, C_MUTED);
    ui_.text(formatMoney(profile_.coins), note.right() - 20, note.y + 330, 28, C_GOLD, ALIGN_RIGHT);
    ui_.text("所有购买立即装备并保存。", note.x + 20, note.y + 390, 10, C_MUTED);
}

void Game::drawSettings() {
    drawBackdrop(time_, C_ACCENT2);
    drawTopBar(true, "设置", "舒适地当一条蛆");
    ui_.text("设置", 60, 28, 28, C_TEXT);
    Rect p{300, 60, 680, 716};
    ui_.panel(p, Col(12, 18, 11, 234), C_BORDER, 12);
    ui_.fillF(p.x, p.y, 4, p.h, C_ACCENT2);
    // ---- 更新 ----
    ui_.text("更新", 328, 86, 12, C_MUTED);
    drawUpdateSection(328, 104, 624);
    ui_.line({328, 172}, {952, 172}, C_BORDER, 1.f);
    // ---- 音频 ----
    ui_.text("音频", 328, 186, 12, C_MUTED);
    ui_.text("主音量", 328, 210, 16, C_TEXT);
    if (ui_.button({520, 204, 38, 30}, "-", profile_.settings.volume > 0.f, false, 16)) {
        profile_.settings.volume = clamp01(profile_.settings.volume - .1f);
        audio_.setMaster(profile_.settings.volume);
        saveGame(true);
    }
    ui_.bar({572, 214, 280, 8}, profile_.settings.volume, C_ACCENT, Col(8, 11, 8, 220), C_BORDER);
    ui_.text(std::to_string((int)std::lround(profile_.settings.volume * 100)) + "%", 904, 208, 15, C_TEXT, ALIGN_RIGHT);
    if (ui_.button({920, 204, 38, 30}, "+", profile_.settings.volume < 1.f, false, 16)) {
        profile_.settings.volume = clamp01(profile_.settings.volume + .1f);
        audio_.setMaster(profile_.settings.volume);
        saveGame(true);
    }
    ui_.text("静音", 328, 258, 16, C_TEXT);
    if (ui_.chip({520, 252, 120, 30}, profile_.settings.muted ? "已静音" : "关闭", profile_.settings.muted, true, 13)) {
        profile_.settings.muted = !profile_.settings.muted;
        audio_.setMuted(profile_.settings.muted);
        saveGame(true);
    }
    ui_.line({328, 300}, {952, 300}, C_BORDER, 1.f);
    // ---- 画面 ----
    ui_.text("画面", 328, 314, 12, C_MUTED);
    ui_.text("屏幕震动", 328, 338, 16, C_TEXT);
    if (ui_.chip({520, 332, 120, 30}, profile_.settings.shake ? "开启" : "关闭", profile_.settings.shake, true, 13)) {
        profile_.settings.shake = !profile_.settings.shake;
        saveGame(true);
    }
    ui_.text("全屏", 328, 386, 16, C_TEXT);
    if (ui_.chip({520, 380, 120, 30}, profile_.settings.fullscreen ? "全屏" : "窗口", profile_.settings.fullscreen, true, 13)) {
        profile_.settings.fullscreen = !profile_.settings.fullscreen;
        if (!screenshotMode_) {
            SDL_SetWindowFullscreen(window_, profile_.settings.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
            SDL_RenderSetLogicalSize(renderer_, (int)VIEW_W, (int)VIEW_H);
        }
        saveGame(true);
    }
    if (ui_.chip({660, 380, 160, 30}, profile_.settings.autofire ? "长按连发 开" : "长按连发 关",
                 profile_.settings.autofire, true, 12)) {
        profile_.settings.autofire = !profile_.settings.autofire;
        saveGame(true);
    }
    ui_.line({328, 428}, {952, 428}, C_BORDER, 1.f);
    // ---- 操控 ----
    ui_.text("操控", 328, 442, 12, C_MUTED);
    ui_.text("控制方式", 328, 466, 16, C_TEXT);
    {
        const char* labels[3] = {"自动", "键鼠", "触屏"};
        for (int i = 0; i < 3; ++i) {
            bool active = (int)profile_.settings.control == i;
            if (ui_.chip({520.f + i * 130.f, 460, 120, 30}, labels[i], active, true, 13)) {
                profile_.settings.control = (ControlMode)i;
                applyControlMode();
                saveGame(true);
            }
        }
    }
    ui_.text("界面缩放", 328, 514, 16, C_TEXT);
    if (ui_.button({520, 508, 38, 30}, "-", profile_.settings.uiScale > 0.4f, false, 16)) {
        float s = profile_.settings.uiScale;
        s = (s < .01f) ? 1.f : s;
        s -= .1f;
        profile_.settings.uiScale = std::max(0.f, s);
        setupAdaptiveViewport();
        saveGame(true);
    }
    ui_.bar({572, 518, 280, 8},
            profile_.settings.uiScale < .01f ? 0.5f : (profile_.settings.uiScale - .4f) / 2.6f,
            C_ACCENT, Col(8, 11, 8, 220), C_BORDER);
    std::string scl = profile_.settings.uiScale < .01f ? "自动" :
        (std::to_string((int)std::lround(profile_.settings.uiScale * 100)) + "%");
    ui_.text(scl, 904, 512, 15, C_TEXT, ALIGN_RIGHT);
    if (ui_.button({920, 508, 38, 30}, "+", profile_.settings.uiScale < 3.f, false, 16)) {
        float s = profile_.settings.uiScale;
        s = (s < .01f) ? 1.f : s;
        s += .1f;
        profile_.settings.uiScale = std::min(3.f, s);
        setupAdaptiveViewport();
        saveGame(true);
    }
    if (ui_.button({328, 550, 220, 34}, "重新观看新手教程", true, false, 13)) {
        tutorialStep_ = 0;
        tutorialOpen_ = true;
    }
    ui_.line({328, 596}, {952, 596}, C_BORDER, 1.f);
    // ---- 存档 ----
    ui_.text("存档", 328, 608, 12, C_MUTED);
    ui_.text("存档路径", 328, 628, 14, C_TEXT);
    ui_.wrapped(savePath_.empty() ? "（本次运行未启用存档）" : savePath_, 440, 630, 11, C_MUTED, 500, 2);
    ui_.text("游戏会在购买、结算、领取奖励与退出时自动保存。", 328, 660, 11, C_MUTED);
    ui_.line({328, 680}, {952, 680}, C_BORDER, 1.f);
    // ---- 危险区域 ----
    ui_.text("危险区域", 328, 690, 12, C_DANGER);
    ui_.text("清空存档会重置金币、装备、仓库、任务与统计。", 440, 690, 11, C_MUTED);
    if (!confirmReset_) {
        if (ui_.button({328, 708, 240, 38}, "清空存档", true, false, 14)) confirmReset_ = true;
    } else {
        if (ui_.button({328, 708, 240, 38}, "再次点击确认", true, false, 14)) {
            Settings keep = profile_.settings;
            profile_ = Profile{};
            profile_.settings = keep;
            saveGame(true);
            notify("存档已清空，一切从头开始", C_DANGER);
            confirmReset_ = false;
            stashSel_ = -1;
            setScreen(Screen::HUB);
        }
        if (ui_.button({584, 708, 160, 38}, "取消", true, false, 14)) confirmReset_ = false;
    }
    if (ui_.button({760, 708, 192, 38}, "返回主菜单", true, true, 14)) setScreen(Screen::HUB);
    ui_.text("暗蛆突围 v" + std::string(kGameVersion) + "  ·  C++17 + SDL2  ·  全程程序化美术与音效",
             640, 756, 10, C_MUTED, ALIGN_CENTER);
}

void Game::drawResult() {
    bool good = result_.success;
    bool dead = result_.died;
    Col acc = good ? C_ACCENT : (dead ? C_DANGER : C_GOLD);
    drawBackdrop(time_, acc);
    drawTopBar(false, "行动结算", result_.success ? "带着东西活着出来了" : "封锁区吞掉了这次行动");

    Rect p{150, 96, 980, 650};
    ui_.panel(p, Col(11, 17, 10, 238), withAlpha(acc, 120), 16);
    ui_.fillF(p.x, p.y, 5, p.h, acc);
    std::string title = good ? "撤离成功" : (dead ? "行动失败" : "已放弃行动");
    ui_.textShadow(title, 640, 118, 52, acc, ALIGN_CENTER, 0, 3);
    ui_.text((result_.mapIndex >= 0 && result_.mapIndex < 3 ? MAPS[result_.mapIndex].name : std::string("未知区域")) +
             "  ·  " + result_.reason, 640, 184, 14, C_TEXT, ALIGN_CENTER);

    drawStatCard({190, 218, 196, 90}, "击杀", std::to_string(result_.kills), C_GOLD);
    drawStatCard({404, 218, 196, 90}, "搜刮容器", std::to_string(result_.containersSearched), C_TEXT);
    drawStatCard({618, 218, 196, 90}, "战利品价值", formatMoney(result_.lootValue), good ? C_GOLD : C_DANGER);
    drawStatCard({832, 218, 196, 90}, "行动用时", formatTime(result_.time), C_CYAN);

    ui_.line({190, 334}, {1028, 334}, C_BORDER, 1.f);
    ui_.text("本次战利品", 190, 350, 12, C_MUTED);
    if (good && !result_.loot.empty()) {
        int n = 0;
        for (auto& st : result_.loot) {
            if (n >= 10) break;
            int col = n % 2, row = n / 2;
            const ItemDef& it = ITEMS[st.id];
            float x = 190.f + col * 410.f;
            float y = 376.f + row * 30.f;
            ui_.fillF(x, y + 8, 5, 5, rarityColor(it.rarity));
            ui_.text(it.name + (st.count > 1 ? " ×" + std::to_string(st.count) : ""), x + 14, y, 14, C_TEXT);
            ui_.text("¥" + std::to_string(it.value * st.count), x + 360, y, 12, C_GOLD, ALIGN_RIGHT);
            n++;
        }
        ui_.text("已放入蛆巢仓库", 1028, 350, 11, C_ACCENT, ALIGN_RIGHT);
    } else if (dead) {
        if (resultKnife_) {
            ui_.text("你只带了一把刀；家中装备没有损失，本次战利品留在封锁区。", 190, 378, 14, C_GOLD);
            ui_.text("跑刀模式：无枪、无甲、无背包、无药品。", 190, 406, 12, C_MUTED);
        } else {
            ui_.text("你带进来的东西，连同这次找到的东西，都留在了封锁区。", 190, 378, 14, C_DANGER);
            ui_.text("配装已重置为：锈钉手枪 / 赤裸软体 / 破洞塑料袋 / 9mm ×18", 190, 406, 12, C_MUTED);
        }
    } else {
        ui_.text("你放弃了本次行动，战利品掉在原地。装备和剩余弹药被带回来了。", 190, 378, 14, C_GOLD);
    }

    ui_.line({190, 530}, {1028, 530}, C_BORDER, 1.f);
    ui_.text("获得经验", 190, 546, 12, C_MUTED);
    ui_.text("+" + std::to_string(lastXp_), 280, 540, 22, C_ACCENT);
    ui_.text("Lv." + std::to_string(profile_.level()) + "  ·  " + std::to_string(profile_.xpIntoLevel()) +
             " / " + std::to_string(profile_.xpForNext()) + " XP", 1028, 548, 12, C_MUTED, ALIGN_RIGHT);
    ui_.bar({400, 550, 200, 7}, (float)profile_.xpIntoLevel() / (float)profile_.xpForNext(),
            C_ACCENT, Col(8, 11, 8, 220), C_BORDER);
    ui_.text(profile_.gearSummary(), 190, 586, 13, C_TEXT);
    ui_.text("金币 " + formatMoney(profile_.coins) + "   ·   仓库 " + formatMoney(profile_.stashValue()),
             1028, 586, 12, C_GOLD, ALIGN_RIGHT);
    int claimable = 0;
    for (int i = 0; i < 5; ++i) {
        if (!profile_.missionClaimed[i] && profile_.missionProgress(i) >= MISSIONS[i].target) claimable++;
    }
    if (claimable > 0) {
        ui_.text("有 " + std::to_string(claimable) + " 项任务奖励可以领取", 640, 618, 12, C_GOLD, ALIGN_CENTER);
    } else {
        ui_.text("装备带得走，命带得走，只有战利品需要你自己去拿。", 640, 618, 11, C_MUTED, ALIGN_CENTER);
    }

    if (ui_.button({278, 654, 300, 52}, "返回巢穴", true, false, 19)) {
        setScreen(Screen::HUB);
    }
    if (ui_.button({610, 654, 392, 52}, "再次潜入", true, true, 20)) {
        deployMap_ = std::clamp(result_.mapIndex, 0, 2);
        beginRaid();
    }
    ui_.text("再次潜入会重新开始计时、生成敌人与物资。", 640, 716, 10, C_MUTED, ALIGN_CENTER);
}

void Game::buyAmmo(AmmoId a) {
    int price = ammoPrice(a);
    if (profile_.coins < price) {
        notify("金币不足", C_DANGER);
        return;
    }
    profile_.coins -= price;
    profile_.ammo[(int)a] += ammoBox(a);
    audio_.play(SFX_BUY, .75f, 1.f);
    notify(std::string("买入 ") + ammoName(a) + " ×" + std::to_string(ammoBox(a)), C_GOLD);
    saveGame(true);
}

void Game::buyMeds(int kind) {
    int price = kind == 0 ? 120 : 420;
    if (profile_.coins < price) {
        notify("金币不足", C_DANGER);
        return;
    }
    profile_.coins -= price;
    if (kind == 0) profile_.bandages += 2;
    else profile_.medkits += 1;
    audio_.play(SFX_BUY, .75f, 1.1f);
    notify(kind == 0 ? "买入 蛆用绷带 ×2" : "买入 止痛针 ×1", C_CYAN);
    saveGame(true);
}

void Game::buyWeapon(WeaponId w) {
    if (w <= WPN_NONE || w >= WPN_COUNT) return;
    const WeaponDef& def = WEAPONS[w];
    if (profile_.weapon == w) return;
    bool alreadyOwned = profile_.ownsWeapon(w);
    if (!alreadyOwned) {
        if (profile_.coins < def.price) {
            notify("金币不足", C_DANGER);
            return;
        }
        profile_.coins -= def.price;
        profile_.weaponOwned[(int)w] = true;
    }
    profile_.weapon = w;
    audio_.play(SFX_BUY, .85f, .96f);
    notify(alreadyOwned ? "已装备 " + std::string(def.name)
                        : "已购买并装备 " + std::string(def.name), C_ACCENT);
    saveGame(true);
}

void Game::buyArmor(ArmorId a) {
    if (a <= ARM_NONE || a >= ARM_COUNT) return;
    const ArmorDef& def = ARMORS[a];
    if (profile_.armor == a) return;
    bool alreadyOwned = profile_.ownsArmor(a);
    if (!alreadyOwned) {
        if (profile_.coins < def.price) {
            notify("金币不足", C_DANGER);
            return;
        }
        profile_.coins -= def.price;
        profile_.armorOwned[(int)a] = true;
    }
    profile_.equip(a);
    audio_.play(SFX_BUY, .85f, .96f);
    notify(alreadyOwned ? "已装备 " + std::string(def.name)
                        : "已购买并装备 " + std::string(def.name), C_CYAN);
    saveGame(true);
}

void Game::buyBackpack(int b) {
    if (b <= 0 || b >= 4) return;
    const BackpackDef& def = BACKPACKS[b];
    if (profile_.backpack == b) return;
    bool alreadyOwned = profile_.ownsBackpack(b);
    if (!alreadyOwned) {
        if (profile_.coins < def.price) {
            notify("金币不足", C_DANGER);
            return;
        }
        profile_.coins -= def.price;
        profile_.bagOwned[b] = true;
    }
    profile_.backpack = b;
    audio_.play(SFX_BUY, .85f, .96f);
    notify(alreadyOwned ? "已装备 " + std::string(def.name)
                        : "已购买并装备 " + std::string(def.name), C_GOLD);
    saveGame(true);
}

// First-launch / replay tutorial.  Steps adapt to the resolved control mode
// so touch users get touch-specific instructions and keyboard users get the
// keyboard instructions.  The player advances with the bound "next" action
// (click / [空格] / tap), and closes on the last step, marking the tutorial
// as seen.
void Game::drawTutorial() {
    if (tutorialStep_ < 0) { tutorialOpen_ = false; return; }
    bool touch = touchMode_;

    struct Step { const char* title; const char* body; };
    // Keyboard/mouse track (desktop default).
    static const Step kSteps[6] = {
        {"欢迎来到暗蛆突围", "你是一条从下水道里爬出来的蛆，靠着从废墟里翻出来的家伙，"
                            "去地图上捡物资、躲开敌蛆、活着撤离。"},
        {"移动与瞄准", "按 W A S D 移动；鼠标移动瞄准。左键开火，按住左键连射，"
                       "右键瞄准镜（有倍镜的枪）。"},
        {"交互与搜刮", "靠近容器或尸体时，屏幕下方出现「搜索」提示，按 E 打开。"
                       "靠近撤离点时按 E 撤离，把战利品带回仓库。"},
        {"装备与补给", "按 Tab 或 B 打开背包；按 R 换弹；按 1 / 2 使用绷带和止痛针。"
                       "V 键切换蛆牙短刀。"},
        {"撤离规则", "撤离成功，物资入仓；中途死亡或主动撤离失败，本次战利品丢失。"
                     "跑刀模式可只带刀出门，风险更低。"},
        {"准备出发", "到「配装」界面确认武器、护甲与背包，然后开始潜入。"
                     "祝你好运，小蛆。"},
    };
    // Touch track (phone / tablet / manual touch override).
    static const Step tSteps[6] = {
        {"欢迎来到暗蛆突围", "你是一条从下水道里爬出来的蛆，靠着从废墟里翻出来的家伙，"
                            "去地图上捡物资、躲开敌蛆、活着撤离。"},
        {"移动与瞄准", "屏幕左下角是移动摇杆，拖动它移动。右侧摇杆按住开火，"
                       "拖动可改变开火方向。"},
        {"交互与搜刮", "靠近容器或尸体时，屏幕下方出现「搜索」按钮，点它打开。"
                       "靠近撤离点会弹出「撤离」按钮，点它撤离。"},
        {"装备与补给", "屏幕右侧常驻有「背包」「换弹」「切刀」「吃药」按钮，"
                       "随时点按。换弹按钮长按可强制换弹。"},
        {"撤离规则", "撤离成功，物资入仓；中途死亡或主动撤离失败，本次战利品丢失。"
                     "跑刀模式可只带刀出门，风险更低。"},
        {"准备出发", "到「配装」界面确认武器、护甲与背包，然后开始潜入。"
                     "祝你好运，小蛆。"},
    };

    const Step* st = touch ? tSteps : kSteps;
    int last = 5;
    const Step& s = st[tutorialStep_];

    // Dimmed backdrop + centered panel.
    ui_.fill(Rect{0, 0, VIEW_W, VIEW_H}, Col(0, 0, 0, 120));
    Rect p{380, 200, 520, 360};
    ui_.panel(p, Col(14, 20, 13, 244), C_BORDER, 12);
    ui_.fillF(p.x, p.y, 4, p.h, touch ? C_ACCENT2 : C_ACCENT);
    ui_.text(std::string("新手教程  ") + std::to_string(tutorialStep_ + 1) + "/" + std::to_string(last + 1),
             p.x + 24, p.y + 22, 13, C_MUTED);
    ui_.text(s.title, p.x + 24, p.y + 58, 22, C_TEXT);
    ui_.wrapped(s.body, p.x + 24, p.y + 100, 14, C_MUTED, p.w - 48, 4);

    // Prev / Next / Close.
    Rect prev{p.x + 24, p.y + 300, 120, 38};
    Rect next{p.x + p.w - 144, p.y + 300, 120, 38};
    if (tutorialStep_ > 0) {
        if (ui_.button(prev, "上一步", true, false, 14)) { --tutorialStep_; }
    }
    if (tutorialStep_ < last) {
        if (ui_.button(next, "下一步  ", true, false, 14)) { ++tutorialStep_; }
    } else {
        if (ui_.button(next, "开始游戏", true, false, 14)) {
            tutorialOpen_ = false;
            profile_.settings.tutorialSeen = true;
            saveGame(true);
        }
    }
    // A click anywhere outside also advances; the keyboard path is 空格/回车.
    if (!touch && (input_.keyHit(SDL_SCANCODE_SPACE) || input_.keyHit(SDL_SCANCODE_RETURN))) {
        if (tutorialStep_ < last) ++tutorialStep_;
        else { tutorialOpen_ = false; profile_.settings.tutorialSeen = true; saveGame(true); }
    }
}
