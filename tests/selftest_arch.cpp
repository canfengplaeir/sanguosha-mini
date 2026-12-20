// ==================== 架构专项自检（v1.4.0）：PublicGameView / RoleBelief 缓存 / SkillFlag / CardMeta / 难度 / 静默输出 ====================
// 由 tests/selftest.cpp 的 runVerify() 调用（runVerifyArch(vr)）。
#include "selftest_common.h"
#include "ai_view.h"
#include "controller.h"
#include <cmath>

// 以指定 AI 难度跑完一局全 AI 对局（覆盖全部座位），并把完整输出留在 transcript 中
static bool archRunWithDifficulty(int modeIdx, AiDifficulty diff, uint64_t seed,
                                  std::string& transcript, std::string& err) {
    ScopedCoutCapture cap;
    try {
        Game game(seed);
        game.modePreset = true;
        game.setMode(ModeRegistry::get(modeIdx));
        game.forceAllAI = true;
        game.p1->isAI = true;
        game.p2->isAI = true;
        std::vector<AiDifficulty> preset(8, diff);
        game.seatDifficultyPreset = preset;
        game.p1->aiDifficulty = diff;
        game.p2->aiDifficulty = diff;
        game.run();
        std::string ierr;
        if (!game.validateInvariants(&ierr)) { err = "invariants: " + ierr; return false; }
        for (size_t i = 0; i < game.seatOrder.size(); ++i) {
            Player* p = game.seatOrder[i];
            if (p != NULL && p->isAI && p->aiDifficulty != diff) {
                err = "seat " + std::to_string(i) + " did not inherit difficulty " + std::to_string((int)diff);
                return false;
            }
        }
        if (game.loopRounds <= 0) { err = "no rounds played"; return false; }
    } catch (const std::exception& e) {
        err = e.what();
        return false;
    }
    transcript = cap.text();
    return true;
}

void runVerifyArch(VerifyResult& vr) {
    // ==================== 1) PublicGameView / PublicPlayerView 编译期防透视 ====================
    {
        Game g(0x140A);
        {
            ScopedCoutCapture cap;
            g.modePreset = true;
            g.setMode(ModeRegistry::get(3));
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        Card c1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
        Card c2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
        g.p1->gainCard(c1, true);
        g.p2->gainCard(c2, true);
        g.noteKnownCard(g.p1, g.p2, c2);
        PublicGameView view(&g, g.p1);
        PublicPlayerView sv = view.self();
        vr.check(sv.isSelf && sv.seat == 0 && sv.seatNumber == 1, "arch view: self() identifies observer seat");
        vr.check(sv.revealedIdentity == ID_LORD && g.p1->isLord, "arch view: lord identity revealed to everyone");
        bool hiddenOK = true, handOK = true, zoneOK = true, lordSeen = true;
        for (int s = 1; s < view.seatCount(); ++s) {
            PublicPlayerView pv = view.playerBySeat(s);
            Player* real = g.seatAt(s);
            if (!real->isDead && !real->isLord && !pv.isSelf && pv.revealedIdentity != ID_NONE) hiddenOK = false;
            if (pv.handCount != (int)real->handCards.size()) handOK = false;
            if (pv.hasWeapon() != real->hasWeapon() || pv.hasArmor() != real->hasArmor()
                || pv.hasOffMount() != real->hasOffMount() || pv.hasDefMount() != real->hasDefMount()
                || pv.judgeArea.size() != real->judgeArea.size()) zoneOK = false;
            if (pv.revealedIdentity == ID_LORD && !(real->isLord && real->identity == ID_LORD)) lordSeen = false;
        }
        vr.check(hiddenOK, "arch view: surviving others never expose hidden identity (always ID_NONE)");
        vr.check(handOK, "arch view: only public handCount exposed and matches real count");
        vr.check(zoneOK, "arch view: public equipment/judge zones match real state");
        vr.check(lordSeen, "arch view: revealedIdentity ID_LORD only for the actual lord");
        PublicGameView v2(&g, g.p2);
        vr.check(v2.self().revealedIdentity == g.p2->identity && v2.self().isSelf,
                 "arch view: non-lord observer sees own real identity");
        vr.check(v2.playerBySeat(0).revealedIdentity == ID_LORD,
                 "arch view: non-lord observer still sees lord identity");
        vr.check(v2.playerBySeat(1).revealedIdentity == g.p2->identity,
                 "arch view: observer's own seat shows real identity in allPlayers()");
        std::vector<PublicPlayerView> all = view.allPlayers();
        vr.check((int)all.size() == 5 && all[0].seat == 0 && all[4].seat == 4, "arch view: allPlayers covers every seat");
        vr.check(view.knownOppTotal(1) == 1 && view.knownOppCountType(1, CARD_SHAN) == 1
                 && view.knownOppOwnerSeat(0) == 1 && view.knownOppTotal() == 1,
                 "arch view: known-card memory accessible for observer self only");
        vr.check(view.selfHand().size() == g.p1->handCards.size(), "arch view: selfHand matches observer hand");
        vr.check(view.roleBeliefs().size() == 5, "arch view: roleBeliefs size matches seats");
        bool distOK = true;
        for (int a = 0; a < view.seatCount(); ++a) {
            if (view.attackRange(a) != g.attackRange(g.seatAt(a))) distOK = false;
            for (int b = 0; b < view.seatCount(); ++b) {
                if (view.distanceBetween(a, b) != g.distanceBetween(g.seatAt(a), g.seatAt(b))) distOK = false;
                if (view.inShaRange(a, b) != g.inShaRange(g.seatAt(a), g.seatAt(b))) distOK = false;
            }
        }
        vr.check(distOK, "arch view: distanceBetween/attackRange/inShaRange match rule kernel");
        vr.check(view.discardPile().size() == g.discardPile.size() && view.cardNumTotal() == g.cardNumTotal
                 && view.deckWithMounts() == g.deckWithMounts && view.isIdentityMode() && view.isMultiPlayerMode(),
                 "arch view: public deck/zone metadata matches game");
        vr.check(view.playerBySeat(-1).seat == -1 && view.playerBySeat(99).seat == -1,
                 "arch view: out-of-range seat returns invalid view");
        // 阵亡后身份公开揭示（测试中先置 hp=0 以满足阵亡不变量）
        Player* p5 = g.seatAt(4);
        Identity id5 = p5->identity;
        {
            ScopedCoutCapture cap;
            p5->hp = 0;
            g.handleDeath(p5);
        }
        std::string ierr;
        vr.check(g.validateInvariants(&ierr), "arch view: state invariant after handleDeath: " + ierr);
        PublicGameView v3(&g, g.p1);
        PublicPlayerView dv = v3.playerBySeat(4);
        vr.check(dv.isDead && dv.revealedIdentity == id5 && id5 != ID_NONE,
                 "arch view: dead player identity revealed");
        vr.check(dv.handCount == 0 && !dv.hasWeapon() && !dv.hasArmor() && dv.judgeArea.empty(),
                 "arch view: dead player public zones cleared");
        // PublicGameView 估算函数（经视图读取公开数据，不触碰隐藏手牌）
        vr.check(g.estimateRedCardProb(g.p1, g.p2) >= 0 && g.estimateRedCardProb(g.p1, g.p2) <= 100,
                 "arch view: estimateRedCardProb in [0,100]");
        int suit = g.aiPickFanjianSuit(g.p1, g.p2);
        vr.check(suit >= 0 && suit <= 3, "arch view: aiPickFanjianSuit returns valid suit via public view");
    }

    // ==================== 2) RoleBelief 版本号缓存一致性 ====================
    {
        Game g(0x140B);
        {
            ScopedCoutCapture cap;
            g.modePreset = true;
            g.setMode(ModeRegistry::get(3));
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        auto sameBeliefs = [](const std::vector<RoleBelief>& a, const std::vector<RoleBelief>& b) -> bool {
            if (a.size() != b.size()) return false;
            for (size_t i = 0; i < a.size(); ++i) {
                if (std::fabs(a[i].loyal - b[i].loyal) > 1e-12) return false;
                if (std::fabs(a[i].rebel - b[i].rebel) > 1e-12) return false;
                if (std::fabs(a[i].renegade - b[i].renegade) > 1e-12) return false;
            }
            return true;
        };
        auto allSeatsMatchDirect = [&](int n) -> bool {
            for (int s = 0; s < n; ++s) {
                const Player* obs = g.seatAt(s);
                const std::vector<RoleBelief>& c = g.cachedRoleBeliefs(obs);
                std::vector<RoleBelief> direct = g.computeRoleBeliefsUncached(obs);
                if (!sameBeliefs(c, direct)) return false;
            }
            return true;
        };
        bool cachedOK = true, sameSlot = true, sumOK = true;
        for (int s = 0; s < 5; ++s) {
            const Player* obs = g.seatAt(s);
            const std::vector<RoleBelief>& c1 = g.cachedRoleBeliefs(obs);
            const std::vector<RoleBelief>& c2 = g.cachedRoleBeliefs(obs);
            std::vector<RoleBelief> direct = g.computeRoleBeliefsUncached(obs);
            if (!sameBeliefs(c1, direct) || !sameBeliefs(c2, direct)) cachedOK = false;
            if (&c1 != &c2) sameSlot = false; // 第二次命中缓存槽（返回同一引用）
            for (size_t i = 0; i < c1.size(); ++i) {
                if (std::fabs(c1[i].loyal + c1[i].rebel + c1[i].renegade - 1.0) > 1e-12) sumOK = false;
            }
        }
        vr.check(cachedOK, "arch belief: cached result matches uncached recompute (<1e-12) for all seats");
        vr.check(sameSlot, "arch belief: repeated calls hit cache slot reference");
        vr.check(sumOK, "arch belief: posterior probabilities sum to 1");
        // (a) recordPublicAction 改变 lordStance → epoch 递增且缓存刷新
        uint64_t e0 = g.beliefEpoch;
        {
            ScopedCoutCapture cap;
            g.recordPublicAction(g.p2, g.p1, -5);
        }
        vr.check(g.p2->lordStance != 0, "arch belief: recordPublicAction updates lordStance");
        vr.check(g.beliefEpoch > e0, "arch belief: recordPublicAction bumps beliefEpoch");
        vr.check(allSeatsMatchDirect(5), "arch belief: cache refreshed after public stance change");
        // (b) 阵亡揭示身份 → epoch 递增且缓存刷新
        e0 = g.beliefEpoch;
        {
            ScopedCoutCapture cap;
            Player* p5 = g.seatAt(4);
            p5->hp = 0;
            g.handleDeath(p5);
        }
        vr.check(g.beliefEpoch > e0, "arch belief: handleDeath bumps beliefEpoch");
        vr.check(allSeatsMatchDirect(5), "arch belief: cache refreshed after death reveal");
        // (c) 身份重分配 → epoch 递增且缓存刷新
        e0 = g.beliefEpoch;
        {
            ScopedCoutCapture cap;
            g.assignIdentities(5, 1);
        }
        vr.check(g.beliefEpoch > e0, "arch belief: assignIdentities bumps beliefEpoch");
        vr.check(allSeatsMatchDirect(5), "arch belief: cache refreshed after identity reassignment");
        // (d) loadSnapshot 成功提交 → epoch 递增且缓存刷新
        Game g2(0x140C);
        {
            ScopedCoutCapture cap;
            g2.modePreset = true;
            g2.setMode(ModeRegistry::get(3));
            g2.setupIdentitySeats();
            g2.assignIdentities(5, 1);
        }
        string snap = g2.saveSnapshot();
        e0 = g.beliefEpoch;
        string lerr;
        bool loaded = false;
        {
            ScopedCoutCapture cap;
            loaded = g.loadSnapshot(snap, &lerr);
        }
        vr.check(loaded, "arch belief: loadSnapshot succeeds: " + lerr);
        vr.check(g.beliefEpoch > e0, "arch belief: loadSnapshot commit bumps beliefEpoch");
        vr.check(allSeatsMatchDirect(5), "arch belief: cache refreshed after loadSnapshot");
        // 失败加载不递增 epoch、不改缓存
        Game bad(0);
        uint64_t badBefore = bad.beliefEpoch;
        string badSnapBefore = bad.saveSnapshot();
        string berr;
        bad.loadSnapshot("not a snapshot", &berr);
        vr.check(bad.beliefEpoch == badBefore && bad.saveSnapshot() == badSnapBefore,
                 "arch belief: failed load leaves epoch and state untouched");
    }

    // ==================== 3) SkillFlag 全量检验（28 名武将 × 37 标志） ====================
    {
        struct SkillCheck { SkillFlag flag; bool (General::*fn)() const; const char* name; };
        const SkillCheck checks[] = {
            { SKILL_TIANDU, &General::hasTiandu, "hasTiandu" },
            { SKILL_QINGGUO, &General::isQingguo, "isQingguo" },
            { SKILL_ZHIHENG, &General::isZhiheng, "isZhiheng" },
            { SKILL_KUROU, &General::isKurou, "isKurou" },
            { SKILL_QIXI, &General::isQixi, "isQixi" },
            { SKILL_YIJI, &General::hasYiji, "hasYiji" },
            { SKILL_JIANXIONG, &General::isJianxiong, "isJianxiong" },
            { SKILL_TUXI, &General::isTuxi, "isTuxi" },
            { SKILL_GUANXING, &General::hasGuanxing, "hasGuanxing" },
            { SKILL_KONGCHENG, &General::hasKongcheng, "hasKongcheng" },
            { SKILL_WUSHUANG, &General::isWushuang, "isWushuang" },
            { SKILL_GANGLIE, &General::isGanglie, "isGanglie" },
            { SKILL_QIANXUN, &General::hasQianxun, "hasQianxun" },
            { SKILL_LIANYING, &General::hasLianying, "hasLianying" },
            { SKILL_FANKUI, &General::isFankui, "isFankui" },
            { SKILL_GUICAI, &General::isGuicai, "isGuicai" },
            { SKILL_LUOYI, &General::isLuoyi, "isLuoyi" },
            { SKILL_GUOSE, &General::hasGuose, "hasGuose" },
            { SKILL_LIULI, &General::hasLiuli, "hasLiuli" },
            { SKILL_YONGSI, &General::isYongsi, "isYongsi" },
            { SKILL_WEIDI, &General::hasWeidi, "hasWeidi" },
            { SKILL_RENDE, &General::isRende, "isRende" },
            { SKILL_JIJIANG, &General::hasJijiang, "hasJijiang" },
            { SKILL_HUJIA, &General::hasHujia, "hasHujia" },
            { SKILL_JIUYUAN, &General::hasJiuyuan, "hasJiuyuan" },
            { SKILL_JIZHI, &General::hasJizhi, "hasJizhi" },
            { SKILL_QICAI, &General::hasQicai, "hasQicai" },
            { SKILL_JIEYIN, &General::isJieyin, "isJieyin" },
            { SKILL_XIAOJI, &General::hasXiaoji, "hasXiaoji" },
            { SKILL_KEJI, &General::isKeji, "isKeji" },
            { SKILL_JIJIU, &General::isJijiu, "isJijiu" },
            { SKILL_QINGNANG, &General::isQingnang, "isQingnang" },
            { SKILL_LIJIAN, &General::isLijian, "isLijian" },
            { SKILL_BIYUE, &General::isBiyue, "isBiyue" },
            { SKILL_YINGZI, &General::hasYingzi, "hasYingzi" },
            { SKILL_FANJIAN, &General::isFanjian, "isFanjian" },
            { SKILL_FEMALE, &General::isFemale, "isFemale" }
        };
        const int nChecks = (int)(sizeof(checks) / sizeof(checks[0]));
        uint64_t knownMask = 0;
        for (int i = 0; i < nChecks; ++i) knownMask |= (uint64_t)checks[i].flag;
        vr.check(nChecks == 37 && knownMask == ((1ULL << 37) - 1ULL), "arch skillflag: 37 flags cover bits 0..36 exactly");
        vr.check(GeneralRegistry::count() == 28, "arch skillflag: 28 generals registered");
        int mismatches = 0, unknownBits = 0;
        for (int gi = 0; gi < GeneralRegistry::count(); ++gi) {
            General* gen = GeneralRegistry::get(gi);
            if (gen == NULL) { ++mismatches; continue; }
            uint64_t flags = gen->skillFlags();
            if ((flags & ~knownMask) != 0) ++unknownBits;
            for (int c = 0; c < nChecks; ++c) {
                bool viaForwarder = (gen->*checks[c].fn)();
                bool viaFlag = (flags & (uint64_t)checks[c].flag) != 0;
                if (viaForwarder != viaFlag) ++mismatches;
            }
        }
        vr.check(mismatches == 0, "arch skillflag: skillFlags() matches all 37 isX()/hasX() forwarders (mismatches=" + std::to_string(mismatches) + ")");
        vr.check(unknownBits == 0, "arch skillflag: no undefined bits set in any general's skillFlags()");
        // 抽样确认典型武将位组合
        vr.check((GeneralRegistry::get(11)->skillFlags() & (uint64_t)(SKILL_JIANXIONG | SKILL_HUJIA))
                     == (uint64_t)(SKILL_JIANXIONG | SKILL_HUJIA) && GeneralRegistry::get(11)->isJianxiong(),
                 "arch skillflag: Cao Cao carries JIANXIONG|HUJIA");
        vr.check(GeneralRegistry::get(27)->isFanjian() && GeneralRegistry::get(27)->hasYingzi()
                     && !GeneralRegistry::get(27)->isFemale(), "arch skillflag: Zhou Yu carries YINGZI|FANJIAN");
    }

    // ==================== 4) CardMeta 全表检验（41 种牌型） ====================
    {
        const int expWeaponRange[CARD_TYPE_COUNT] = {
            1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, // 基本/锦囊前 14 项默认 1
            1, 3, 3, 3, 2, 1,                           // 连弩 贯石斧 青龙 丈八 寒冰 古锭
            1, 1, 1, 1, 1, 1, 1, 1,                     // 防具/锦囊默认 1
            2, 2, 4, 5, 4,                              // 雌雄 青釭 方天 麒麟 朱雀
            1, 1, 1, 1, 1, 1, 1, 1                      // 藤甲/坐骑默认 1
        };
        const int expWeaponRank[CARD_TYPE_COUNT] = {
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            8, 6, 5, 4, 1, 7,
            0, 0, 0, 0, 0, 0, 0, 0,
            3, 6, 2, 3, 5,
            0, 0, 0, 0, 0, 0, 0, 0
        };
        const int expArmorRank[CARD_TYPE_COUNT] = {
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            2, 3, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0
        };
        const int expTrickRange[CARD_TYPE_COUNT] = {
            0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
        };
        int catCount[7] = { 0, 0, 0, 0, 0, 0, 0 };
        int bad = 0;
        for (int i = 0; i < CARD_TYPE_COUNT; ++i) {
            CardType t = (CardType)i;
            const CardMeta& m = CARD_META[i];
            if (m.name == NULL || std::string(m.name).empty()) ++bad;
            if (std::string(cardNameOf(t, ELEM_NONE)) != std::string(m.name)) ++bad;
            if ((int)m.category < 0 || (int)m.category > 6) ++bad; else catCount[(int)m.category]++;
            bool basic = isBasicCardType(t);
            bool delay = isDelayTrickCard(t);
            bool wep = isWeaponCard(t);
            bool arm = isArmorCard(t);
            bool off = isOffMountCard(t);
            bool def = isDefMountCard(t);
            int catHits = (basic ? 1 : 0) + (delay ? 1 : 0) + (wep ? 1 : 0) + (arm ? 1 : 0) + (off ? 1 : 0) + (def ? 1 : 0);
            bool isTrick = (m.category == CAT_TRICK);
            if (catHits + (isTrick ? 1 : 0) != 1) ++bad; // 类别互斥且恰好命中一个
            if (isEquipCard(t) != (wep || arm || off || def)) ++bad;
            if (isMountCard(t) != (off || def)) ++bad;
            if (isResponseCardType(t) != (t == CARD_SHAN || t == CARD_WUXIE)) ++bad;
            if (isResponseCardType(t) != m.isResponse) ++bad;
            if (weaponRangeOf(i) != expWeaponRange[i]) ++bad;
            if (weaponRangeOf(i) != (m.weaponRange > 0 ? m.weaponRange : 1)) ++bad;
            if (weaponRank(t) != expWeaponRank[i] || m.weaponRank != expWeaponRank[i]) ++bad;
            if (armorRank(t) != expArmorRank[i] || m.armorRank != expArmorRank[i]) ++bad;
            if (Game::trickUseRange(t) != expTrickRange[i] || m.trickRange != expTrickRange[i]) ++bad;
            if (!wep && (m.weaponRange != 0 || m.weaponRank != 0)) ++bad;
            if (!arm && m.armorRank != 0) ++bad;
            if (!isTrick && !delay && m.trickRange != 0) ++bad;
        }
        vr.check(bad == 0, "arch cardmeta: 41 entries consistent with all classification/rank/range helpers (bad=" + std::to_string(bad) + ")");
        bool catOK = true;
        for (int c = 0; c < 7; ++c) if (catCount[c] <= 0) catOK = false;
        vr.check(catOK, "arch cardmeta: every CardCategory is represented");
        vr.check(catCount[CAT_BASIC] == 4 && catCount[CAT_WEAPON] == 11 && catCount[CAT_ARMOR] == 4
                 && catCount[CAT_OFF_MOUNT] == 3 && catCount[CAT_DEF_MOUNT] == 4 && catCount[CAT_DELAY_TRICK] == 3
                 && catCount[CAT_TRICK] == 12,
                 "arch cardmeta: category counts 4/12/3/11/4/3/4 sum to 41");
        vr.check(cardNameOf(CARD_SHA, ELEM_FIRE) == "火杀" && cardNameOf(CARD_SHA, ELEM_THUNDER) == "雷杀"
                 && cardNameOf(CARD_SHA, ELEM_NONE) == "杀" && cardNameOf(CARD_FANGTIAN, ELEM_NONE) == "方天画戟",
                 "arch cardmeta: cardNameOf uses CARD_META with SHA elemental special cases");
        vr.check(weaponRangeOf(-1) == 1 && weaponRangeOf(999) == 1, "arch cardmeta: weaponRangeOf guards invalid input");
        vr.check(weaponRank(CARD_SHA) == 0 && armorRank(CARD_SHA) == 0 && armorRank(CARD_TENGJIA) == 4,
                 "arch cardmeta: non-equip ranks are zero");
    }

    // ==================== 5) 三档 AI 难度完整对局 + SGS_SNAPSHOT 5 aiDifficulty ====================
    {
        bool allOK = true;
        string firstErr;
        for (int m = 0; m < ModeRegistry::count(); ++m) {
            for (int d = AI_CASUAL; d <= AI_TACTICAL; ++d) {
                string transcript, err;
                uint64_t seed = deriveSeed(0x140D1FFULL, (uint64_t)(m * 3 + d + 1));
                bool ok = archRunWithDifficulty(m, (AiDifficulty)d, seed, transcript, err);
                if (!ok) { allOK = false; if (firstErr.empty()) firstErr = string(modeKey(m)) + "/d" + std::to_string(d) + ": " + err; }
                else if (transcript.find("本 局 结 算") == std::string::npos) { allOK = false; if (firstErr.empty()) firstErr = string(modeKey(m)) + "/d" + std::to_string(d) + ": no settlement"; }
            }
        }
        vr.check(allOK, "arch difficulty: 5 modes x 3 difficulties complete with invariants: " + firstErr);
        // 休闲档确实走独立简化出牌路径（日志横幅不同）
        string tCasual, tTactical, err;
        bool okC = archRunWithDifficulty(0, AI_CASUAL, 0x140E1, tCasual, err);
        bool okT = archRunWithDifficulty(0, AI_TACTICAL, 0x140E1, tTactical, err);
        vr.check(okC && okT && tCasual.find("AI 出牌阶段·休闲") != string::npos
                 && tTactical.find("AI 出牌阶段·休闲") == string::npos,
                 "arch difficulty: casual uses simplified play phase banner; tactical uses EV scorer");
        // 控制器分派
        {
            Game g(0x140F1);
            vr.check(!g.controllerFor(g.p1).isHuman() ? true : g.controllerFor(g.p1).controllerName() != NULL,
                     "arch controller: controllerFor returns valid controller");
            g.p1->isAI = false;
            g.p2->isAI = true;
            vr.check(g.controllerFor(g.p1).isHuman() && !g.controllerFor(g.p2).isHuman(),
                     "arch controller: human vs AI controller dispatch");
            vr.check(std::string(g.controllerFor(g.p1).controllerName()) == "human-console"
                     && std::string(g.controllerFor(g.p2).controllerName()) == "ai-heuristic",
                     "arch controller: controller names");
            // 三档难度弃牌选择：休闲/标准走基础保留价值，高手走协同估值
            g.p1->handCards.clear();
            Card a = takeCardMatching(g, [](const Card& card) { return card.type == CARD_SHA; });
            Card b = takeCardMatching(g, [](const Card& card) { return card.type == CARD_TAO; });
            Card c = takeCardMatching(g, [](const Card& card) { return card.type == CARD_SHAN; });
            g.p1->gainCard(a, true); g.p1->gainCard(b, true); g.p1->gainCard(c, true);
            g.p1->isAI = true;
            g.p1->aiDifficulty = AI_CASUAL;
            int dc = g.controllerFor(g.p1).decideDiscard(g, g.p1);
            g.p1->aiDifficulty = AI_TACTICAL;
            int dt = g.controllerFor(g.p1).decideDiscard(g, g.p1);
            vr.check(dc == 0 && dt == 0, "arch controller: discard decision picks lowest-value card (sha) in both tiers");
            vr.check(g.aiPickDiscardIndexBasic(g.p1, false) == 0 && g.aiPickDiscardIndexBasic(g.p1, true) == 0,
                     "arch controller: basic discard picks sha (lowest keep value)");
        }
        // SGS_SNAPSHOT 5 aiDifficulty 序列化 / 版本拒绝
        {
            Game g(0x5A05);
            g.p1->aiDifficulty = AI_CASUAL;
            g.p2->aiDifficulty = AI_STANDARD;
            string snap = g.saveSnapshot();
            vr.check(snap.compare(0, 15, "SGS_SNAPSHOT 5\n") == 0, "arch snapshot5: header is SGS_SNAPSHOT 5");
            vr.check(snap.find(" aiDifficulty=0\n") != string::npos && snap.find(" aiDifficulty=1\n") != string::npos,
                     "arch snapshot5: pflags persists aiDifficulty 0/1");
            Game g2(0);
            string serr;
            vr.check(g2.loadSnapshot(snap, &serr), "arch snapshot5: loads: " + serr);
            vr.check(g2.p1->aiDifficulty == AI_CASUAL && g2.p2->aiDifficulty == AI_STANDARD,
                     "arch snapshot5: aiDifficulty restored");
            vr.check(g2.saveSnapshot() == snap, "arch snapshot5: round-trip byte-identical");
            const char* badV[] = { "4", "99" };
            for (int i = 0; i < 2; ++i) {
                Game tv(0);
                string verr;
                vr.check(!tv.loadSnapshot(snapshotSetVersion(snap, badV[i]), &verr),
                         string("arch snapshot5: rejects SGS_SNAPSHOT ") + badV[i]);
                vr.check(verr.find(string("unsupported snapshot version: ") + badV[i]) != string::npos,
                         string("arch snapshot5: version error for ") + badV[i] + ": " + verr);
            }
            Game t3(0);
            string e3;
            vr.check(!t3.loadSnapshot(snapshotReplaceField(snap, "pflags", "aiDifficulty", "3"), &e3)
                     && e3.find("aiDifficulty out of range") != string::npos,
                     "arch snapshot5: rejects aiDifficulty=3");
        }
    }

    // ==================== 6) ScopedSilentOutput / EventSink 静默输出 ====================
    {
        vr.check(!isOutputSilent(), "arch silent: output not silent by default");
        {
            ScopedSilentOutput s;
            vr.check(isOutputSilent(), "arch silent: isOutputSilent() true inside scope");
            {
                ScopedSilentOutput s2;
                vr.check(isOutputSilent(), "arch silent: nested silent stays silent");
            }
            vr.check(isOutputSilent(), "arch silent: outer scope still silent after inner ends");
            std::cout << "should-be-discarded";
        }
        vr.check(!isOutputSilent(), "arch silent: isOutputSilent() false after scope");
        {
            ScopedCoutCapture cap;
            std::cout << "captured-text";
            vr.check(cap.text() == "captured-text", "arch silent: ScopedCoutCapture still captures after silent scope");
        }
        {
            ScopedCoutCapture cap;
            ConsoleEventSink cs;
            NullEventSink ns;
            cs.emit("event-ok");
            ns.emit("event-dropped");
            vr.check(cap.text() == "event-ok", "arch sink: ConsoleEventSink emits, NullEventSink drops");
        }
        // 静默模拟下 5 模式不变量与行为稳定
        for (int m = 0; m < ModeRegistry::count(); ++m) {
            bool ok = true;
            string err;
            uint64_t seed = deriveSeed(0x51E140ULL, (uint64_t)(m + 1));
            {
                ScopedSilentOutput silent;
                try {
                    Game game(seed);
                    game.modePreset = true;
                    game.setMode(ModeRegistry::get(m));
                    game.forceAllAI = true;
                    game.p1->isAI = true;
                    game.p2->isAI = true;
                    game.run();
                    if (!game.validateInvariants(&err)) ok = false;
                } catch (const std::exception& e) {
                    ok = false; err = e.what();
                }
            }
            vr.check(ok && !isOutputSilent(), std::string("arch silent: silent AI game ok and restored (") + modeKey(m) + ") " + err);
        }
    }
}
