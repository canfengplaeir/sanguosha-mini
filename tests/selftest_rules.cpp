#include "selftest_common.h"

// ==================== 规则场景矩阵（一）：基础规则 / 武将 / 方天画戟 / 周瑜 / v1.2.8 公开信息视角 ====================
// v1.2.11 从 tests/selftest.cpp 的 runVerify() 拆出（行为零变化）；由 runVerify() 调用。
void runVerifyRules(VerifyResult& vr) {
    { // 【火攻】可以火攻自己（有 >=2 手牌时），对自身造成 1 点火焰伤害
        Game g(0x501);
        General* none = GeneralRegistry::get(0);
        g.p1->setGeneral(none);
        g.p1->isAI = true;
        Card hg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HUOGONG; });
        Card other = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
        vr.check(hg.uid > 0 && other.uid > 0, "huogong setup cards found");
        g.p1->gainCard(hg, true);
        g.p1->gainCard(other, true);
        std::vector<Player*> tg = g.legalTargets(g.p1, CARD_HUOGONG);
        vr.check(containsPlayer(tg, g.p1), "huogong: self is legal target with >=2 hand cards");
        vr.check(!containsPlayer(tg, g.p2), "huogong: empty-hand opponent is not legal target");
        int hpBefore = g.p1->hp;
        {
            ScopedCoutCapture cap;
            g.useHuogong(g.p1, g.p1);
        }
        vr.check(g.p1->hp == hpBefore - 1, "huogong self: deals 1 fire damage to self");
        vr.check(g.p1->handCards.empty(), "huogong self: revealed card discarded + Fire Attack consumed");
        vr.check(discardHas(g, hg) && discardHas(g, other), "huogong self: both cards in discard pile");
        string err;
        vr.check(g.validateInvariants(&err), "huogong self invariants: " + err);
        std::vector<Player*> tg2 = g.legalTargets(g.p1, CARD_HUOGONG);
        vr.check(!containsPlayer(tg2, g.p1), "huogong: cannot self-target with 0 hand cards");
    }
    { // 【集智】使用【无懈可击】同样触发摸牌（官方 FAQ）
        Game g(0x502);
        General* jz = findGeneral(predJizhi);
        vr.check(jz != NULL, "jizhi general exists");
        if (jz != NULL) {
            g.p1->setGeneral(jz);
            g.p1->isAI = true;
            g.p2->isAI = true;
            g.p2->hp = 1;
            g.currentTurnPlayer = g.p2;
            Card wx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            vr.check(wx.uid > 0, "jizhi wuxie card found");
            g.p1->gainCard(wx, true);
            int drawnBefore = g.p1->totalDrawn;
            {
                ScopedCoutCapture cap;
                g.resolveWuxie(g.p1, CARD_NANMANRUQIN); // 敌方使用的南蛮指向黄月英自己，她才会出无懈
            }
            vr.check(g.p1->handCards.size() == 1, "jizhi on Wuxie: spent 1 and drew 1 (hand stays 1)");
            vr.check(g.p1->totalDrawn == drawnBefore + 1, "jizhi on Wuxie: drew 1 card");
            vr.check(discardHas(g, wx), "jizhi on Wuxie: Wuxie entered discard");
            string err;
            vr.check(g.validateInvariants(&err), "jizhi Wuxie invariants: " + err);
        }
    }
    { // 【洛神】走真正“判定”流程：黑后红停止；司马懿【鬼才】可改判
        Game g(0x503);
        General* zj = findGeneral(predQingguo);
        vr.check(zj != NULL, "luoshen general exists");
        if (zj != NULL) {
            g.p1->setGeneral(zj);
            g.p1->isAI = true;
            g.p2->isAI = true;
            Card black = takeCardMatching(g, [](const Card& c) { return !c.red; });
            Card red = takeCardMatching(g, [](const Card& c) { return c.red && c.type != CARD_WUXIE; });
            vr.check(black.uid > 0 && red.uid > 0, "luoshen setup cards found");
            g.drawPile.push_back(red);   // 第二张：红 -> 停止
            g.drawPile.push_back(black); // 第一张（牌堆顶）：黑 -> 获得并继续
            {
                ScopedCoutCapture cap;
                g.p1->general->onTurnStart(g.p1, g.p2);
            }
            vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], black),
                     "luoshen: black judgment card obtained, red stops");
            vr.check(discardHas(g, red), "luoshen: red judgment card stays in discard");
            string err;
            vr.check(g.validateInvariants(&err), "luoshen invariants: " + err);
        }
        Game g2(0x504);
        General* zj2 = findGeneral(predQingguo);
        General* guicai = findGeneral(predGuicai);
        vr.check(zj2 != NULL && guicai != NULL, "guicai + luoshen generals exist");
        if (zj2 != NULL && guicai != NULL) {
            g2.p1->setGeneral(zj2);
            g2.p2->setGeneral(guicai);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            g2.currentTurnPlayer = g2.p1;
            Card black = takeCardMatching(g2, [](const Card& c) { return !c.red; });
            Card redSha = takeCardMatching(g2, [](const Card& c) { return c.red && c.type == CARD_SHA; });
            vr.check(black.uid > 0 && redSha.uid > 0, "guicai setup cards found");
            g2.p2->gainCard(redSha, true);
            g2.drawPile.push_back(black); // 牌堆顶黑，会被司马懿用红杀改判
            {
                ScopedCoutCapture cap;
                g2.p1->general->onTurnStart(g2.p1, g2.p2);
            }
            vr.check(g2.p1->handCards.empty(), "luoshen + guicai: enemy changes to red, no card gained");
            vr.check(discardHas(g2, black) && discardHas(g2, redSha), "guicai: old judge + new judge in discard");
            string err;
            vr.check(g2.validateInvariants(&err), "luoshen + guicai invariants: " + err);
        }
    }
    { // 【制衡】可以弃置装备区里的牌（含白银狮子回血）
        Game g(0x505);
        General* sq = findGeneral(predZhiheng);
        vr.check(sq != NULL, "zhiheng general exists");
        if (sq != NULL) {
            g.p1->setGeneral(sq);
            g.p1->isAI = true;
            g.p1->hp = 2;
            Card baiyin = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
            vr.check(baiyin.uid > 0, "baiyin card found");
            g.p1->armor = baiyin;
            {
                ScopedCoutCapture cap;
                g.useZhihengSkill(g.p1);
            }
            vr.check(g.p1->hp == 3, "zhiheng Baiyin: discarding armor heals 1");
            vr.check(!g.p1->armor.has_value(), "zhiheng: armor removed");
            vr.check(g.p1->handCards.size() == 1, "zhiheng: drew 1 card for discarded Baiyin");
            vr.check(discardHas(g, baiyin), "zhiheng: Baiyin in discard");
            string err;
            vr.check(g.validateInvariants(&err), "zhiheng invariants: " + err);
        }
    }
    { // 【急救】可用装备区里的红色牌当【桃】
        Game g(0x506);
        General* ht = findGeneral(predJijiu);
        vr.check(ht != NULL, "jijiu general exists");
        if (ht != NULL) {
            g.p1->setGeneral(ht);
            g.p1->isAI = true;
            g.p1->hp = 0;
            g.currentTurnPlayer = g.p2; // 回合外
            Card redEquip = takeCardMatching(g, [](const Card& c) {
                return isEquipCard(c.type) && c.red;
            });
            vr.check(redEquip.uid > 0, "red equipment card found");
            g.p1->weapon = redEquip;
            {
                ScopedCoutCapture cap;
                g.resolveDyingState(g.p1);
            }
            vr.check(!g.p1->isDead && g.p1->hp == 1, "jijiu red equipment: saved from dying");
            vr.check(!g.p1->weapon.has_value(), "jijiu: red equipment consumed");
            vr.check(discardHas(g, redEquip), "jijiu: card in discard");
            string err;
            vr.check(g.validateInvariants(&err), "jijiu invariants: " + err);
        }
    }
    { // 【国色】可用装备区里的方块牌当【乐不思蜀】；离开判定区后还原实体牌
        Game g(0x507);
        General* gs = findGeneral(predGuose);
        vr.check(gs != NULL, "guose general exists");
        if (gs != NULL) {
            g.p1->setGeneral(gs);
            g.p1->isAI = true;
            Card diamondEquip = takeCardMatching(g, [](const Card& c) {
                return isEquipCard(c.type) && c.suit == SUIT_DIAMOND;
            });
            vr.check(diamondEquip.uid > 0, "guose: diamond equipment found");
            g.p1->weapon = diamondEquip;
            int r = g.equipZoneIndex(g.p1, 0);
            {
                ScopedCoutCapture cap;
                g.useGuoseAsLebu(g.p1, g.p2, r);
            }
            vr.check(!g.p1->weapon.has_value(), "guose: equipment card consumed as Indulgence");
            vr.check(g.p2->judgeArea.size() == 1, "guose: Indulgence placed in judge area");
            if (g.p2->judgeArea.size() == 1) {
                vr.check(g.p2->judgeArea[0].type == CARD_LEBUSISHU, "guose equip: behaves as Indulgence");
                vr.check(physicalTypeOf(g.p2->judgeArea[0]) == diamondEquip.type,
                         "guose equip: physical type preserved");
            }
            string err;
            vr.check(g.validateInvariants(&err), "guose equip invariants: " + err);
            {
                ScopedCoutCapture cap;
                g.judgePhase(g.p2, g.p1);
            }
            vr.check(g.p2->judgeArea.empty(), "guose equip: judge area cleared");
            vr.check(discardHas(g, diamondEquip), "guose equip: restored physical equipment card in discard");
            vr.check(g.validateInvariants(&err), "guose equip after judge invariants: " + err);
        }
    }
    { // 【奇袭】可用装备区里的黑色牌当【过河拆桥】
        Game g(0x508);
        General* qx = findGeneral(predQixi);
        vr.check(qx != NULL, "qixi general exists");
        if (qx != NULL) {
            g.p1->setGeneral(qx);
            g.p1->isAI = true;
            Card blackEquip = takeCardMatching(g, [](const Card& c) {
                return isEquipCard(c.type) && !c.red;
            });
            Card victimCard = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(blackEquip.uid > 0 && victimCard.uid > 0, "qixi setup cards found");
            g.p1->weapon = blackEquip;
            g.p2->gainCard(victimCard, true);
            int r = g.equipZoneIndex(g.p1, 0);
            {
                ScopedCoutCapture cap;
                g.useQixiAsGuohe(g.p1, g.p2, r);
            }
            vr.check(!g.p1->weapon.has_value(), "qixi: black equipment consumed");
            vr.check(g.p2->handCards.empty(), "qixi: target's card dismantled");
            vr.check(discardHas(g, blackEquip) && discardHas(g, victimCard),
                     "qixi: both equipment and dismantled card in discard");
            string err;
            vr.check(g.validateInvariants(&err), "qixi equip invariants: " + err);
        }
    }
    { // 【武圣】可用装备区里的红色牌当【杀】（使用/打出/借刀）；用掉武器本身时不计武器范围与效果
        Game g(0x509);
        g.initDeck(true); // 本场景需要 7 张坐骑牌（赤兔为红色装备牌）
        General* wusheng = findGeneral(predWusheng);
        vr.check(wusheng != NULL, "wusheng general exists");
        if (wusheng != NULL) {
            g.p1->setGeneral(wusheng);
            g.p1->isAI = true;
            g.p2->isAI = true;
            // (a) 赤兔（红色进攻马）当【杀】：武器保留，对 p2 造成伤害
            Card redMount = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
            Card weapon = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QILIN; });
            vr.check(redMount.uid > 0 && weapon.uid > 0, "wusheng equip setup cards found");
            g.p1->weapon = weapon;
            g.p1->offMount = redMount;
            std::vector<int> conv = g.collectConvertSha(g.p1);
            int mountR = -1;
            for (size_t i = 0; i < conv.size(); ++i) {
                Card tmp;
                if (g.ownCardAt(g.p1, conv[i], tmp) && samePhysicalCard(tmp, redMount)) mountR = conv[i];
            }
            vr.check(mountR >= (int)g.p1->handCards.size(), "wusheng: red mount listed as convertible Sha");
            int hp2 = g.p2->hp;
            {
                ScopedCoutCapture cap;
                g.useShaWithCard(g.p1, g.p2, mountR, "武圣");
            }
            vr.check(g.p2->hp == hp2 - 1, "wusheng equip: red mount as Sha deals damage");
            vr.check(!g.p1->offMount.has_value(), "wusheng equip: mount consumed");
            vr.check(g.p1->weapon.has_value(), "wusheng equip: weapon retained when using mount");
            vr.check(discardHas(g, redMount), "wusheng equip: mount in discard");
            string err;
            vr.check(g.validateInvariants(&err), "wusheng equip invariants: " + err);
        }
        Game g2(0x50A);
        General* wusheng2 = findGeneral(predWusheng);
        if (wusheng2 != NULL) {
            g2.p1->setGeneral(wusheng2);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            // (b) 用【朱雀羽扇】本身当【杀】：离场后不再能把此杀转成火杀，被【藤甲】挡下
            Card zhuque = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_ZHUQUE; });
            Card tengjia = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_TENGJIA; });
            vr.check(zhuque.uid > 0 && tengjia.uid > 0, "zhuque/tengjia setup found");
            g2.p1->weapon = zhuque;
            g2.p2->armor = tengjia;
            int hp2 = g2.p2->hp;
            int r = g2.equipZoneIndex(g2.p1, 0);
            {
                ScopedCoutCapture cap;
                g2.useShaWithCard(g2.p1, g2.p2, r, "武圣");
            }
            vr.check(g2.p2->hp == hp2, "wusheng: using Zhuque itself as Sha cannot convert to fire; Tengjia blocks");
            vr.check(!g2.p1->weapon.has_value(), "wusheng: Zhuque consumed as Sha");
            vr.check(discardHas(g2, zhuque), "wusheng: Zhuque in discard");
            string err;
            vr.check(g2.validateInvariants(&err), "wusheng Zhuque invariants: " + err);
        }
        // (c) 响应【杀】打出（如南蛮入侵/决斗）与【借刀杀人】：只有装备区红牌时也能出杀
        Game g3(0x50B);
        General* wusheng3 = findGeneral(predWusheng);
        if (wusheng3 != NULL) {
            g3.p1->setGeneral(wusheng3);
            g3.p1->isAI = true;
            g3.p2->isAI = true;
            Card redWeapon = takeCardMatching(g3, [](const Card& c) { return c.type == CARD_FANGTIAN; });
            vr.check(redWeapon.uid > 0, "fangtian found for respond test");
            g3.p1->weapon = redWeapon;
            {
                ScopedCoutCapture cap;
                g3.p1->respondOnce(CARD_SHA);
            }
            vr.check(!g3.p1->weapon.has_value(), "wusheng response: equipment card used as Sha");
            vr.check(discardHas(g3, redWeapon), "wusheng response: card entered discard");
            string err;
            vr.check(g3.validateInvariants(&err), "wusheng respond invariants: " + err);
        }
        Game g4(0x50C);
        g4.initDeck(true); // 需要红色坐骑（赤兔）
        General* wusheng4 = findGeneral(predWusheng);
        if (wusheng4 != NULL) {
            g4.p1->setGeneral(wusheng4);
            g4.p1->isAI = true;
            g4.p2->isAI = true;
            Card redMount = takeCardMatching(g4, [](const Card& c) { return c.type == CARD_CHITU; });
            vr.check(redMount.uid > 0, "chitu found for jiedao test");
            g4.p1->offMount = redMount;
            vr.check(g4.hasShaForJiedao(g4.p1, g4.p2), "jiedao: Wusheng equipment counts as available Sha");
            int hp2 = g4.p2->hp;
            {
                ScopedCoutCapture cap;
                g4.useShaByJiedao(g4.p1, g4.p2);
            }
            vr.check(g4.p2->hp == hp2 - 1, "jiedao: Wusheng equipment Sha resolves");
            vr.check(!g4.p1->offMount.has_value(), "jiedao: red mount consumed");
            string err;
            vr.check(g4.validateInvariants(&err), "jiedao wusheng invariants: " + err);
        }
    }
    { // 【流离】弃置武器时按“弃置后”的攻击范围计算可转移目标（官方 FAQ）
        Game g(0x50D);
        g.setMode(ModeRegistry::get(2));
        {
            ScopedCoutCapture cap;
            g.setupTeamSeats();
        }
        General* daqiao = findGeneral(predLiuli);
        vr.check(daqiao != NULL, "liuli general exists");
        if (daqiao != NULL) {
            g.p1->isAI = true;
            g.p2->setGeneral(daqiao); // seat 2 (team 1)
            g.p2->isAI = true;
            Card longWeapon = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
            vr.check(longWeapon.uid > 0, "range-3 weapon found");
            g.p2->weapon = longWeapon; // 攻击范围 3
            Player* p3 = g.seatAt(2);  // seat 3, team 1 ally, distance 1
            Player* p4 = g.seatAt(3);  // seat 4, team 0 enemy, distance 2
            vr.check(p3 != NULL && p4 != NULL, "team seats present");
            int hp2 = g.p2->hp, hp4 = p4->hp;
            {
                ScopedCoutCapture cap;
                g.shaStrike(g.p1, g.p2, 1, false, ELEM_NONE, NULL);
            }
            vr.check(g.p2->hp == hp2 - 1,
                     "liuli weapon-only: cannot transfer to out-of-range enemy after discarding weapon");
            vr.check(p4->hp == hp4 && g.p2->weapon.has_value(), "liuli weapon-only: weapon kept, enemy untouched");
            string err;
            vr.check(g.validateInvariants(&err), "liuli weapon-only invariants: " + err);
        }
        Game g2(0x50E);
        g2.setMode(ModeRegistry::get(2));
        {
            ScopedCoutCapture cap;
            g2.setupTeamSeats();
        }
        General* daqiao2 = findGeneral(predLiuli);
        if (daqiao2 != NULL) {
            g2.p1->isAI = true;
            g2.p2->setGeneral(daqiao2);
            g2.p2->isAI = true;
            Card longWeapon = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
            Card cheapCard = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
            vr.check(longWeapon.uid > 0 && cheapCard.uid > 0, "liuli test cards found");
            g2.p2->weapon = longWeapon;
            g2.p2->gainCard(cheapCard, true);
            Player* p4 = g2.seatAt(3);
            int hp2 = g2.p2->hp, hp4 = p4->hp;
            {
                ScopedCoutCapture cap;
                g2.shaStrike(g2.p1, g2.p2, 1, false, ELEM_NONE, NULL);
            }
            vr.check(g2.p2->hp == hp2, "liuli with hand card: Da Qiao unharmed");
            vr.check(p4->hp == hp4 - 1, "liuli with hand card: Sha transferred to enemy within range 3");
            vr.check(g2.p2->weapon.has_value(), "liuli with hand card: weapon kept");
            vr.check(g2.p2->handCards.empty(), "liuli with hand card: hand card discarded as cost");
            vr.check(discardHas(g2, cheapCard), "liuli: discarded hand card in discard");
            string err;
            vr.check(g2.validateInvariants(&err), "liuli hand-discard invariants: " + err);
        }
    }
    { // 快照保留：国色虚拟延时锦囊（虚拟牌名/实体牌型）、明牌记忆（牌主指针）、横置、装备/体力
        Game g(0x50F);
        General* gs = findGeneral(predGuose);
        vr.check(gs != NULL, "guose general exists for snapshot test");
        if (gs != NULL) {
            g.p1->setGeneral(gs);
            Card diamondEquip = takeCardMatching(g, [](const Card& c) {
                return isEquipCard(c.type) && c.suit == SUIT_DIAMOND;
            });
            Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(diamondEquip.uid > 0 && tao.uid > 0, "snapshot setup cards found");
            g.p1->weapon = diamondEquip;
            g.p1->chained = true;
            g.p2->chained = true;
            g.p2->gainCard(tao, true);
            g.noteKnownCard(g.p1, g.p2, tao);
            {
                ScopedCoutCapture cap;
                g.useGuoseAsLebu(g.p1, g.p2, g.equipZoneIndex(g.p1, 0));
            }
            vr.check(g.p2->judgeArea.size() == 1, "snapshot setup: virtual Indulgence in judge area");
            if (g.p2->judgeArea.size() == 1) {
                vr.check(g.p2->judgeArea[0].type == CARD_LEBUSISHU && g.p2->judgeArea[0].name == "乐不思蜀",
                         "virtual Indulgence keeps virtual name");
                vr.check(physicalTypeOf(g.p2->judgeArea[0]) == diamondEquip.type,
                         "virtual Indulgence keeps physical type");
            }
            std::string snap = g.saveSnapshot();
            Game g2(0);
            std::string err;
            vr.check(g2.loadSnapshot(snap, &err), "snapshot complex state loads: " + err);
            vr.check(g2.saveSnapshot() == snap, "snapshot complex state round-trip stable");
            vr.check(g2.p1->chained && g2.p2->chained, "snapshot restores chained flags");
            vr.check(g2.p1->general == gs, "snapshot restores general pointer");
            vr.check(g2.p2->judgeArea.size() == 1 && g2.p2->judgeArea[0].type == CARD_LEBUSISHU
                     && physicalTypeOf(g2.p2->judgeArea[0]) == diamondEquip.type,
                     "snapshot restores virtual Indulgence");
            vr.check(g2.p2->handCards.size() == 1 && samePhysicalCard(g2.p2->handCards[0], tao),
                     "snapshot restores hand card");
            vr.check(g2.p1->knownOppHand.size() == 1 && g2.p1->knownOppOwner.size() == 1
                     && g2.p1->knownOppOwner[0] == g2.p2 && samePhysicalCard(g2.p1->knownOppHand[0], tao),
                     "snapshot restores known-card memory with owner pointer");
            string verr;
            vr.check(g2.validateInvariants(&verr), "snapshot complex state invariants: " + verr);
        }
    }
    { // 【铁索连环】+【藤甲】：火焰伤害 +1 后按“实际受到伤害值”传导给其他横置角色，随后双方重置
        Game g(0x510);
        g.initDeck(true);
        g.p1->isAI = true;
        g.p2->isAI = true;
        Card tengjia = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
        vr.check(tengjia.uid > 0, "tengjia card found");
        g.p2->armor = tengjia;
        g.p1->chained = true;
        g.p2->chained = true;
        g.p1->hp = 5; g.p1->maxHp = 5;
        g.p2->hp = 5; g.p2->maxHp = 5;
        {
            ScopedCoutCapture cap;
            g.shaStrike(g.p1, g.p2, 1, false, ELEM_FIRE, NULL);
        }
        vr.check(g.p2->hp == 3, "chain+Tengjia: fire Sha deals 1+1=2 to target");
        vr.check(g.p1->hp == 3, "chain: target's 2 fire damage propagates to chained source");
        vr.check(!g.p1->chained && !g.p2->chained, "chain: both chained players reset after propagation");
        vr.check(!g.chainLock, "chain: propagation lock restored");
        string err;
        vr.check(g.validateInvariants(&err), "chain+Tengjia invariants: " + err);
    }
    { // 伤害来源为自身（火攻自己 / 连环自伤）时【刚烈】【反馈】不发动，避免自我递归
        Game g(0x511);
        General* gl = findGeneral(predGanglie);
        vr.check(gl != NULL, "ganglie general exists");
        if (gl != NULL) {
            g.p1->setGeneral(gl);
            g.p1->isAI = true;
            g.p2->isAI = true;
            int hp1 = g.p1->hp;
            size_t discardBefore = g.discardPile.size();
            {
                ScopedCoutCapture cap;
                DamageSourceGuard dsg(&g, g.p1);
                g.p1->takeDamage(1);
                std::string out = cap.text();
                vr.check(out.find("刚烈") == std::string::npos, "self-source damage does not trigger Ganglie");
            }
            vr.check(g.p1->hp == hp1 - 1, "self-source Ganglie guard: exactly 1 damage taken");
            vr.check(g.discardPile.size() == discardBefore, "self-source Ganglie guard: no judge card flipped");
            string err;
            vr.check(g.validateInvariants(&err), "self-source Ganglie invariants: " + err);
        }
        Game g2(0x512);
        General* fk = findGeneral(predFankui);
        vr.check(fk != NULL, "fankui general exists");
        if (fk != NULL) {
            g2.p1->setGeneral(fk);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            Card c = takeCardMatching(g2, [](const Card& x) { return x.type == CARD_TAO; });
            vr.check(c.uid > 0, "fankui setup card found");
            g2.p1->gainCard(c, true);
            int hp1 = g2.p1->hp;
            {
                ScopedCoutCapture cap;
                DamageSourceGuard dsg(&g2, g2.p1);
                g2.p1->takeDamage(1);
                std::string out = cap.text();
                vr.check(out.find("反馈") == std::string::npos, "self-source damage does not trigger Fankui");
            }
            vr.check(g2.p1->hp == hp1 - 1, "self-source Fankui guard: exactly 1 damage taken");
            vr.check(g2.p1->handCards.size() == 1, "self-source Fankui guard: own card not stolen");
            string err;
            vr.check(g2.validateInvariants(&err), "self-source Fankui invariants: " + err);
        }
    }
    { // AI 装备区评估：制衡换掉较弱装备 / 奇袭用黑装备当拆 / 国色用方块装备当乐（无手牌时）
        // (a) 孙权【制衡】：装备寒冰剑、手牌麒麟弓 → 弃置较弱武器并摸一张
        Game g(0x513);
        General* sq = findGeneral(predZhiheng);
        vr.check(sq != NULL, "zhiheng general exists (ai equip test)");
        if (sq != NULL) {
            g.p1->setGeneral(sq);
            g.p1->isAI = true;
            g.p2->isAI = true;
            Card weakW = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HANBING_JIAN; });
            Card strongW = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QILIN; });
            vr.check(weakW.uid > 0 && strongW.uid > 0, "zhiheng equip test cards found");
            g.p1->weapon = weakW;
            g.p1->gainCard(strongW, true);
            int r = g.equipZoneIndex(g.p1, 0);
            std::vector<int> picks = g.aiPickZhihengCards(g.p1, g.p2);
            bool pickedOldWeapon = false, pickedNewWeaponInHand = false;
            for (size_t i = 0; i < picks.size(); ++i) {
                if (picks[i] == r) pickedOldWeapon = true;
                if (picks[i] == 0 && g.p1->handCards[0].type == CARD_QILIN) pickedNewWeaponInHand = true;
            }
            vr.check(pickedOldWeapon, "zhiheng AI: discards weaker equipped weapon when hand has better one");
            vr.check(!pickedNewWeaponInHand, "zhiheng AI: keeps the better weapon in hand");
            int handBefore = (int)g.p1->handCards.size();
            {
                ScopedCoutCapture cap;
                g.useZhihengSkill(g.p1);
            }
            vr.check(!g.p1->weapon.has_value(), "zhiheng AI: weak weapon discarded");
            vr.check(discardHas(g, weakW), "zhiheng AI: weak weapon in discard");
            (void)handBefore;
            vr.check(g.p1->handCards.size() == 2 && g.p1->handCards[0].type == CARD_QILIN,
                     "zhiheng AI: keeps stronger weapon and draws one card");
            string err;
            vr.check(g.validateInvariants(&err), "zhiheng AI equip invariants: " + err);
        }
        // (b) 甘宁【奇袭】：只有黑色装备也能拆牌（青釭剑黑桃）
        Game g2(0x514);
        General* qx = findGeneral(predQixi);
        vr.check(qx != NULL, "qixi general exists (ai equip test)");
        if (qx != NULL) {
            g2.p1->setGeneral(qx);
            g2.p1->isAI = true;
            g2.p2->isAI = true;
            Card blackWeapon = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_QINGGANG; });
            Card victimCard = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(blackWeapon.uid > 0 && victimCard.uid > 0, "qixi equip test cards found");
            g2.p1->weapon = blackWeapon;
            g2.p2->gainCard(victimCard, true);
            int r = g2.aiPickQixiCard(g2.p1, g2.p2, false);
            vr.check(r == g2.equipZoneIndex(g2.p1, 0), "qixi AI: picks black equipment when no hand card is cheaper");
            {
                ScopedCoutCapture cap;
                g2.useQixiAsGuohe(g2.p1, g2.p2, r);
            }
            vr.check(!g2.p1->weapon.has_value(), "qixi AI: black weapon consumed");
            vr.check(g2.p2->handCards.empty(), "qixi AI: target card dismantled");
            vr.check(discardHas(g2, blackWeapon) && discardHas(g2, victimCard),
                     "qixi AI: weapon and dismantled card in discard");
            string err;
            vr.check(g2.validateInvariants(&err), "qixi AI equip invariants: " + err);
        }
        // (c) 大乔【国色】：没有手牌时用方块装备当乐不思蜀
        Game g3(0x515);
        General* gs = findGeneral(predGuose);
        vr.check(gs != NULL, "guose general exists (ai equip test)");
        if (gs != NULL) {
            g3.p1->setGeneral(gs);
            g3.p1->isAI = true;
            g3.p2->isAI = true;
            Card diamondWeapon = takeCardMatching(g3, [](const Card& c) { return c.type == CARD_FANGTIAN; });
            Card victimCard = takeCardMatching(g3, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(diamondWeapon.uid > 0 && victimCard.uid > 0, "guose equip test cards found");
            g3.p1->weapon = diamondWeapon;
            g3.p2->gainCard(victimCard, true);
            int r = g3.aiPickGuoseCard(g3.p1, g3.p2, false);
            vr.check(r == g3.equipZoneIndex(g3.p1, 0), "guose AI: falls back to diamond equipment when no hand card");
            {
                ScopedCoutCapture cap;
                g3.useGuoseAsLebu(g3.p1, g3.p2, r);
            }
            vr.check(!g3.p1->weapon.has_value(), "guose AI: diamond weapon consumed");
            vr.check(g3.p2->judgeArea.size() == 1 && g3.p2->judgeArea[0].type == CARD_LEBUSISHU
                     && physicalTypeOf(g3.p2->judgeArea[0]) == CARD_FANGTIAN,
                     "guose AI: virtual Indulgence in judge area keeps physical type");
            string err;
            vr.check(g3.validateInvariants(&err), "guose AI equip invariants: " + err);
        }
    }
    { // 【方天画戟】：最后一张手牌【杀】可额外指定至多 2 名目标；非最后手牌不触发
        // (a) 最后一张手牌【杀】：共 3 名角色各受 1 点伤害
        Game g(0x523);
        g.setMode(ModeRegistry::get(3));
        {
            ScopedCoutCapture cap;
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        for (int i = 0; i < g.seatCount(); ++i) { Player* p = g.seatAt(i); if (p) p->isAI = true; }
        Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
        Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
        vr.check(ft.uid > 0 && sha.uid > 0, "fangtian setup cards found");
        g.p1->weapon = ft;
        g.p1->gainCard(sha, true); // 唯一手牌
        int hpBefore[5];
        for (int i = 0; i < 5; ++i) hpBefore[i] = g.seatAt(i)->hp;
        {
            ScopedCoutCapture cap;
            g.useSha(g.p1, g.seatAt(1));
        }
        int damaged = 0;
        for (int i = 1; i < 5; ++i) if (g.seatAt(i)->hp == hpBefore[i] - 1) ++damaged;
        vr.check(g.seatAt(1)->hp == hpBefore[1] - 1, "fangtian: primary target damaged");
        vr.check(damaged == 3, "fangtian: last-hand Sha hits primary + 2 extra targets (damaged=" + std::to_string(damaged) + ")");
        vr.check(g.p1->hp == hpBefore[0], "fangtian: user unharmed");
        vr.check(g.p1->handCards.empty(), "fangtian: last hand card consumed");
        vr.check(discardHas(g, sha), "fangtian: Sha in discard");
        vr.check(g.p1->weapon.has_value() && g.p1->weaponType() == CARD_FANGTIAN, "fangtian: weapon still equipped");
        string err;
        vr.check(g.validateInvariants(&err), "fangtian multi-target invariants: " + err);
        // (b) 手牌还有第二张时：不触发额外目标，只命中主目标
        Game g2(0x524);
        g2.setMode(ModeRegistry::get(3));
        {
            ScopedCoutCapture cap;
            g2.setupIdentitySeats();
            g2.assignIdentities(5, 1);
        }
        for (int i = 0; i < g2.seatCount(); ++i) { Player* p = g2.seatAt(i); if (p) p->isAI = true; }
        Card ft2 = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_FANGTIAN; });
        Card sha2 = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_SHA; });
        Card extra = takeCardMatching(g2, [](const Card& c) { return c.type == CARD_TAO; });
        vr.check(ft2.uid > 0 && sha2.uid > 0 && extra.uid > 0, "fangtian non-last setup cards found");
        g2.p1->weapon = ft2;
        g2.p1->gainCard(sha2, true);
        g2.p1->gainCard(extra, true); // 还有第二张手牌
        int hp2Before[5];
        for (int i = 0; i < 5; ++i) hp2Before[i] = g2.seatAt(i)->hp;
        {
            ScopedCoutCapture cap;
            g2.useSha(g2.p1, g2.seatAt(1));
        }
        int damaged2 = 0;
        for (int i = 1; i < 5; ++i) if (g2.seatAt(i)->hp == hp2Before[i] - 1) ++damaged2;
        vr.check(damaged2 == 1, "fangtian: non-last-hand Sha hits only primary target");
        vr.check(g2.p1->handCards.size() == 1 && g2.p1->handCards[0].type == CARD_TAO,
                 "fangtian: remaining hand card kept");
        vr.check(g2.validateInvariants(&err), "fangtian non-last invariants: " + err);
    }
    { // 周瑜：英姿 / 反间（注册表 + 标准池 + AI/玩家分支 + 快照状态 + 边界）
        // (a) 注册表与标将池
        General* zy = findGeneral(predFanjian);
        vr.check(zy != NULL, "Zhou Yu exists in registry");
        if (zy != NULL) {
            vr.check(zy == findGeneral(predYingzi), "Zhou Yu owns both Yingzi and Fanjian");
            vr.check(zy->inStandardPool(), "Zhou Yu is in standard general pool");
            vr.check(GeneralPoolRegistry::standard()->size() == GeneralRegistry::count() - 1,
                     "standard pool contains all named generals (None excluded)");
            vr.check(zy->name() == "周瑜" && zy->maxHp() == 3 && zy->faction() == 3,
                     "Zhou Yu metadata (name/hp/faction)");
            vr.check(zy->activeSkillKey() == "f" && zy->activeSkillName() == "反间",
                     "Zhou Yu active skill key/name");
        }
        // (b) 英姿：AI 摸牌阶段额外摸 1 张
        {
            Game g(0x530);
            General* zy2 = findGeneral(predYingzi);
            vr.check(zy2 != NULL, "Yingzi general exists");
            if (zy2 != NULL) {
                g.p1->setGeneral(zy2);
                g.p1->isAI = true;
                g.p2->isAI = true;
                g.p1->handCards.clear();
                size_t drawnBefore = g.drawPile.size();
                {
                    ScopedCoutCapture cap;
                    bool took = zy2->onDrawPhase(g.p1, g.p2);
                    vr.check(took, "Yingzi: onDrawPhase takes over draw phase");
                    vr.check(cap.text().find("英姿") != std::string::npos, "Yingzi: AI decision logged");
                }
                vr.check(g.p1->handCards.size() == 3 && g.p1->totalDrawn == 3,
                         "Yingzi: draws 3 cards instead of 2");
                vr.check(g.drawPile.size() == drawnBefore - 3, "Yingzi: draw pile decreased by 3");
                string err;
                vr.check(g.validateInvariants(&err), "Yingzi invariants: " + err);
            }
        }
        // (c) 反间（AI，v1.2.8 非透视）：目标只按公开牌堆花色分布估算（梅花最多 → 选梅花），
        // 周瑜给出保留价值最低的黑桃杀 → 花色不吻合造成 1 点伤害
        {
            Game g(0x531);
            General* zy3 = findGeneral(predFanjian);
            vr.check(zy3 != NULL, "Fanjian general exists");
            if (zy3 != NULL) {
                g.p1->setGeneral(zy3);
                g.p1->isAI = true;
                g.p2->isAI = true;
                g.p1->handCards.clear();
                g.p2->handCards.clear();
                Card spade = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                Card heart = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                vr.check(spade.uid > 0 && heart.uid > 0, "Fanjian AI setup cards found");
                g.p1->gainCard(spade, true);
                g.p1->gainCard(heart, true);
                int hp2 = g.p2->hp;
                bool used = false;
                string out;
                {
                    ScopedCoutCapture cap;
                    used = g.useFanjianSkill(g.p1);
                    out = cap.text();
                }
                vr.check(used, "Fanjian AI: skill used");
                vr.check(out.find("AI 决策(反间)") != std::string::npos, "Fanjian AI: decision logged");
                vr.check(out.find("花色不吻合") != std::string::npos, "Fanjian AI: mismatch damage logged");
                vr.check(out.find("花色（梅花）") != std::string::npos,
                         "Fanjian AI: non-omniscient target guesses majority deck suit (club)");
                vr.check(g.p2->hp == hp2 - 1, "Fanjian AI: target takes 1 damage on suit mismatch");
                vr.check(g.p1->fanjianUsed, "Fanjian: usage flag set");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], heart),
                         "Fanjian AI: gives lowest-value off-suit card (spade Sha), keeps heart Tao");
                vr.check(g.p2->handCards.size() == 1 && samePhysicalCard(g.p2->handCards[0], spade),
                         "Fanjian AI: target gains and reveals the given card");
                vr.check(g.p1->knownOppHand.size() == 1 && g.p1->knownOppOwner.size() == 1
                         && g.p1->knownOppOwner[0] == g.p2 && samePhysicalCard(g.p1->knownOppHand[0], spade),
                         "Fanjian: source remembers revealed card in target hand");
                {
                    ScopedCoutCapture cap;
                    vr.check(!g.useFanjianSkill(g.p1), "Fanjian: cannot use twice in a turn");
                }
                g.p1->fanjianUsed = false; // 模拟下回合重置
                string err;
                vr.check(g.validateInvariants(&err), "Fanjian AI invariants: " + err);
                g.p1->fanjianUsed = true;
                std::string snap = g.saveSnapshot();
                Game g2(0);
                vr.check(g2.loadSnapshot(snap, &err), "Fanjian snapshot loads: " + err);
                vr.check(g2.p1->fanjianUsed, "Fanjian snapshot restores fanjianUsed");
                vr.check(g2.saveSnapshot() == snap, "Fanjian snapshot round-trip stable");
                vr.check(g2.p1->knownOppHand.size() == 1 && g2.p1->knownOppOwner.size() == 1
                         && g2.p1->knownOppOwner[0] == g2.p2, "Fanjian snapshot restores reveal memory");
            }
        }
        // (d) 反间（玩家驱动，v1.2.8 非透视）：AI 目标按公开分布选梅花，玩家交出梅花杀 → 花色吻合不造成伤害；
        // 另起一局改交红桃桃 → 花色不吻合造成 1 点伤害
        {
            General* zy4 = findGeneral(predFanjian);
            vr.check(zy4 != NULL, "Fanjian general exists (player path)");
            if (zy4 != NULL) {
                Game g(0x532);
                g.p1->setGeneral(zy4);
                g.p1->isAI = false;
                g.p2->isAI = true;
                g.p1->handCards.clear();
                g.p2->handCards.clear();
                Card club = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_CLUB && c.type == CARD_SHA; });
                Card heart = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                vr.check(club.uid > 0 && heart.uid > 0, "Fanjian player setup cards found");
                g.p1->gainCard(club, true);
                g.p1->gainCard(heart, true);
                int hp2 = g.p2->hp, hp1 = g.p1->hp;
                std::vector<InputAction> acts;
                acts.push_back(InputAction{0, 1, ""}); // 目标：p2
                acts.push_back(InputAction{0, 1, ""}); // 交出第 1 张手牌（梅花杀）
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                bool used = false;
                string out;
                {
                    ScopedCoutCapture cap;
                    used = g.useFanjianSkill(g.p1);
                    out = cap.text();
                }
                vr.check(used, "Fanjian player path: used with scripted choices");
                vr.check(out.find("选择花色: 梅花") != std::string::npos,
                         "Fanjian player path: AI target guesses majority deck suit (club)");
                vr.check(out.find("花色吻合") != std::string::npos, "Fanjian player path: match logged");
                vr.check(out.find("不造成伤害") != std::string::npos, "Fanjian match: no damage logged");
                vr.check(g.p2->hp == hp2 && g.p1->hp == hp1, "Fanjian match: no damage dealt");
                vr.check(g.p2->handCards.size() == 1 && samePhysicalCard(g.p2->handCards[0], club),
                         "Fanjian match: target gains matching-suit card");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], heart),
                         "Fanjian match: source keeps other card");
                string err;
                vr.check(g.validateInvariants(&err), "Fanjian player invariants: " + err);

                // 改交红桃桃（与 AI 目标所选梅花不吻合）→ 1 点伤害
                Game g2(0x532);
                g2.p1->setGeneral(zy4);
                g2.p1->isAI = false;
                g2.p2->isAI = true;
                g2.p1->handCards.clear();
                g2.p2->handCards.clear();
                Card club2 = takeCardMatching(g2, [](const Card& c) { return c.suit == SUIT_CLUB && c.type == CARD_SHA; });
                Card heart2 = takeCardMatching(g2, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                g2.p1->gainCard(club2, true);
                g2.p1->gainCard(heart2, true);
                int hp2b = g2.p2->hp;
                std::vector<InputAction> acts2;
                acts2.push_back(InputAction{0, 1, ""}); // 目标：p2
                acts2.push_back(InputAction{0, 2, ""}); // 交出第 2 张手牌（红桃桃）
                ReplayInput in2(acts2);
                ScopedConsoleInput inputGuard2(&in2);
                bool used2 = false;
                string out2;
                {
                    ScopedCoutCapture cap;
                    used2 = g2.useFanjianSkill(g2.p1);
                    out2 = cap.text();
                }
                vr.check(used2, "Fanjian player mismatch: used with scripted choices");
                vr.check(out2.find("花色不吻合") != std::string::npos, "Fanjian player mismatch: mismatch logged");
                vr.check(g2.p2->hp == hp2b - 1, "Fanjian player mismatch: target takes 1 damage");
                vr.check(g2.p2->handCards.size() == 1 && samePhysicalCard(g2.p2->handCards[0], heart2),
                         "Fanjian player mismatch: target gains the given heart card");
                vr.check(g2.validateInvariants(&err), "Fanjian player mismatch invariants: " + err);
            }
        }
        // (e) 边界：没有手牌无法发动，且不置位
        {
            Game g(0x533);
            General* zy5 = findGeneral(predFanjian);
            if (zy5 != NULL) {
                g.p1->setGeneral(zy5);
                g.p1->isAI = true;
                g.p2->isAI = true;
                g.p1->handCards.clear();
                bool used = true;
                {
                    ScopedCoutCapture cap;
                    used = g.useFanjianSkill(g.p1);
                }
                vr.check(!used, "Fanjian: cannot use without hand cards");
                vr.check(!g.p1->fanjianUsed, "Fanjian: flag stays false when rejected");
                string err;
                vr.check(g.validateInvariants(&err), "Fanjian no-hand invariants: " + err);
            }
        }
    }
    { // 【v1.2.8】AI 公开信息视角：反间非透视 / 身份局 lordStance 信念 / 日志脱敏 / 快照 v3
        // (a) 反间非透视：目标 AI 只按公开信息估算花色，不读取周瑜真实手牌
        {
            General* zyBlind = findGeneral(predFanjian);
            vr.check(zyBlind != NULL, "v128 blind fanjian: Zhou Yu exists");
            if (zyBlind != NULL) {
                Game gA(0x540), gB(0x540);
                gA.p1->isAI = true; gA.p2->isAI = true;
                gB.p1->isAI = true; gB.p2->isAI = true;
                gA.p1->handCards.clear(); gA.p2->handCards.clear();
                gB.p1->handCards.clear(); gB.p2->handCards.clear();
                Card s1 = takeCardMatching(gA, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                Card s2 = takeCardMatching(gA, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_WUXIE; });
                Card h1 = takeCardMatching(gB, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_SHA; });
                Card h2 = takeCardMatching(gB, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_SHAN; });
                vr.check(s1.uid > 0 && s2.uid > 0 && h1.uid > 0 && h2.uid > 0, "v128 blind fanjian: setup cards found");
                gA.p1->gainCard(s1, true); gA.p1->gainCard(s2, true); // 周瑜真实手牌：两张黑桃
                gB.p1->gainCard(h1, true); gB.p1->gainCard(h2, true); // 周瑜真实手牌：两张红桃
                // 两个对局的公开状态完全相同（观察者空手牌、周瑜手牌张数均为 2、无明牌记忆/装备/弃牌）
                int suitA = gA.aiPickFanjianSuit(gA.p2, gA.p1);
                int suitB = gB.aiPickFanjianSuit(gB.p2, gB.p1);
                vr.check(suitA == suitB, "v128 blind fanjian: guess independent of source's real suits");
                vr.check(suitA == SUIT_CLUB, "v128 blind fanjian: picks majority suit of unknown pool (club)");
                // 明牌偏置：观察者确知周瑜手里有 1 张黑桃后，期望张数 1 + 37/152 远高于梅花 39/152 → 改选黑桃
                gA.noteKnownCard(gA.p2, gA.p1, s1);
                int suitKnown = gA.aiPickFanjianSuit(gA.p2, gA.p1);
                vr.check(suitKnown == SUIT_SPADE, "v128 blind fanjian: revealed card in source hand shifts guess to its suit");
                // 两张都确知（unknownH=0）：确定花色黑桃
                gA.noteKnownCard(gA.p2, gA.p1, s2);
                vr.check(gA.aiPickFanjianSuit(gA.p2, gA.p1) == SUIT_SPADE,
                         "v128 blind fanjian: fully known hand yields its certain suit");
            }
        }
        // (b) 身份局公开信息信念：lordStance 由公开行为更新，AI 按信念选目标/救援
        {
            Game g(0x541);
            g.modePreset = true;
            g.setMode(ModeRegistry::get(3));
            {
                ScopedCoutCapture cap;
                g.setupIdentitySeats();
                g.assignIdentities(5, 1);
            }
            for (int i = 0; i < g.seatCount(); ++i) { Player* p = g.seatAt(i); if (p != NULL) p->isAI = true; }
            Player* lord = g.p1;
            Player* loyal = NULL; Player* rebel1 = NULL; Player* rebel2 = NULL; Player* rene = NULL;
            for (int i = 0; i < g.seatCount(); ++i) {
                Player* p = g.seatAt(i);
                if (p == NULL) continue;
                if (p->identity == ID_LOYALIST) loyal = p;
                else if (p->identity == ID_REBEL) { if (rebel1 == NULL) rebel1 = p; else rebel2 = p; }
                else if (p->identity == ID_RENEGADE) rene = p;
            }
            vr.check(lord != NULL && loyal != NULL && rebel1 != NULL && rebel2 != NULL && rene != NULL,
                     "v128 belief: identity roles found");
            vr.check(!g.omniscientAI, "v128 belief: omniscientAI defaults to false");
            if (loyal && rebel1 && rebel2 && rene) {
                // 开局：所有非主公 lordStance = 0
                vr.check(loyal->lordStance == 0 && rebel1->lordStance == 0 && rene->lordStance == 0,
                         "v128 belief: lordStance starts at 0");
                // 反贼知道主公是敌人；主公/忠臣不知道谁是忠臣（未表明 = 0，可作为目标但不算严格友方）
                vr.check(g.aiHostility(rebel1, lord) > 0, "v128 belief: rebel treats lord as enemy");
                vr.check(g.aiHostility(loyal, lord) < 0, "v128 belief: loyalist treats lord as ally");
                vr.check(g.aiHostility(lord, loyal) == 0, "v128 belief: lord does not know loyalist at start");
                vr.check(!g.aiIsAlly(lord, loyal) && g.aiIsFoe(lord, loyal),
                         "v128 belief: unknown player is a legal target, not a protected ally");
                vr.check(g.aiHostility(rebel1, rebel2) == 0, "v128 belief: rebels do not know each other at start");
                vr.check(g.aiIsAlly(lord, lord) && !g.aiIsFoe(lord, lord), "v128 belief: self is always ally");
                // 反贼攻击主公（真实伤害路径）：lordStance 下降并越过“跳反”阈值
                int lordHpBefore = lord->hp;
                {
                    ScopedCoutCapture cap;
                    DamageSourceGuard dsg(&g, rebel1);
                    lord->takeDamage(1);
                }
                vr.check(lord->hp == lordHpBefore - 1, "v128 belief: rebel damage to lord applied");
                vr.check(rebel1->lordStance <= -10, "v128 belief: attacking lord marks actor as exposed rebel");
                vr.check(g.aiHostility(lord, rebel1) >= 100, "v128 belief: lord now sees attacker as enemy");
                vr.check(g.aiHostility(loyal, rebel1) >= 100, "v128 belief: loyalist now sees attacker as enemy");
                vr.check(g.aiHostility(rene, rebel1) > 0, "v128 belief: renegade now sees attacker as enemy");
                vr.check(g.aiHostility(rebel2, rebel1) < 0, "v128 belief: fellow rebel sees exposed rebel as ally");
                vr.check(g.aiHostility(rebel1, rebel2) == 0, "v128 belief: attacker still doesn't know fellow rebel");
                // 主公选目标：已跳反者优先于身份未明者（【乐不思蜀】无距离限制，覆盖所有其他角色）
                Player* chosen = g.aiPickTarget(lord, CARD_LEBUSISHU);
                vr.check(chosen == rebel1, "v128 belief: lord targets exposed rebel over unknown players");
                // 忠臣 AI 救援主公（真实濒死流程）：lordStance 上升并越过“表忠”阈值
                lord->hp = 0;
                Card tao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                vr.check(tao.uid > 0, "v128 belief: Tao card found for rescue");
                loyal->gainCard(tao, true);
                {
                    ScopedCoutCapture cap;
                    g.resolveDyingState(lord);
                }
                vr.check(lord->hp > 0 && !lord->isDead, "v128 belief: loyalist AI rescues dying lord");
                vr.check(loyal->lordStance >= 10, "v128 belief: rescuing lord marks actor as exposed loyalist");
                vr.check(g.aiIsAlly(lord, loyal), "v128 belief: lord now treats rescuer as ally");
                vr.check(g.aiHostility(rebel1, loyal) > 0, "v128 belief: exposed loyalist is enemy to rebels");
                // 全知视角开关：开启后退化为真实身份，关闭后恢复公开信息信念
                g.omniscientAI = true;
                vr.check(g.aiHostility(lord, loyal) < 0 && g.aiHostility(lord, rebel1) > 0,
                         "v128 belief: omniscientAI=true falls back to true identities");
                vr.check(g.aiIsAlly(rebel1, rebel2), "v128 belief: omniscientAI=true rebels see each other as allies");
                g.omniscientAI = false;
                vr.check(g.aiHostility(lord, rebel1) > 0 && !g.aiIsAlly(rebel1, rebel2),
                         "v128 belief: switching back restores public-info beliefs");
            }
        }
        // (c) 身份局 AI 对局日志脱敏：结算（"本 局 结 算"）之前的输出不得泄漏任何身份/阵营判断词
        {
            const char* forbidden[] = { "队友", "敌方", "敌人", "忠臣", "反贼", "内奸", "同阵营", "盟友", "己方" };
            int checkedGames = 0, leakCount = 0;
            string firstLeak;
            for (int mi = 3; mi <= 4; ++mi) {
                for (int k = 0; k < 4; ++k) {
                    uint64_t seed = deriveSeed(0x1D0E2026ULL, (uint64_t)(mi * 100 + k + 1));
                    string t, e;
                    bool ok = runGameCaptured(seed, mi, false, t, e);
                    string tag = string(modeKey(mi)) + "#" + to_string(k);
                    vr.check(ok, "v128 log sanitize: game ok (" + tag + "): " + e);
                    if (!ok) continue;
                    size_t cut = t.find("本 局 结 算");
                    vr.check(cut != string::npos, "v128 log sanitize: settlement marker present (" + tag + ")");
                    string pre = (cut == string::npos) ? t : t.substr(0, cut);
                    ++checkedGames;
                    for (size_t w = 0; w < sizeof(forbidden) / sizeof(forbidden[0]); ++w) {
                        size_t p = pre.find(forbidden[w]);
                        if (p == string::npos) continue;
                        ++leakCount;
                        if (firstLeak.empty()) {
                            size_t ls = pre.rfind('\n', p);
                            size_t le = pre.find('\n', p);
                            size_t from = (ls == string::npos) ? 0 : ls + 1;
                            firstLeak = string("word=") + forbidden[w] + " line="
                                + pre.substr(from, (le == string::npos ? pre.size() : le) - from);
                        }
                    }
                }
            }
            vr.check(checkedGames >= 8, "v128 log sanitize: captured identity games (" + to_string(checkedGames) + ")");
            vr.check(leakCount == 0, "v128 log sanitize: no identity-leaking words before settlement (leaks="
                     + to_string(leakCount) + ", first: " + firstLeak + ")");
        }
        // (d) 快照 v5：保存/恢复 lordStance 与 omniscientAI；拒绝旧版本（含 v4）、越界 lordStance 与非法 omniscientAI 标志
        {
            Game g(0x542);
            g.modePreset = true;
            g.setMode(ModeRegistry::get(3));
            {
                ScopedCoutCapture cap;
                g.setupIdentitySeats();
                g.assignIdentities(5, 1);
            }
            g.p1->lordStance = 0;
            g.p2->lordStance = -37;
            g.seatAt(2)->lordStance = 58;
            g.omniscientAI = true;
            string snap = g.saveSnapshot();
            vr.check(snap.compare(0, 15, "SGS_SNAPSHOT 5\n") == 0, "v128 snapshot: header is SGS_SNAPSHOT 5");
            Game g2(0);
            string err;
            vr.check(g2.loadSnapshot(snap, &err), "v128 snapshot: v5 loads: " + err);
            vr.check(g2.omniscientAI, "v128 snapshot: omniscientAI restored");
            vr.check(g2.p2->lordStance == -37 && g2.seatAt(2)->lordStance == 58, "v128 snapshot: lordStance restored");
            vr.check(g2.saveSnapshot() == snap, "v128 snapshot: v5 round-trip stable");
            string ierr;
            vr.check(g2.validateInvariants(&ierr), "v128 snapshot: loaded state invariants: " + ierr);
            // 拒绝旧版本 v2 与 v4
            string v2 = snapshotSetVersion(snap, "2");
            Game g3(0);
            string err3;
            vr.check(!g3.loadSnapshot(v2, &err3), "v128 snapshot: rejects v2 snapshot");
            vr.check(err3.find("unsupported snapshot version: 2") != string::npos,
                     "v128 snapshot: v2 error message: " + err3);
            string v4 = snapshotSetVersion(snap, "4");
            Game g3b(0);
            string err3b;
            vr.check(!g3b.loadSnapshot(v4, &err3b), "v140 snapshot: rejects legacy v4 snapshot");
            vr.check(err3b.find("unsupported snapshot version: 4") != string::npos,
                     "v140 snapshot: v4 error message: " + err3b);
            // 拒绝越界 lordStance（v4 键值字段 lordStance=101）
            string bad = snapshotReplaceField(snap, "pflags", "lordStance", "101");
            vr.check(bad != snap, "v128 snapshot: pflags lordStance field located");
            Game g4(0);
            string err4;
            vr.check(!g4.loadSnapshot(bad, &err4), "v128 snapshot: rejects out-of-range lordStance");
            vr.check(err4.find("lordStance out of range") != string::npos,
                     "v128 snapshot: lordStance error message: " + err4);
            // 拒绝非法 omniscientAI 标志（v4 键值字段 omniscientAI=2）
            string badG = snapshotReplaceField(snap, "g", "omniscientAI", "2");
            vr.check(badG != snap, "v128 snapshot: g omniscientAI field located");
            Game g5(0);
            string err5;
            vr.check(!g5.loadSnapshot(badG, &err5), "v128 snapshot: rejects invalid omniscientAI flag");
            vr.check(err5.find("omniscientAI") != string::npos,
                     "v128 snapshot: omniscientAI error message: " + err5);
        }
    }
    { // 【v1.2.11】统一伤害上下文：DamageContextGuard 嵌套恢复 + dealSkillDamage 不误触发【奸雄】
        // (a) DamageContextGuard 内外层嵌套：来源/伤害牌/hasDamageCard 逐层设置与恢复
        {
            Game g(0x570);
            Card outerCard = g.drawPile.back();
            Card deepCard = g.drawPile[g.drawPile.size() - 2];
            vr.check(!g.hasDamageCard && g.currentDamageSource == NULL && g.currentDamageCard.uid == 0,
                     "v1211 damage context: initial state clean");
            {
                DamageContextGuard outerG(&g, g.p1, outerCard);
                vr.check(g.hasDamageCard && samePhysicalCard(g.currentDamageCard, outerCard) && g.currentDamageSource == g.p1,
                         "v1211 damage context: card overload sets source/card/hasCard");
                {
                    DamageContextGuard skillG(&g, g.p2);
                    vr.check(!g.hasDamageCard && g.currentDamageSource == g.p2 && g.currentDamageCard.uid == 0,
                             "v1211 damage context: no-card overload clears damage card & sets source");
                    {
                        DamageContextGuard deepG(&g, g.p1, deepCard);
                        vr.check(g.hasDamageCard && samePhysicalCard(g.currentDamageCard, deepCard) && g.currentDamageSource == g.p1,
                                 "v1211 damage context: innermost guard overrides outer context");
                    }
                    vr.check(!g.hasDamageCard && g.currentDamageSource == g.p2 && g.currentDamageCard.uid == 0,
                             "v1211 damage context: inner guard restored after innermost leaves");
                }
                vr.check(g.hasDamageCard && samePhysicalCard(g.currentDamageCard, outerCard) && g.currentDamageSource == g.p1,
                         "v1211 damage context: outer guard restored after inner leaves");
            }
            vr.check(!g.hasDamageCard && g.currentDamageSource == NULL && g.currentDamageCard.uid == 0,
                     "v1211 damage context: state clean after outer guard leaves");
            string err;
            vr.check(g.validateInvariants(&err), "v1211 damage context invariants: " + err);
        }
        // (b) dealSkillDamage 对曹操：绝不触发【奸雄】，且不破坏外层 currentDamageCard/currentDamageSource
        {
            Game g(0x571);
            General* cc = findGeneral(predJianxiong);
            vr.check(cc != NULL, "v1211 dealSkillDamage: Cao Cao exists");
            if (cc != NULL) {
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                g.p2->setGeneral(cc);
                Card outerCard = g.drawPile.back();
                int hp2 = g.p2->hp;
                string out;
                {
                    DamageContextGuard outerG(&g, g.p1, outerCard);
                    {
                        ScopedCoutCapture cap;
                        g.dealSkillDamage(g.p1, g.p2, 1);
                        out = cap.text();
                    }
                    vr.check(g.p2->hp == hp2 - 1, "v1211 dealSkillDamage: target takes 1 damage");
                    vr.check(out.find("奸雄") == std::string::npos, "v1211 dealSkillDamage: skill damage never triggers Jianxiong");
                    vr.check(g.p2->handCards.empty(), "v1211 dealSkillDamage: Cao Cao gains no damage card");
                    vr.check(g.hasDamageCard && samePhysicalCard(g.currentDamageCard, outerCard) && g.currentDamageSource == g.p1,
                             "v1211 dealSkillDamage: outer damage context preserved");
                }
                vr.check(!g.hasDamageCard && g.currentDamageSource == NULL && g.currentDamageCard.uid == 0,
                         "v1211 dealSkillDamage: context clean after outer scope");
                // 无来源技能/环境伤害（source=NULL）：伤害生效且不触发奸雄
                int hp2b = g.p2->hp;
                string out2;
                {
                    ScopedCoutCapture cap;
                    g.dealSkillDamage(NULL, g.p2, 1);
                    out2 = cap.text();
                }
                vr.check(g.p2->hp == hp2b - 1, "v1211 dealSkillDamage: sourceless damage applied");
                vr.check(out2.find("奸雄") == std::string::npos && g.p2->handCards.empty(),
                         "v1211 dealSkillDamage: sourceless damage does not trigger Jianxiong");
                // 防御性边界：空目标/非正伤害不改变任何状态；属性伤害沿用 takeDamage 语义
                int hp2c = g.p2->hp;
                g.dealSkillDamage(g.p1, NULL, 1);
                g.dealSkillDamage(g.p1, g.p2, 0);
                vr.check(g.p2->hp == hp2c, "v1211 dealSkillDamage: NULL target / non-positive damage ignored");
                string err;
                vr.check(g.validateInvariants(&err), "v1211 dealSkillDamage invariants: " + err);
            }
        }
        // (c) 真实技能入口：反间对曹操不触发奸雄，外层伤害上下文原样恢复（不被拿走/清空）
        {
            Game g(0x572);
            General* zy = findGeneral(predFanjian);
            General* cc = findGeneral(predJianxiong);
            vr.check(zy != NULL && cc != NULL, "v1211 fanjian+jianxiong: generals exist");
            if (zy != NULL && cc != NULL) {
                g.p1->setGeneral(zy); g.p2->setGeneral(cc);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card spade = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                Card heart = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                vr.check(spade.uid > 0 && heart.uid > 0, "v1211 fanjian+jianxiong: setup cards found");
                if (spade.uid > 0 && heart.uid > 0) {
                    g.p1->gainCard(spade, true);
                    g.p1->gainCard(heart, true);
                    Card outerCard = g.drawPile.back();
                    int hp2 = g.p2->hp;
                    bool used = false;
                    string out;
                    {
                        DamageContextGuard outerG(&g, g.p1, outerCard);
                        {
                            ScopedCoutCapture cap;
                            used = g.useFanjianSkill(g.p1);
                            out = cap.text();
                        }
                        vr.check(used && g.p2->hp == hp2 - 1, "v1211 fanjian+jianxiong: Fanjian deals 1 damage");
                        vr.check(out.find("奸雄") == std::string::npos, "v1211 fanjian+jianxiong: Jianxiong not triggered");
                        vr.check(g.p2->handCards.size() == 1 && samePhysicalCard(g.p2->handCards[0], spade),
                                 "v1211 fanjian+jianxiong: Cao Cao holds only the shown card");
                        vr.check(g.hasDamageCard && samePhysicalCard(g.currentDamageCard, outerCard) && g.currentDamageSource == g.p1,
                                 "v1211 fanjian+jianxiong: outer damage context preserved across skill");
                    }
                    vr.check(!g.hasDamageCard && g.currentDamageSource == NULL && g.currentDamageCard.uid == 0,
                             "v1211 fanjian+jianxiong: context restored after Fanjian");
                    string err;
                    vr.check(g.validateInvariants(&err), "v1211 fanjian+jianxiong invariants: " + err);
                }
            }
        }
        // (d) 技能伤害嵌套：反间（周瑜→夏侯惇）→ 刚烈（夏侯惇→周瑜），结束后上下文干净
        {
            Game g(0x573);
            General* zy = findGeneral(predFanjian);
            General* xhd = findGeneral(predGanglie);
            vr.check(zy != NULL && xhd != NULL, "v1211 fanjian+ganglie: generals exist");
            if (zy != NULL && xhd != NULL) {
                g.p1->setGeneral(zy); g.p2->setGeneral(xhd);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card spade = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                Card heart = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                Card judgeCard = takeCardMatching(g, [](const Card& c) { return c.suit != SUIT_HEART; });
                vr.check(spade.uid > 0 && heart.uid > 0 && judgeCard.uid > 0, "v1211 fanjian+ganglie: setup cards found");
                if (spade.uid > 0 && heart.uid > 0 && judgeCard.uid > 0) {
                    g.p1->gainCard(spade, true);
                    g.p1->gainCard(heart, true);
                    g.drawPile.push_back(judgeCard); // 判定牌：非红桃 → 刚烈生效
                    int hp1 = g.p1->hp, hp2 = g.p2->hp;
                    string out;
                    {
                        ScopedCoutCapture cap;
                        g.useFanjianSkill(g.p1);
                        out = cap.text();
                    }
                    vr.check(out.find("刚烈") != std::string::npos, "v1211 fanjian+ganglie: nested Ganglie triggered");
                    vr.check(g.p2->hp == hp2 - 1 && g.p1->hp == hp1 - 1, "v1211 fanjian+ganglie: both damages applied");
                    vr.check(!g.hasDamageCard && g.currentDamageSource == NULL && g.currentDamageCard.uid == 0,
                             "v1211 fanjian+ganglie: nested skill damage leaves context clean");
                    string err;
                    vr.check(g.validateInvariants(&err), "v1211 fanjian+ganglie invariants: " + err);
                }
            }
        }
    }
    { // 【v1.2.12】GeneralRegistry 0..27 名称/势力/体力/标将池顺序锁定（按势力拆分后注册下标不得漂移）
        struct ExpectedGeneral { const char* name; int faction; int maxHp; bool inPool; };
        static const ExpectedGeneral expected[28] = {
            { "无名武将", 0, 5, false },  // 0
            { "关羽", 2, 4, true },      // 1
            { "张飞", 2, 4, true },      // 2
            { "赵云", 2, 4, true },      // 3
            { "马超", 2, 4, true },      // 4
            { "黄忠", 2, 4, true },      // 5
            { "孙权", 3, 4, true },      // 6
            { "甘宁", 3, 4, true },      // 7
            { "黄盖", 3, 4, true },      // 8
            { "甄姬", 1, 3, true },      // 9
            { "郭嘉", 1, 3, true },      // 10
            { "曹操", 1, 4, true },      // 11
            { "张辽", 1, 4, true },      // 12
            { "诸葛亮", 2, 3, true },    // 13
            { "吕布", 0, 4, true },      // 14
            { "夏侯惇", 1, 4, true },    // 15
            { "陆逊", 3, 3, true },      // 16
            { "司马懿", 1, 3, true },    // 17
            { "许褚", 1, 4, true },      // 18
            { "大乔", 3, 3, true },      // 19
            { "袁术", 0, 4, true },      // 20
            { "刘备", 2, 4, true },      // 21
            { "黄月英", 2, 3, true },    // 22
            { "孙尚香", 3, 3, true },    // 23
            { "吕蒙", 3, 4, true },      // 24
            { "华佗", 0, 3, true },      // 25
            { "貂蝉", 0, 3, true },      // 26
            { "周瑜", 3, 3, true },      // 27
        };
        vr.check(GeneralRegistry::count() == 28, "v1212 general registry: exactly 28 entries");
        bool orderOk = true;
        for (int i = 0; i < 28; ++i) {
            General* gen = GeneralRegistry::get(i);
            if (gen == NULL || gen->name() != expected[i].name || gen->faction() != expected[i].faction
                || gen->maxHp() != expected[i].maxHp || gen->inStandardPool() != expected[i].inPool) {
                orderOk = false;
            }
        }
        vr.check(orderOk, "v1212 general registry: index 0..27 name/faction/maxHp/pool order locked");
        // 标将池 27 名具名武将（不含 0 号占位）且顺序与注册表一致
        GeneralPool* stdp = GeneralPoolRegistry::standard();
        bool stdOk = (stdp != NULL && stdp->size() == 27);
        vr.check(stdp != NULL && stdp->size() == 27, "v1212 general registry: standard pool has 27 named generals");
        if (stdp != NULL) {
            for (int k = 0; k < 27 && k < stdp->size(); ++k) {
                if (stdp->members[k] != k + 1) { stdOk = false; break; }
            }
        }
        vr.check(stdOk, "v1212 general registry: standard pool indices are 1..27 in order");
        // 性别/关键技能标签抽查（防止按势力拆分时遗漏或互换）
        vr.check(GeneralRegistry::get(0) != NULL && !GeneralRegistry::get(0)->inStandardPool()
                 && GeneralRegistry::get(1)->convertTag() == "武圣"
                 && GeneralRegistry::get(3)->convertTag() == "龙胆"
                 && GeneralRegistry::get(13)->hasGuanxing() && GeneralRegistry::get(13)->hasKongcheng()
                 && GeneralRegistry::get(27)->hasYingzi() && GeneralRegistry::get(27)->isFanjian()
                 && GeneralRegistry::get(9)->isQingguo() && GeneralRegistry::get(11)->isJianxiong()
                 && GeneralRegistry::get(14)->isWushuang() && GeneralRegistry::get(20)->hasWeidi()
                 && GeneralRegistry::get(23)->isFemale() && GeneralRegistry::get(26)->isFemale()
                 && !GeneralRegistry::get(1)->isFemale(),
                 "v1212 general registry: key skill flags survived faction split");
    }
}
