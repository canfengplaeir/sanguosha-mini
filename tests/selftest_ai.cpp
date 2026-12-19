// ==================== 自检系统 sgs_selftest · AI 策略专项套件（v1.2.13 / v1.3.0） ====================
#include "selftest_common.h"
#include <cmath>

void runVerifyAi(VerifyResult& vr) {
    { // (1) 【方天画戟】多人模式 vs 1v1 动态估值与保留价值对比
        Game g1(0xA101);
        g1.p1->isAI = true;
        g1.p2->isAI = true;
        g1.p1->handCards.clear();
        g1.p2->handCards.clear();
        Card sha = takeCardMatching(g1, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_NONE; });
        Card jiu = takeCardMatching(g1, [](const Card& c) { return c.type == CARD_JIU; });
        Card fsha = takeCardMatching(g1, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_FIRE; });
        vr.check(sha.uid > 0 && jiu.uid > 0 && fsha.uid > 0, "v1213 fangtian: setup cards found");
        g1.p1->gainCard(sha, true);
        int s1v1 = weaponScoreForAI(g1.p1, g1.p2, CARD_FANGTIAN, 1);
        int sMulti2 = weaponScoreForAI(g1.p1, g1.p2, CARD_FANGTIAN, 2);
        int sMulti3 = weaponScoreForAI(g1.p1, g1.p2, CARD_FANGTIAN, 3);
        vr.check(sMulti2 > s1v1 + 20, "v1213 fangtian: multi-enemy(2) score much higher than 1v1 (" + to_string(sMulti2) + " vs " + to_string(s1v1) + ")");
        vr.check(sMulti3 > sMulti2, "v1213 fangtian: multi-enemy(3) score > multi-enemy(2)");
        g1.p1->gainCard(jiu, true);
        int sMultiJiu = weaponScoreForAI(g1.p1, g1.p2, CARD_FANGTIAN, 2);
        vr.check(sMultiJiu > sMulti2, "v1213 fangtian: Jiu synergy boosts multiplayer Fangtian score");
        // 2v2 实际多人模式下 weaponScoreVsEnemies 与 aiKeepValue 同步提高
        Game g2(0xA102);
        g2.modePreset = true;
        g2.setMode(ModeRegistry::get(2)); // 2v2
        {
            ScopedCoutCapture cap;
            g2.setupTeamSeats();
        }
        g2.p1->isAI = true;
        g2.p1->handCards.clear();
        Card f2 = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_FIRE; });
        g2.p1->gainCard(f2, true);
        int teamScore = g2.weaponScoreVsEnemies(g2.p1, CARD_FANGTIAN);
        int teamKeep = g2.aiKeepValue(g2.p1, CARD_FANGTIAN);
        int duelKeep = g1.aiKeepValue(g1.p1, CARD_FANGTIAN);
        vr.check(teamScore > s1v1 + 25, "v1213 fangtian: 2v2 weaponScoreVsEnemies reflects multi-target + elem Sha (" + to_string(teamScore) + ")");
        vr.check(teamKeep > duelKeep && teamKeep >= 58, "v1213 fangtian: 2v2 aiKeepValue protects Fangtian (" + to_string(teamKeep) + " vs " + to_string(duelKeep) + ")");
    }
    { // (2a) 【白银狮子】受伤换装回血：残血装备白银狮子持新防具时果断顶替回 1 血
        Game g(0xA103);
        g.p1->isAI = true;
        g.p2->isAI = true;
        g.p1->handCards.clear();
        g.p2->handCards.clear();
        g.p1->hp = 1;
        g.p1->maxHp = 4;
        Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
        Card bg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAGUA_ZHEN; });
        vr.check(by.uid > 0 && bg.uid > 0, "v1213 baiyin swap: setup cards found");
        g.p1->armor = by;
        g.p1->gainCard(bg, true);
        g.currentTurnPlayer = g.p1;
        {
            ScopedCoutCapture cap;
            g.aiPlayPhase(g.p1, g.p2);
        }
        vr.check(g.p1->hp == 2, "v1213 baiyin swap: injured AI replaces Baiyin Shi and heals 1 HP (hp=" + to_string(g.p1->hp) + ")");
        vr.check(g.p1->armorType() == CARD_BAGUA_ZHEN, "v1213 baiyin swap: new armor equipped");
        string err;
        vr.check(g.validateInvariants(&err), "v1213 baiyin swap invariants: " + err);
    }
    { // (2b) 孙尚香【枭姬】换装刷牌：已有同槽装备时顶替换牌摸 2 张，但残血不瞎顶关键防具
        Game g(0xA104);
        General* ssx = findGeneral(predXiaoji);
        vr.check(ssx != NULL, "v1213 xiaoji: Sun Shangxiang exists");
        if (ssx != NULL) {
            g.p1->setGeneral(ssx);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            Card w1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CIXIONG; });
            Card w2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HANBING_JIAN; });
            vr.check(w1.uid > 0 && w2.uid > 0, "v1213 xiaoji: weapons found");
            g.p1->weapon = w1;
            g.p1->gainCard(w2, true);
            g.p2->hp = 4;
            int drawnBefore = g.p1->totalDrawn;
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.aiPlayPhase(g.p1, g.p2);
            }
            vr.check(g.p1->weaponType() == CARD_HANBING_JIAN, "v1213 xiaoji: replaces existing weapon to trigger Xiaoji");
            vr.check(g.p1->totalDrawn >= drawnBefore + 2, "v1213 xiaoji: drew 2 cards from Xiaoji");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 xiaoji invariants: " + err);
        }
        // 残血关键防具保护：hp=1 穿八卦阵手握白银狮子时，不盲目顶掉关键防具
        Game g2(0xA105);
        if (ssx != NULL) {
            g2.p1->setGeneral(ssx);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            g2.p1->handCards.clear();
            g2.p2->handCards.clear();
            g2.p1->hp = 1;
            Card bg = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_BAGUA_ZHEN; });
            Card by = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
            g2.p1->armor = bg;
            g2.p1->gainCard(by, true);
            g2.currentTurnPlayer = g2.p1;
            {
                ScopedCoutCapture cap;
                g2.aiPlayPhase(g2.p1, g2.p2);
            }
            vr.check(g2.p1->armorType() == CARD_BAGUA_ZHEN, "v1213 xiaoji low-hp: keeps key defense armor Bagua at 1 HP");
            string err;
            vr.check(g2.validateInvariants(&err), "v1213 xiaoji low-hp invariants: " + err);
        }
    }
    { // (2c) 陆逊【连营】最后一张手牌为装备牌：装备上场触发连营摸 1 张
        Game g(0xA106);
        General* lx = findGeneral(predLianying);
        vr.check(lx != NULL, "v1213 lianying: Lu Xun exists");
        if (lx != NULL) {
            g.p1->setGeneral(lx);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            Card w1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CIXIONG; });
            Card w2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HANBING_JIAN; });
            vr.check(w1.uid > 0 && w2.uid > 0, "v1213 lianying: weapons found");
            g.p1->weapon = w1;
            g.p1->gainCard(w2, true); // 仅剩 1 张手牌且为装备牌
            g.p2->hp = 1; // 寒冰剑常规分因 opp->hp<=1 被扣，但连营清手加权仍让陆逊清手过牌（先确保寒冰剑基础分+25 > 雌雄）
            // 调整 p2->hp=4 使寒冰剑基础分正常(10+20+25=55 > 30)
            g.p2->hp = 4;
            int drawnBefore = g.p1->totalDrawn;
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.aiPlayPhase(g.p1, g.p2);
            }
            vr.check(g.p1->weaponType() == CARD_HANBING_JIAN, "v1213 lianying: equips last-hand weapon to clear hand");
            vr.check(g.p1->totalDrawn >= drawnBefore + 1, "v1213 lianying: triggered Lianying draw");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 lianying invariants: " + err);
        }
    }
    { // (2d) 【诸葛连弩】多杀保护：手有 ≥2 张杀且敌人在攻击范围内，不被其他武器轻易顶掉
        Game g(0xA107);
        g.p1->isAI = true;
        g.p2->isAI = true;
        g.p1->handCards.clear();
        g.p2->handCards.clear();
        Card ln = takeCardMatching(g, [](const Card& c) { return c.type == CARD_ZHUGE_LIANNU; });
        Card gd = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUDING_DAO; });
        Card s1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_NONE; });
        Card s2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_NONE; });
        vr.check(ln.uid > 0 && gd.uid > 0 && s1.uid > 0 && s2.uid > 0, "v1213 liannu protect: setup cards found");
        g.p1->weapon = ln;
        g.p1->gainCard(gd, true);
        g.p1->gainCard(s1, true);
        g.p1->gainCard(s2, true);
        g.p2->hp = 4;
        g.currentTurnPlayer = g.p1;
        {
            ScopedCoutCapture cap;
            g.aiPlayPhase(g.p1, g.p2);
        }
        vr.check(g.p1->shaUsedCount >= 2, "v1213 liannu protect: kept Liannu long enough to fire 2+ Sha (used=" + to_string(g.p1->shaUsedCount) + ")");
        vr.check(g.p2->hp <= 2, "v1213 liannu protect: dealt multi-Sha damage (hp=" + to_string(g.p2->hp) + ")");
        string err;
        vr.check(g.validateInvariants(&err), "v1213 liannu protect invariants: " + err);
    }
    { // (3) 【酒】不浪费（白银狮子/仁王盾黑杀/明牌闪）与残血果断酒杀斩杀
        // (3a) 面对白银狮子（无青釭剑）：绝不空喝酒
        {
            Game g(0xA108);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
            Card jiu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JIU; });
            Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.red; });
            g.p2->armor = by;
            g.p2->hp = 2;
            g.p1->gainCard(jiu, true);
            g.p1->gainCard(sha, true);
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.aiPlayPhase(g.p1, g.p2);
            }
            vr.check(!g.p1->hasUsedJiu && g.p1->findCard(CARD_JIU) != -1,
                     "v1213 jiu vs baiyin: does not waste Jiu against Baiyin Shi without Qinggang");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 jiu vs baiyin invariants: " + err);
        }
        // (3b) 面对仁王盾仅有黑杀：无有效杀，绝不空喝酒
        {
            Game g(0xA109);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            Card rw = takeCardMatching(g, [](const Card& c) { return c.type == CARD_RENWANG_DUN; });
            Card jiu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JIU; });
            Card bsha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && !c.red; });
            g.p2->armor = rw;
            g.p2->hp = 2;
            g.p1->gainCard(jiu, true);
            g.p1->gainCard(bsha, true);
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.aiPlayPhase(g.p1, g.p2);
            }
            vr.check(!g.p1->hasUsedJiu && g.p1->findCard(CARD_JIU) != -1,
                     "v1213 jiu vs renwang: does not waste Jiu with only black Sha");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 jiu vs renwang invariants: " + err);
        }
        // (3c) 明牌确知对手有【闪】且我方无破闪手段：不盲目喝酒
        {
            Game g(0xA10A);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            Card jiu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JIU; });
            Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.red; });
            Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            g.p1->gainCard(jiu, true);
            g.p1->gainCard(sha, true);
            g.p2->gainCard(shan, true);
            g.noteKnownCard(g.p1, g.p2, shan);
            g.p2->hp = 4;
            g.currentTurnPlayer = g.p1;
            bool drank = false;
            {
                ScopedCoutCapture cap;
                drank = g.aiTryJiuSha(g.p1, g.p2, g.estimateDodgeVs(g.p1, g.p2), 0);
            }
            vr.check(!drank && !g.p1->hasUsedJiu,
                     "v1213 jiu vs known shan: holds Jiu when target has known Shan and no Shan-break");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 jiu vs known shan invariants: " + err);
        }
        // (3d) 面对可命中残血目标：果断喝酒斩杀
        {
            Game g(0xA10B);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            Card jiu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JIU; });
            Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.red; });
            g.p1->gainCard(jiu, true);
            g.p1->gainCard(sha, true);
            g.p2->hp = 2; // 空手 2 血：酒杀直接斩杀
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.aiPlayPhase(g.p1, g.p2);
            }
            vr.check(g.p1->hasUsedJiu && g.p2->isDead,
                     "v1213 jiu lethal: drinks Jiu and kills 2-HP empty-hand target");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 jiu lethal invariants: " + err);
        }
    }
    { // (4) 【无懈可击】留牌防自身判定区乐不思蜀、判定阶段自保、濒死 AOE 救友方、敌方中乐不帮无懈
        // (4a) 判定区挂乐且仅剩 1 张无懈：面对非关键过河拆桥/非致命南蛮保留最后一张无懈，随后在自己判定阶段挡乐
        {
            Game g(0xA10C);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            g.p1->hp = 4;
            Card lb = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
            Card wx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            Card s1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            g.p1->judgeArea.push_back(lb);
            g.p1->gainCard(wx, true);
            g.p1->gainCard(s1, true);
            g.currentTurnPlayer = g.p2;
            bool negGuohe = true, negNanman = true;
            {
                ScopedCoutCapture cap;
                negGuohe = g.resolveWuxie(g.p1, CARD_GUOHECHAIQIAO);
                negNanman = g.resolveWuxie(g.p1, CARD_NANMANRUQIN);
            }
            vr.check(!negGuohe && !negNanman && g.p1->findCard(CARD_WUXIE) != -1,
                     "v1213 wuxie hold: saves last Wuxie for own Lebusishu against non-critical Guohe/Nanman");
            // 轮到 p1 自己判定阶段：果断打出留存的无懈挡掉乐不思蜀
            g.currentTurnPlayer = g.p1;
            g.skipPlayPhase = false;
            {
                ScopedCoutCapture cap;
                g.judgePhase(g.p1, g.p2);
            }
            vr.check(!g.skipPlayPhase && g.p1->judgeArea.empty() && g.p1->findCard(CARD_WUXIE) == -1,
                     "v1213 wuxie own judge: uses saved Wuxie during own judgePhase to negate Lebusishu");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 wuxie hold+judge invariants: " + err);
        }
        // (4b) 2v2 濒死 AOE 救友方 & 敌方中乐绝不帮无懈 + 反无懈压制
        {
            Game g(0xA10D);
            g.modePreset = true;
            g.setMode(ModeRegistry::get(2)); // 2v2: seat 0/3 blue, seat 1/2 red
            {
                ScopedCoutCapture cap;
                g.setupTeamSeats();
            }
            for (int i = 0; i < 4; ++i) { g.seatAt(i)->isAI = true; g.seatAt(i)->handCards.clear(); }
            Player* me = g.seatAt(0);
            Player* enemy = g.seatAt(1);
            Player* ally = g.seatAt(3);
            Card lb = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
            Card wx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            me->judgeArea.push_back(lb); // 即使自己挂着乐，友方濒死 AOE 也必救
            me->gainCard(wx, true);
            ally->hp = 1; // 友方 1 血空手面临南蛮入侵
            g.currentTurnPlayer = enemy;
            bool saved = false;
            {
                ScopedCoutCapture cap;
                saved = g.resolveWuxie(ally, CARD_NANMANRUQIN);
            }
            vr.check(saved && me->findCard(CARD_WUXIE) == -1,
                     "v1213 wuxie rescue: spends Wuxie to save dying ally from Nanman");
            // 敌方被贴乐不思蜀：绝不帮敌方无懈；敌方自己用无懈挡乐时，我方（无自身乐威胁）反无懈压制
            Card wx2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            Card lb2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
            me->judgeArea.clear();
            g.discardPile.push_back(lb);
            me->gainCard(wx2, true);
            enemy->judgeArea.push_back(lb2);
            g.currentTurnPlayer = enemy;
            bool helpEnemy = true, counterEnemy = false;
            {
                ScopedCoutCapture cap;
                helpEnemy = g.aiShouldUseWuxie(me, enemy, CARD_LEBUSISHU, false);
                counterEnemy = g.aiShouldUseWuxie(me, enemy, CARD_LEBUSISHU, true);
            }
            vr.check(!helpEnemy, "v1213 wuxie enemy judge: never negates enemy Lebusishu");
            vr.check(counterEnemy, "v1213 wuxie enemy judge: counter-Wuxies enemy defense of Lebusishu");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 wuxie team invariants: " + err);
        }
    }
    { // (5) 明牌【火攻】必中决策 vs 花色单一无明牌不盲放
        // (5a) 明牌确知目标有黑桃牌且自己有低价值黑桃牌：火攻 100% 必中并命中造成伤害
        {
            Game g(0xA10E);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            Card hg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HUOGONG; });
            // 用非主动打出的低价值黑桃牌（闪电，无无懈不会挂）作为同花色可弃牌，确保 aiPlayPhase 直接打火攻
            Card spLow = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHANDIAN; });
            Card spTarget = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
            vr.check(hg.uid > 0 && spLow.uid > 0 && spTarget.uid > 0, "v1213 known huogong: setup cards found");
            g.p1->gainCard(hg, true);
            g.p1->gainCard(spLow, true);
            g.p2->gainCard(spTarget, true);
            g.noteKnownCard(g.p1, g.p2, spTarget);
            g.p2->hp = 4;
            int matched = 0, poolTotal = 0;
            vr.check(g.aiHuogongKnownSuit(g.p1, g.p2) == SUIT_SPADE, "v1213 known huogong: detects guaranteed spade suit");
            vr.check(g.estimateHuogong(g.p1, g.p2, matched, poolTotal) == 100, "v1213 known huogong: estimateHuogong == 100%");
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.aiPlayPhase(g.p1, g.p2);
            }
            vr.check(g.p2->hp == 3 && g.p1->findCard(CARD_HUOGONG) == -1,
                     "v1213 known huogong: fires guaranteed Huogong and deals 1 fire damage (hp=" + to_string(g.p2->hp) + ")");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 known huogong invariants: " + err);
        }
        // (5b) 同配置但目标手牌未明牌、自己花色单一且非斩杀：降低盲目空放，保留火攻
        {
            Game g(0xA10F);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p1->handCards.clear();
            g.p2->handCards.clear();
            Card hg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HUOGONG; });
            Card spLow = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHANDIAN; });
            Card heartTarget = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_SHAN; });
            g.p1->gainCard(hg, true);
            g.p1->gainCard(spLow, true);
            g.p2->gainCard(heartTarget, true); // 不调用 noteKnownCard（未知花色）
            g.p2->hp = 4;
            vr.check(g.aiHuogongKnownSuit(g.p1, g.p2) == -1, "v1213 blind huogong: no known suit");
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.aiPlayPhase(g.p1, g.p2);
            }
            vr.check(g.p2->hp == 4 && g.p1->findCard(CARD_HUOGONG) != -1,
                     "v1213 blind huogong: holds Huogong when single-suit and unknown target hand");
            string err;
            vr.check(g.validateInvariants(&err), "v1213 blind huogong invariants: " + err);
        }
    }
    { // (6) 身份局内奸精细控场（反贼势大保主打跳反 → 主忠占优转压忠臣 → 1v1 单挑全力杀主）与日志零泄密复检
        Game g(0xA110);
        setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
        g.omniscientAI = false; // 严格公开信息视角
        Player* lord = g.seatAt(0);
        Player* loyal = g.seatAt(1);
        Player* reb1 = g.seatAt(2);
        Player* reb2 = g.seatAt(3);
        Player* ren = g.seatAt(4);
        // 阶段一：5 人全活，主公危急（hp=2），两名反贼已跳反、一名忠臣已表忠
        lord->hp = 2;
        loyal->hp = 3; loyal->lordStance = 20;
        reb1->hp = 4;  reb1->lordStance = -30;
        reb2->hp = 4;  reb2->lordStance = -25;
        ren->hp = 4;   ren->lordStance = 0;
        vr.check(g.aiHostility(ren, lord) < 0 && g.aiIsAlly(ren, lord),
                 "v1213 renegade stage1: protects endangered Lord while 3+ alive");
        vr.check(g.aiHostility(ren, reb1) == 100 && g.aiHostility(ren, loyal) == 20,
                 "v1213 renegade stage1: high hostility on exposed rebel, restrained on loyalist");
        // 给内奸挂长武器确保全场在杀范围内，验证主攻目标优先压制跳反者
        Card qilin = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QILIN; });
        Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
        ren->weapon = qilin;
        ren->gainCard(tao, true);
        Player* picked1 = g.aiPickTarget(ren, CARD_SHA);
        vr.check(picked1 == reb1 || picked1 == reb2,
                 "v1213 renegade stage1: targets exposed rebel rather than Lord/loyalist");
        // 主公濒死时，内奸出桃保主（防止反贼直接获胜）
        lord->hp = 0;
        g.currentTurnPlayer = reb1;
        {
            ScopedCoutCapture cap;
            g.resolveDyingState(lord);
        }
        vr.check(!lord->isDead && lord->hp == 1 && ren->findCard(CARD_TAO) == -1,
                 "v1213 renegade stage1: rescues dying Lord with Peach");
        // 阶段二：两名反贼已阵亡（身份公开揭示），场上剩主+忠+内（主忠占优）→ 内奸转压已表忠者
        reb1->isDead = true; reb1->hp = 0;
        reb2->isDead = true; reb2->hp = 0;
        lord->hp = 4;
        loyal->hp = 4;
        vr.check(g.aiHostility(ren, lord) < 0, "v1213 renegade stage2: still keeps Lord alive while loyalist alive");
        vr.check(g.aiHostility(ren, loyal) == 100, "v1213 renegade stage2: switches to high hostility against exposed loyalist");
        vr.check(g.aiPickTarget(ren, CARD_SHA) == loyal, "v1213 renegade stage2: picks loyalist as Sha target");
        // 阶段三：忠臣阵亡，进入主公 vs 内奸单挑残局 → 内奸全力集火主公，且主公濒死不再救桃
        loyal->isDead = true; loyal->hp = 0;
        vr.check(g.aiHostility(ren, lord) == 100 && g.aiIsFoe(ren, lord),
                 "v1213 renegade stage3: turns hostile against Lord in 1v1 endgame");
        vr.check(g.aiPickTarget(ren, CARD_SHA) == lord,
                 "v1213 renegade stage3: picks Lord as Sha target in 1v1 endgame");
        Card tao2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
        ren->gainCard(tao2, true);
        lord->hp = 0;
        g.currentTurnPlayer = ren;
        {
            ScopedCoutCapture cap;
            g.resolveDyingState(lord);
        }
        vr.check(lord->isDead && ren->findCard(CARD_TAO) != -1,
                 "v1213 renegade stage3: does not rescue Lord in 1v1 endgame");
        string err;
        vr.check(g.validateInvariants(&err), "v1213 renegade invariants: " + err);

        // 身份局 5 人与 8 人全 AI 对局日志零泄密复检（结算面板前严禁出现隐藏身份/阵营词）
        const char* forbidden[] = { "队友", "敌方", "敌人", "忠臣", "反贼", "内奸", "同阵营", "盟友", "己方" };
        for (int mi = 3; mi <= 4; ++mi) {
            string transcript, rerr;
            bool ok = runGameCaptured(20261230ULL + (uint64_t)mi, mi, false, transcript, rerr);
            vr.check(ok, string("v1213 identity log run ok (") + modeKey(mi) + "): " + rerr);
            size_t endPos = transcript.find("本 局 结 算");
            vr.check(endPos != string::npos, string("v1213 identity log has settlement (") + modeKey(mi) + ")");
            string pre = (endPos == string::npos) ? transcript : transcript.substr(0, endPos);
            bool leaked = false;
            string hitWord;
            for (size_t fi = 0; fi < sizeof(forbidden) / sizeof(forbidden[0]); ++fi) {
                if (pre.find(forbidden[fi]) != string::npos) { leaked = true; hitWord = forbidden[fi]; break; }
            }
            vr.check(!leaked, string("v1213 identity log zero leak (") + modeKey(mi) + ")" + (leaked ? (" hit=" + hitWord) : ""));
        }
    }

    // ==================== v1.3.0 AI 算法跃升专项回归套件 ====================
    { // (7) 华佗【急救】非透视测试：同公开局面全黑手牌 vs 全红手牌，概率估算、目标选择与输出完全一致
        General* ht = findGeneral([](General* g) { return g->isJijiu(); });
        vr.check(ht != NULL, "v130 jijiu: Hua Tuo exists");
        if (ht != NULL) {
            auto runHuaTuoCase = [&](bool giveRed, int& outProb, int& outPickedSeat, string& outLog) {
                Game g(0x13001);
                g.modePreset = true;
                g.setMode(ModeRegistry::get(2)); // 2v2：seat 0/3 蓝队，seat 1/2 红队
                { ScopedCoutCapture cap; g.setupTeamSeats(); }
                for (int i = 0; i < 4; ++i) { g.seatAt(i)->isAI = true; g.seatAt(i)->handCards.clear(); }
                Player* me = g.seatAt(0);
                Player* e1 = g.seatAt(1);
                Player* e2 = g.seatAt(2);
                e1->setGeneral(ht);
                e1->hp = 2; e2->hp = 2;
                // 公开手牌张数均为 2，仅改变 e1 的隐藏手牌颜色（全红 vs 全黑）
                Card c1 = takeCardMatching(g, [&](const Card& c) { return c.red == giveRed && c.type == CARD_SHA; });
                Card c2 = takeCardMatching(g, [&](const Card& c) { return c.red == giveRed && c.type == CARD_SHA; });
                Card e2c1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                Card e2c2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                Card qilin = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QILIN; });
                me->weapon = qilin;
                e1->gainCard(c1, true); e1->gainCard(c2, true);
                e2->gainCard(e2c1, true); e2->gainCard(e2c2, true);
                g.currentTurnPlayer = me;
                outProb = g.estimateRedCardProb(me, e1);
                Player* picked = g.aiPickTarget(me, CARD_SHA);
                outPickedSeat = (picked != NULL) ? picked->seat : -1;
                {
                    ScopedCoutCapture cap;
                    g.aiPlayPhase(me, e1); // 无手牌可执行，仅打印出牌阶段决策与提示
                    outLog = cap.text();
                }
            };
            int pBlack = -1, pRed = -1;
            int pickBlack = -1, pickRed = -1;
            string logBlack, logRed;
            runHuaTuoCase(false, pBlack, pickBlack, logBlack);
            runHuaTuoCase(true, pRed, pickRed, logRed);
            vr.check(pBlack == pRed && pBlack >= 50 && pBlack < 100,
                     "v130 jijiu non-peeking: hidden black vs hidden red gives identical estimateRedCardProb ("
                     + to_string(pBlack) + " vs " + to_string(pRed) + ")");
            vr.check((pickBlack > 0 && pickBlack == pickRed),
                     "v130 jijiu non-peeking: target selection identical regardless of hidden hand color");
            vr.check(logBlack == logRed,
                     "v130 jijiu non-peeking: aiPlayPhase log byte-identical for hidden black vs red hand");

            // 装备红装或明牌红牌 → estimateRedCardProb == 100；全明牌黑牌 → 0
            Game g2(0x13002);
            g2.p1->isAI = true; g2.p2->isAI = true;
            g2.p1->handCards.clear(); g2.p2->handCards.clear();
            g2.p2->setGeneral(ht);
            Card redEq = takeCardMatching(g2, [](const Card& c) { return isWeaponCard(c.type) && c.red; });
            vr.check(redEq.uid > 0, "v130 jijiu: red weapon found");
            g2.p2->weapon = redEq;
            vr.check(g2.estimateRedCardProb(g2.p1, g2.p2) == 100,
                     "v130 jijiu: red equipment guarantees estimateRedCardProb == 100");
            g2.p2->weapon.reset();
            g2.discardPile.push_back(redEq);
            Card redHand = takeCardMatching(g2, [](const Card& c) { return c.red && c.type == CARD_SHA; });
            g2.p2->gainCard(redHand, true);
            g2.noteKnownCard(g2.p1, g2.p2, redHand);
            vr.check(g2.estimateRedCardProb(g2.p1, g2.p2) == 100,
                     "v130 jijiu: known red hand card guarantees estimateRedCardProb == 100");
            g2.p2->takeHandCardAt(0, true);
            Card blkHand = takeCardMatching(g2, [](const Card& c) { return !c.red && c.type == CARD_SHA; });
            g2.p2->gainCard(blkHand, true);
            g2.noteKnownCard(g2.p1, g2.p2, blkHand);
            vr.check(g2.estimateRedCardProb(g2.p1, g2.p2) == 0,
                     "v130 jijiu: all-known black hand yields estimateRedCardProb == 0");
            string err;
            vr.check(g2.validateInvariants(&err), "v130 jijiu invariants: " + err);
        }
    }
    { // (8) 溢出防弃安全测试：多人局不误伤残血友方 & 1血0杀溢出不自杀决斗
        // (8a) 2v2 友方 1 血空手、敌方满血满手（且装备藤甲或高响应），己方手牌溢出含南蛮/万箭 → 不乱放 AOE 震死友方
        {
            Game g(0x13003);
            g.modePreset = true;
            g.setMode(ModeRegistry::get(2)); // 2v2
            { ScopedCoutCapture cap; g.setupTeamSeats(); }
            for (int i = 0; i < 4; ++i) { g.seatAt(i)->isAI = true; g.seatAt(i)->handCards.clear(); }
            Player* me = g.seatAt(0);
            Player* e1 = g.seatAt(1);
            Player* e2 = g.seatAt(2);
            Player* ally = g.seatAt(3);
            me->hp = 2; me->maxHp = 4; // handLimit = 2
            ally->hp = 1; ally->maxHp = 4; // 1 血空手友方
            e1->hp = 4; e2->hp = 4;
            Card tj = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
            e1->armor = tj; // 敌方 1 穿藤甲免疫南蛮/万箭
            for (int k = 0; k < 5; ++k) {
                Card c = takeCardMatching(g, [](const Card& x) { return x.type == CARD_SHA || x.type == CARD_SHAN; });
                if (c.uid > 0) e2->gainCard(c, true);
            }
            Card nm = takeCardMatching(g, [](const Card& c) { return c.type == CARD_NANMANRUQIN; });
            Card wj = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WANJIANQIFA; });
            Card s1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            Card s2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            me->gainCard(nm, true); me->gainCard(wj, true); me->gainCard(s1, true); me->gainCard(s2, true); // 4 > 2 溢出
            vr.check(g.teamAoeValue(me, CARD_NANMANRUQIN) < 0.0 && g.teamAoeValue(me, CARD_WANJIANQIFA) < 0.0,
                     "v130 overflow AOE: setup has negative teamAoeValue");
            g.currentTurnPlayer = me;
            { ScopedCoutCapture cap; g.aiPlayPhase(me, e1); }
            vr.check(!ally->isDead && ally->hp == 1, "v130 overflow AOE: does not kill 1-HP ally to avoid discard");
            vr.check(me->findCard(CARD_NANMANRUQIN) != -1 && me->findCard(CARD_WANJIANQIFA) != -1,
                     "v130 overflow AOE: holds negative-EV Nanman and Wanjian even when hand overflows");
            string err;
            vr.check(g.validateInvariants(&err), "v130 overflow AOE invariants: " + err);
        }
        // (8b) 1v1 残血（hp=1）0 杀溢出握有【决斗】面对满手对手 → 不自杀决斗
        {
            Game g(0x13004);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            g.p1->hp = 1; g.p1->maxHp = 4; // handLimit = 1
            g.p2->hp = 4; g.p2->maxHp = 4;
            Card duel = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JU_DUEL; });
            Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            g.p1->gainCard(duel, true); g.p1->gainCard(shan, true); // 2 > 1 溢出，0 杀
            for (int k = 0; k < 4; ++k) {
                Card c = takeCardMatching(g, [](const Card& x) { return x.type == CARD_SHA; });
                if (c.uid > 0) g.p2->gainCard(c, true);
            }
            g.currentTurnPlayer = g.p1;
            { ScopedCoutCapture cap; g.aiPlayPhase(g.p1, g.p2); }
            vr.check(!g.p1->isDead && g.p1->hp == 1 && g.p1->findCard(CARD_JU_DUEL) != -1,
                     "v130 overflow duel: 1-HP 0-Sha AI does not suicide-Duel on hand overflow");
            string err;
            vr.check(g.validateInvariants(&err), "v130 overflow duel invariants: " + err);
        }
    }
    { // (9) 多人局【五谷丰登】评估：敌众我寡（1 友 vs 3 敌）且健康不溢出时不白开五谷
        Game g(0x13005);
        setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
        g.omniscientAI = false;
        Player* lord = g.seatAt(0);
        g.seatAt(1)->isDead = true; g.seatAt(1)->hp = 0; // 忠臣阵亡
        g.seatAt(2)->lordStance = -30;
        g.seatAt(3)->lordStance = -30;
        g.seatAt(4)->lordStance = -25; // 3 名高敌意对手存活，1 vs 3
        lord->hp = 4;
        Card wugu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUGU; });
        Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
        lord->gainCard(wugu, true); lord->gainCard(shan, true); // 2 <= 4 不溢出
        vr.check(g.aiWuguScore(lord, false) == 0, "v130 wugu: aiWuguScore == 0 when outnumbered 1v3 and healthy");
        g.currentTurnPlayer = lord;
        { ScopedCoutCapture cap; g.aiPlayPhase(lord, g.seatAt(2)); }
        vr.check(lord->findCard(CARD_WUGU) != -1, "v130 wugu: holds Wugu when outnumbered 1v3");
        string err;
        vr.check(g.validateInvariants(&err), "v130 wugu invariants: " + err);
    }
    { // (10) 延时锦囊叠加测试：敌人判定区已有【闪电】时，AI 仍正常贴【乐不思蜀】/【兵粮寸断】与大乔【国色】
        Game g(0x13006);
        g.p1->isAI = true; g.p2->isAI = true;
        g.p1->handCards.clear(); g.p2->handCards.clear();
        Card sd = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
        Card lb = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
        Card bl = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BINGLIANGCUNDUAN; });
        Card p2c = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
        g.p2->judgeArea.push_back(sd);
        g.p2->gainCard(p2c, true);
        g.p1->gainCard(lb, true);
        g.p1->gainCard(bl, true);
        g.currentTurnPlayer = g.p1;
        { ScopedCoutCapture cap; g.aiPlayPhase(g.p1, g.p2); }
        vr.check(g.p2->hasJudgeCard(CARD_SHANDIAN) && g.p2->hasJudgeCard(CARD_LEBUSISHU) && g.p2->hasJudgeCard(CARD_BINGLIANGCUNDUAN),
                 "v130 delay stack: AI stacks Lebusishu and Bingliangcunduan onto target with Shandian");
        // 大乔【国色】同样允许叠加到已有【闪电】的目标
        Game g2(0x13007);
        General* dq = findGeneral([](General* gen) { return gen->hasGuose(); });
        vr.check(dq != NULL, "v130 guose stack: Da Qiao exists");
        if (dq != NULL) {
            g2.p1->setGeneral(dq);
            g2.p1->isAI = true; g2.p2->isAI = true;
            g2.p1->handCards.clear(); g2.p2->handCards.clear();
            Card sd2 = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_SHANDIAN; });
            Card dia = takeCardMatching(g2, [](const Card& c) { return c.suit == SUIT_DIAMOND && c.type == CARD_SHA; });
            Card p2c2 = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_SHAN; });
            vr.check(sd2.uid > 0 && dia.uid > 0 && p2c2.uid > 0, "v130 guose stack: setup cards found");
            g2.p1->shaUsedCount = 1; // 本回合已出过杀，使方块杀用于【国色】叠加贴乐
            g2.p2->judgeArea.push_back(sd2);
            g2.p2->gainCard(p2c2, true);
            g2.p1->gainCard(dia, true);
            g2.currentTurnPlayer = g2.p1;
            { ScopedCoutCapture cap; g2.aiPlayPhase(g2.p1, g2.p2); }
            vr.check(g2.p2->hasJudgeCard(CARD_SHANDIAN) && g2.p2->hasJudgeCard(CARD_LEBUSISHU),
                     "v130 guose stack: Da Qiao stacks Guose Lebusishu onto target with Shandian");
            string err;
            vr.check(g2.validateInvariants(&err), "v130 guose stack invariants: " + err);
        }
        string err;
        vr.check(g.validateInvariants(&err), "v130 delay stack invariants: " + err);
    }
    { // (11) 【桃】吃药时机优化：健康缺血优先白银狮子换装省桃 & 多人局有 1 血公开友方且不溢出时留 1 桃救人
        // (11a) hp=3/4 装备白银狮子，手握八卦阵 + 桃 → 优先换装回满并省下桃
        {
            Game g(0x13008);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            g.p1->hp = 3; g.p1->maxHp = 4;
            Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
            Card bg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAGUA_ZHEN; });
            Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            g.p1->armor = by;
            g.p1->gainCard(bg, true);
            g.p1->gainCard(tao, true);
            g.currentTurnPlayer = g.p1;
            { ScopedCoutCapture cap; g.aiPlayPhase(g.p1, g.p2); }
            vr.check(g.p1->hp == 4 && g.p1->armorType() == CARD_BAGUA_ZHEN && g.p1->findCard(CARD_TAO) != -1,
                     "v130 tao timing: swaps Baiyin Shi at hp=3/4 to heal and saves Peach");
            string err;
            vr.check(g.validateInvariants(&err), "v130 tao swap invariants: " + err);
        }
        // (11b) 2v2 多人局 hp=3/4 手握 1 桃（未溢出），友方 1 血濒危 → 保留 1 桃救人
        {
            Game g(0x13009);
            g.modePreset = true;
            g.setMode(ModeRegistry::get(2));
            { ScopedCoutCapture cap; g.setupTeamSeats(); }
            for (int i = 0; i < 4; ++i) { g.seatAt(i)->isAI = true; g.seatAt(i)->handCards.clear(); }
            Player* me = g.seatAt(0);
            Player* ally = g.seatAt(3);
            me->hp = 3; me->maxHp = 4;
            ally->hp = 1; ally->maxHp = 4;
            Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            me->gainCard(tao, true); me->gainCard(shan, true);
            g.currentTurnPlayer = me;
            { ScopedCoutCapture cap; g.aiPlayPhase(me, g.seatAt(1)); }
            vr.check(me->hp == 3 && me->findCard(CARD_TAO) != -1,
                     "v130 tao hold: healthy AI saves last Peach when public ally is at 1 HP");
            string err;
            vr.check(g.validateInvariants(&err), "v130 tao hold invariants: " + err);
        }
    }
    { // (12) 候选动作 EV 排序测试：无中生有先于装武器 / 孙权制衡先于出牌 / 过河拆仁王盾先于黑杀
        // (12a) 无中生有 + 雌雄双股剑，牌堆顶为青釭剑 + 闪（对手穿八卦阵）→ 先无中生有再直接装青釭剑
        {
            Game g(0x1300A);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            Card wz = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUZHONGSHENGYOU; });
            Card cx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CIXIONG; });
            Card qg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGGANG; });
            Card sh = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            Card bg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAGUA_ZHEN; });
            g.p2->armor = bg;
            g.p1->gainCard(cx, true);
            g.p1->gainCard(wz, true);
            g.drawPile.push_back(sh);
            g.drawPile.push_back(qg); // 牌堆顶两张：qg、sh
            g.currentTurnPlayer = g.p1;
            string log;
            { ScopedCoutCapture cap; g.aiPlayPhase(g.p1, g.p2); log = cap.text(); }
            size_t posWz = log.find("无中生有");
            size_t posEq = log.find("装备了");
            vr.check(posWz != string::npos && posEq != string::npos && posWz < posEq,
                     "v130 EV order: plays Wuzhongshengyou before equipping weapon");
            vr.check(g.p1->weaponType() == CARD_QINGGANG && g.p1->findCard(CARD_CIXIONG) != -1,
                     "v130 EV order: equips newly drawn Qinggang directly without wasting Cixiong");
            string err;
            vr.check(g.validateInvariants(&err), "v130 EV wuzhong invariants: " + err);
        }
        // (12b) 孙权手握废牌 + 受伤白银狮子 + 武器 → 先制衡回血过牌再决定装备/出牌
        {
            Game g(0x1300B);
            General* sq = findGeneral([](General* gen) { return gen->isZhiheng(); });
            vr.check(sq != NULL, "v130 EV zhiheng: Sun Quan exists");
            if (sq != NULL) {
                g.p1->setGeneral(sq);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                g.p1->hp = 3; g.p1->maxHp = 4;
                Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
                Card sd = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
                Card cx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CIXIONG; });
                g.p1->armor = by;
                g.p1->gainCard(sd, true);
                g.p1->gainCard(cx, true);
                g.currentTurnPlayer = g.p1;
                string log;
                { ScopedCoutCapture cap; g.aiPlayPhase(g.p1, g.p2); log = cap.text(); }
                size_t posZh = log.find("制衡");
                size_t posEq = log.find("装备了");
                vr.check(g.p1->zhihengUsed && g.p1->hp == 4,
                         "v130 EV zhiheng: Sun Quan triggers Zhiheng with injured Baiyin Shi and heals to 4");
                vr.check(posZh != string::npos && (posEq == string::npos || posZh < posEq),
                         "v130 EV zhiheng: Zhiheng executes before equipping/playing cards");
                string err;
                vr.check(g.validateInvariants(&err), "v130 EV zhiheng invariants: " + err);
            }
        }
        // (12c) 手持过河拆桥 + 黑杀，面对装备仁王盾的对手 → 先拆仁王盾再出黑杀命中
        {
            Game g(0x1300C);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            g.p2->hp = 4;
            Card rw = takeCardMatching(g, [](const Card& c) { return c.type == CARD_RENWANG_DUN; });
            Card gh = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
            Card bsha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && !c.red; });
            g.p2->armor = rw;
            g.p1->gainCard(bsha, true);
            g.p1->gainCard(gh, true);
            g.currentTurnPlayer = g.p1;
            string log;
            { ScopedCoutCapture cap; g.aiPlayPhase(g.p1, g.p2); log = cap.text(); }
            size_t posGh = log.find("过河拆桥");
            size_t posSha = log.find("杀】");
            vr.check(!g.p2->hasArmor() && g.p2->hp == 3,
                     "v130 EV break-then-strike: strips Renwang Dun then hits with black Sha (hp=" + to_string(g.p2->hp) + ")");
            vr.check(posGh != string::npos && posSha != string::npos && posGh < posSha,
                     "v130 EV break-then-strike: Guohe precedes Sha in execution log");
            string err;
            vr.check(g.validateInvariants(&err), "v130 EV break-then-strike invariants: " + err);
        }
    }
    { // (13) 精确贝叶斯 3 维身份信念测试（槽位消元 + 行为后验更新）
        // (13a/b/c/e) 5 人身份局
        {
            Game g(0x1300D);
            setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
            g.omniscientAI = false;
            Player* lord = g.seatAt(0);
            Player* loyal = g.seatAt(1);
            Player* reb1 = g.seatAt(2);
            Player* reb2 = g.seatAt(3);
            Player* ren = g.seatAt(4);
            // 忠臣自身视角：其余未知非主公 pLoyal == 0.0
            vector<RoleBelief> bLoyal = g.computeRoleBeliefs(loyal);
            vr.check(bLoyal.size() == 5
                     && bLoyal[2].loyal == 0.0 && bLoyal[3].loyal == 0.0 && bLoyal[4].loyal == 0.0
                     && fabs(bLoyal[2].rebel + bLoyal[2].renegade - 1.0) < 1e-9,
                     "v130 bayes 5p: loyalist view eliminates loyalist slot from all other non-lords");
            // 内奸自身视角：其余未知非主公 pRenegade == 0.0
            vector<RoleBelief> bRen = g.computeRoleBeliefs(ren);
            vr.check(bRen[1].renegade == 0.0 && bRen[2].renegade == 0.0 && bRen[3].renegade == 0.0
                     && fabs(bRen[1].loyal + bRen[1].rebel - 1.0) < 1e-9,
                     "v130 bayes 5p: renegade view eliminates renegade slot from all other non-lords");
            // 行为更新：攻击主公 → pRebel 显著上升；救主公 → pLoyal 显著上升
            vector<RoleBelief> bLord0 = g.computeRoleBeliefs(lord);
            reb1->lordStance = -20;
            loyal->lordStance = 20;
            vector<RoleBelief> bLord1 = g.computeRoleBeliefs(lord);
            vr.check(bLord1[2].rebel > bLord0[2].rebel + 0.20,
                     "v130 bayes 5p: attacking lord sharply raises pRebel");
            vr.check(bLord1[1].loyal > bLord0[1].loyal + 0.25,
                     "v130 bayes 5p: rescuing lord sharply raises pLoyal");
            // 2 名反贼阵亡：剩余存活未知角色 pRebel == 0.0，pLoyal + pRenegade == 1.0
            reb1->isDead = true; reb1->hp = 0;
            reb2->isDead = true; reb2->hp = 0;
            loyal->lordStance = 0; ren->lordStance = 0;
            vector<RoleBelief> bLordDead = g.computeRoleBeliefs(lord);
            vr.check(bLordDead[1].rebel == 0.0 && bLordDead[4].rebel == 0.0
                     && fabs(bLordDead[1].loyal + bLordDead[1].renegade - 1.0) < 1e-9
                     && fabs(bLordDead[4].loyal + bLordDead[4].renegade - 1.0) < 1e-9,
                     "v130 bayes 5p: after 2 dead rebels, all alive unknowns have pRebel == 0.0");
            string err;
            vr.check(g.validateInvariants(&err), "v130 bayes 5p invariants: " + err);
        }
        // (13d) 8 人身份局：2 名忠臣阵亡后，主公视角所有存活非主公 pLoyal == 0.0
        {
            Game g(0x1300E);
            setupIdentity8(g);
            g.omniscientAI = false;
            Player* lord = g.seatAt(0);
            g.seatAt(1)->isDead = true; g.seatAt(1)->hp = 0;
            g.seatAt(2)->isDead = true; g.seatAt(2)->hp = 0;
            vector<RoleBelief> b = g.computeRoleBeliefs(lord);
            bool allZeroLoyal = (b.size() == 8);
            for (int i = 3; i < 8; ++i) {
                if (b[i].loyal != 0.0 || fabs(b[i].rebel + b[i].renegade - 1.0) >= 1e-9) allZeroLoyal = false;
            }
            vr.check(allZeroLoyal, "v130 bayes 8p: after 2 dead loyalists, lord deduces pLoyal == 0.0 for all alive non-lords");
            vr.check(g.aiHostility(lord, g.seatAt(3)) > 0,
                     "v130 bayes 8p: lord treats remaining alive non-lords as hostile once all loyalists are dead");
            string err;
            vr.check(g.validateInvariants(&err), "v130 bayes 8p invariants: " + err);
        }
    }
    { // (14) 弃牌阶段手牌结构协同测试（连弩保多杀 / 残血保桃闪无懈 / 酒杀配对 / 庸肆白银狮子回血）
        // (14a) 装备连弩（hp=3）：保留 3 张杀，弃掉闪电和铁索
        {
            Game g(0x1300F);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            g.p1->hp = 3; g.p1->maxHp = 4;
            Card ln = takeCardMatching(g, [](const Card& c) { return c.type == CARD_ZHUGE_LIANNU; });
            Card s1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            Card s2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            Card s3 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            Card sd = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
            Card ts = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TIESUO; });
            g.p1->weapon = ln;
            g.p1->gainCard(sd, true); g.p1->gainCard(s1, true); g.p1->gainCard(ts, true);
            g.p1->gainCard(s2, true); g.p1->gainCard(s3, true);
            { ScopedCoutCapture cap; g.discardPhase(g.p1); }
            vr.check(g.p1->handCards.size() == 3 && g.p1->countCard(CARD_SHA) == 3,
                     "v130 discard synergy: Liannu retains all 3 Sha over junk cards");
            string err;
            vr.check(g.validateInvariants(&err), "v130 discard liannu invariants: " + err);
        }
        // (14b) 残血（hp=2）即使装连弩也严格保【桃】>【闪】>【无懈】>【杀】
        {
            Game g(0x13010);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            g.p1->hp = 2; g.p1->maxHp = 4;
            Card ln = takeCardMatching(g, [](const Card& c) { return c.type == CARD_ZHUGE_LIANNU; });
            Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            Card wx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            g.p1->weapon = ln;
            g.p1->gainCard(sha, true); g.p1->gainCard(wx, true); g.p1->gainCard(shan, true); g.p1->gainCard(tao, true);
            int vSha = g.aiDiscardCardValue(g.p1, 0);
            int vWx = g.aiDiscardCardValue(g.p1, 1);
            int vShan = g.aiDiscardCardValue(g.p1, 2);
            int vTao = g.aiDiscardCardValue(g.p1, 3);
            vr.check(vTao > vShan && vShan > vWx && vWx > vSha,
                     "v130 discard low-hp: strict order Tao > Shan > Wuxie > Sha at hp=2");
            { ScopedCoutCapture cap; g.discardPhase(g.p1); }
            vr.check(g.p1->handCards.size() == 2 && g.p1->findCard(CARD_TAO) != -1 && g.p1->findCard(CARD_SHAN) != -1,
                     "v130 discard low-hp: retains Tao and Shan at hp=2");
            string err;
            vr.check(g.validateInvariants(&err), "v130 discard low-hp invariants: " + err);
        }
        // (14c) 袁术【庸肆】弃置受伤【白银狮子】白嫖回血
        {
            Game g(0x13011);
            General* ys = findGeneral([](General* gen) { return gen->isYongsi(); });
            vr.check(ys != NULL, "v130 discard yongsi: Yuan Shu exists");
            if (ys != NULL) {
                g.p1->setGeneral(ys);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                g.p1->hp = 3; g.p1->maxHp = 4;
                Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
                Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                g.p1->armor = by;
                g.p1->gainCard(tao, true); g.p1->gainCard(shan, true);
                { ScopedCoutCapture cap; g.discardPhase(g.p1); }
                vr.check(g.p1->hp == 4 && !g.p1->hasArmor() && g.p1->handCards.size() == 2,
                         "v130 discard yongsi: Yuan Shu discards injured Baiyin Shi to heal to 4 and keep hand cards");
                string err;
                vr.check(g.validateInvariants(&err), "v130 discard yongsi invariants: " + err);
            }
        }
    }
    { // (15) v1.3.0 身份局 EV 动作与贝叶斯日志零泄密复测（5/8 人各多局）
        const char* forbidden[] = { "队友", "敌方", "敌人", "忠臣", "反贼", "内奸", "同阵营", "盟友", "己方" };
        for (int mi = 3; mi <= 4; ++mi) {
            for (int k = 0; k < 3; ++k) {
                string transcript, rerr;
                bool ok = runGameCaptured(20261300ULL + (uint64_t)(mi * 10 + k), mi, false, transcript, rerr);
                vr.check(ok, string("v130 identity log run ok (") + modeKey(mi) + "#" + to_string(k) + "): " + rerr);
                size_t endPos = transcript.find("本 局 结 算");
                vr.check(endPos != string::npos, string("v130 identity log settlement (") + modeKey(mi) + "#" + to_string(k) + ")");
                string pre = (endPos == string::npos) ? transcript : transcript.substr(0, endPos);
                bool leaked = false;
                string hitWord;
                for (size_t fi = 0; fi < sizeof(forbidden) / sizeof(forbidden[0]); ++fi) {
                    if (pre.find(forbidden[fi]) != string::npos) { leaked = true; hitWord = forbidden[fi]; break; }
                }
                vr.check(!leaked, string("v130 identity log zero leak (") + modeKey(mi) + "#" + to_string(k) + ")"
                         + (leaked ? (" hit=" + hitWord) : ""));
            }
        }
    }
}
