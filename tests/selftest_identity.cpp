#include "selftest_common.h"

// ==================== 身份局场景矩阵（5/8 人身份/胜负/群体锦囊/主公技/终局口径） ====================
// v1.2.11 从 tests/selftest.cpp 的 runVerify() 拆出（行为零变化）；由 runVerify() 调用。
void runVerifyIdentity(VerifyResult& vr) {
    { // 身份局：5 人 / 8 人身份分配、同阵营判定、多人群体锦囊与结算
        // (a) 5 人身份局座位/身份/体力上限
        Game g(0x520);
        g.modePreset = true;
        g.setMode(ModeRegistry::get(3));
        {
            ScopedCoutCapture cap;
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        vr.check(g.seatCount() == 5, "identity5: 5 seats created");
        vr.check(g.p1->isLord && g.p1->identity == ID_LORD, "identity5: seat 1 is lord");
        vr.check(g.p1->maxHp == g.p1->general->maxHp() + 1, "identity5: lord maxHp +1");
        int cntLord = 0, cntLoyal = 0, cntRebel = 0, cntRene = 0;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL) continue;
            if (p->identity == ID_LORD) cntLord++;
            else if (p->identity == ID_LOYALIST) cntLoyal++;
            else if (p->identity == ID_REBEL) cntRebel++;
            else if (p->identity == ID_RENEGADE) cntRene++;
        }
        vr.check(cntLord == 1 && cntLoyal == 1 && cntRebel == 2 && cntRene == 1,
                 "identity5: 1 lord, 1 loyalist, 2 rebels, 1 renegade");
        vr.check(g.identityWinner() == IDW_NONE, "identity5: game not over at start");
        // 5 人身份同阵营关系
        Player* loyal = NULL; Player* rebel1 = NULL; Player* rebel2 = NULL; Player* rene = NULL;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p->identity == ID_LOYALIST) loyal = p;
            else if (p->identity == ID_REBEL) { if (!rebel1) rebel1 = p; else rebel2 = p; }
            else if (p->identity == ID_RENEGADE) rene = p;
        }
        vr.check(loyal != NULL && rebel1 != NULL && rebel2 != NULL && rene != NULL, "identity5: roles found");
        if (loyal && rebel1 && rebel2 && rene) {
            vr.check(g.sameTeam(g.p1, loyal), "identity: lord and loyalist same side");
            vr.check(!g.sameTeam(g.p1, rebel1), "identity: lord and rebel enemies");
            vr.check(g.sameTeam(rebel1, rebel2), "identity: rebels same side");
            vr.check(!g.sameTeam(rene, g.p1) && !g.sameTeam(rene, rebel1) && !g.sameTeam(loyal, rene),
                     "identity: renegade is alone");
        }
        string ierr;
        vr.check(g.validateInvariants(&ierr), "identity5 setup invariants: " + ierr);
        // (b) 身份局群体锦囊命中除使用者外全部角色
        for (int i = 0; i < g.seatCount(); ++i) { Player* p = g.seatAt(i); if (p) p->isAI = true; }
        g.p1->handCards.clear();
        Card nm = takeCardMatching(g, [](const Card& c) { return c.type == CARD_NANMANRUQIN; });
        vr.check(nm.uid > 0, "identity5: Nanman card found");
        g.p1->gainCard(nm, true);
        int hpBefore[5];
        for (int i = 0; i < 5; ++i) hpBefore[i] = g.seatAt(i)->hp;
        {
            ScopedCoutCapture cap;
            g.useNanman(g.p1, g.seatAt(1));
        }
        for (int i = 1; i < 5; ++i) {
            vr.check(g.seatAt(i)->hp == hpBefore[i] - 1,
                     "identity5 Nanman hits seat " + std::to_string(i + 1));
        }
        vr.check(g.p1->hp == hpBefore[0], "identity5 Nanman does not hit user");
        vr.check(g.validateInvariants(&ierr), "identity5 Nanman invariants: " + ierr);
        // (c) 身份局桃园结义回复所有存活角色
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL || p->isDead) continue;
            p->hp = p->maxHp - 1;
        }
        Card ty = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAOYUAN; });
        vr.check(ty.uid > 0, "identity5: Taoyuan card found");
        g.p1->gainCard(ty, true);
        {
            ScopedCoutCapture cap;
            g.useTaoyuan(g.p1, g.seatAt(1));
        }
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p != NULL && !p->isDead) vr.check(p->hp == p->maxHp, "identity5 Taoyuan heals seat " + std::to_string(i + 1));
        }
        vr.check(g.validateInvariants(&ierr), "identity5 Taoyuan invariants: " + ierr);
    }
    { // 身份局胜负判定口径（主公存活清场 / 主公阵亡 / 仅剩内奸 / 同归于尽）
        Game g(0x525);
        g.setMode(ModeRegistry::get(3));
        {
            ScopedCoutCapture cap;
            g.setupIdentitySeats();
            g.assignIdentities(5, 1);
        }
        Player* rebel = NULL; Player* rene = NULL;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL) continue;
            if (p->identity == ID_REBEL && rebel == NULL) rebel = p;
            if (p->identity == ID_RENEGADE) rene = p;
        }
        vr.check(rebel != NULL && rene != NULL, "identityWinner setup roles found");
        // 主公存活、反贼与内奸全部阵亡 → 主公+忠臣胜
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL) continue;
            if (p->identity == ID_REBEL || p->identity == ID_RENEGADE) p->isDead = true;
        }
        vr.check(g.identityWinner() == IDW_LORD_SIDE, "identityWinner: lord side wins when rebels and renegade dead");
        // 主公阵亡且场上仅剩内奸 → 内奸胜
        g.p1->isDead = true;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p == NULL) continue;
            p->isDead = (p != rene);
        }
        vr.check(g.identityWinner() == IDW_RENEGADE, "identityWinner: renegade wins when sole survivor");
        // 主公阵亡且另有存活者 → 反贼胜
        Player* other = NULL;
        for (int i = 0; i < g.seatCount(); ++i) {
            Player* p = g.seatAt(i);
            if (p != NULL && p != rene && p != g.p1) { other = p; break; }
        }
        vr.check(other != NULL, "identityWinner: another player found");
        if (other != NULL) other->isDead = false;
        vr.check(g.identityWinner() == IDW_REBELS, "identityWinner: rebels win when lord dead with others alive");
        // 全员阵亡 → 平局
        for (int i = 0; i < g.seatCount(); ++i) { Player* p = g.seatAt(i); if (p) p->isDead = true; }
        vr.check(g.identityWinner() == IDW_NONE, "identityWinner: all dead is a draw");
    }
    { // 身份局 5 人 / 8 人全 AI 对局能完整结算（多种子）
        for (int mi = 3; mi <= 4; ++mi) {
            for (int k = 0; k < 3; ++k) {
                uint64_t seed = deriveSeed(0x1DEA2026ULL, (uint64_t)(mi * 10 + k + 1));
                string t, e;
                bool ok = runGameCaptured(seed, mi, false, t, e);
                string tag = std::string(modeKey(mi)) + "#" + std::to_string(k);
                vr.check(ok, "identity full game ok (" + tag + "): " + e);
                vr.check(t.find("本 局 结 算") != std::string::npos, "identity full game reaches settlement (" + tag + ")");
            }
        }
    }
    { // 【v1.2.9】(D) 身份局 5/8 人多人结算、主公技/伪帝、终局全口径
        // (d1) 5/8 人身份局：五谷丰登（含无懈抵消1目标）、桃园结义（含无懈）、铁索连环多人传导、无懈反无懈链
        {
            Game g(0x590);
            setupIdentity8(g);
            Card wg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUGU; });
            Card wx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            vr.check(wg.uid > 0 && wx.uid > 0, "v129 id8 wugu: setup cards found");
            g.p1->gainCard(wg, true);
            g.seatAt(1)->isAI = false; // 2 号位玩家忠臣持有无懈：放过主公/2忠，无懈 4 号位反贼的五谷
            g.seatAt(1)->gainCard(wx, true);
            g.currentTurnPlayer = g.p1;
            size_t discBefore = g.discardPile.size();
            std::vector<InputAction> acts;
            acts.push_back(InputAction{0, 0, ""}); // seat1(主) 不无懈
            acts.push_back(InputAction{0, 0, ""}); // seat2(自己) 不无懈
            acts.push_back(InputAction{0, 0, ""}); // seat3(忠) 不无懈
            acts.push_back(InputAction{0, 1, ""}); // seat4(反) 使用无懈
            acts.push_back(InputAction{0, 1, ""}); // 选择唯一一张无懈
            acts.push_back(InputAction{0, 1, ""}); // seat2 挑选亮出牌第 1 张
            ReplayInput in(acts);
            ScopedConsoleInput inputGuard(&in);
            {
                ScopedCoutCapture cap;
                g.useWugu(g.p1, NULL);
            }
            int gotOne = 0, gotZero = 0;
            for (int i = 0; i < 8; ++i) {
                if (g.seatAt(i)->handCards.size() == 1) ++gotOne;
                else if (g.seatAt(i)->handCards.empty()) ++gotZero;
            }
            vr.check(gotOne == 7 && gotZero == 1 && g.seatAt(3)->handCards.empty(),
                     "v129 id8 wugu: 7 players draw 1 each, 1 Wuxie-negated rebel gets 0");
            vr.check(g.discardPile.size() == discBefore + 3,
                     "v129 id8 wugu: Wugu + Wuxie + 1 untaken card all enter discardPile");
            vr.check(!g.p1->knownOppHand.empty(), "v129 id8 wugu: revealed cards tracked in knownOppHand");
            string err;
            vr.check(g.validateInvariants(&err), "v129 id8 wugu invariants: " + err);
        }
        {
            // 8 人身份局桃园结义 + AI 无懈残血敌方回复；另测 8 人局无中生有 AI 无懈/反无懈链
            Game g(0x591);
            setupIdentity8(g);
            Card ty = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAOYUAN; });
            Card wx1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            Card wz = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUZHONGSHENGYOU; });
            Card wx2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            Card wx3 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
            vr.check(ty.uid > 0 && wx1.uid > 0 && wz.uid > 0 && wx2.uid > 0 && wx3.uid > 0,
                     "v129 id8 taoyuan+wuxie: setup cards found");
            for (int i = 0; i < 8; ++i) g.seatAt(i)->hp = g.seatAt(i)->maxHp - 1;
            g.p1->hp = 1; // 残血主公 → 反贼 AI 会无懈其桃园回复
            g.p1->gainCard(ty, true);
            g.seatAt(3)->gainCard(wx1, true); // 4号位反贼无懈主公桃园
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.useTaoyuan(g.p1, NULL);
            }
            vr.check(g.p1->hp == 1 && g.seatAt(3)->handCards.empty(),
                     "v129 id8 taoyuan: rebel AI Wuxie negates low-hp lord heal");
            int healedOthers = 0;
            for (int i = 1; i < 8; ++i) if (g.seatAt(i)->hp == g.seatAt(i)->maxHp) ++healedOthers;
            vr.check(healedOthers == 7, "v129 id8 taoyuan: remaining 7 injured players all healed");
            // 8 人局无懈 → 反无懈链（反贼无懈主公无中生有，忠臣反无懈救回）
            g.p1->gainCard(wz, true);
            g.seatAt(4)->gainCard(wx2, true); // 5号位反贼无懈
            g.seatAt(1)->gainCard(wx3, true); // 2号位忠臣反无懈
            {
                ScopedCoutCapture cap;
                g.useWuzhongshengyou(g.p1);
            }
            vr.check(g.p1->handCards.size() == 2, "v129 id8 wuxie chain: counter-Wuxie restores Wuzhongshengyou draw 2");
            vr.check(g.seatAt(4)->handCards.empty() && g.seatAt(1)->handCards.empty(),
                     "v129 id8 wuxie chain: both Wuxie cards consumed in chain");
            string err;
            vr.check(g.validateInvariants(&err), "v129 id8 taoyuan+wuxie invariants: " + err);
        }
        {
            Game g(0x592);
            setupIdentity8(g);
            Card ts = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TIESUO; });
            vr.check(ts.uid > 0, "v129 id8 tiesuo: card found");
            g.p1->gainCard(ts, true);
            g.currentTurnPlayer = g.p1;
            {
                ScopedCoutCapture cap;
                g.useTiesuo(g.p1, NULL, 1);
            }
            int chainedCount = 0;
            for (int i = 0; i < 8; ++i) if (g.seatAt(i)->chained) ++chainedCount;
            vr.check(chainedCount == 2, "v129 id8 tiesuo: AI chains 2 enemy targets in 8p identity");
            // 额外再横置 2 人并从 1 人起传导雷电伤害，共 4 人受 1 伤且全部重置
            g.seatAt(5)->chained = true;
            g.seatAt(6)->chained = true;
            Player* firstChained = NULL;
            int totalBefore = 0;
            for (int i = 0; i < 8; ++i) {
                totalBefore += g.seatAt(i)->hp;
                if (g.seatAt(i)->chained && firstChained == NULL) firstChained = g.seatAt(i);
            }
            int totalChained = 0;
            for (int i = 0; i < 8; ++i) if (g.seatAt(i)->chained) ++totalChained;
            if (firstChained != NULL) {
                ScopedCoutCapture cap;
                g.shaStrike(g.p1, firstChained, 0, false, ELEM_THUNDER, NULL);
            }
            int totalAfter = 0, stillChained = 0;
            for (int i = 0; i < 8; ++i) { totalAfter += g.seatAt(i)->hp; if (g.seatAt(i)->chained) ++stillChained; }
            vr.check(totalAfter == totalBefore - totalChained && stillChained == 0,
                     "v129 id8 tiesuo: thunder damage propagates across all chained players & unchains all");
            string err;
            vr.check(g.validateInvariants(&err), "v129 id8 tiesuo invariants: " + err);
        }
        // (d2) 主公技（激将 / 护驾 / 救援）与袁术【伪帝】复制主公技
        {
            General* liubei = findGeneral(predJijiang);
            General* caocao = findGeneral(predHujia);
            General* sunquan = findGeneral(predJiuyuan);
            General* yuanshu = findGeneral(predWeidi);
            General* zhangfei = findGeneral(predZhangFei); // 蜀
            General* guojia = findGeneral(predGuoJia);     // 魏
            General* ganning = findGeneral(predGanNing);   // 吴
            vr.check(liubei && caocao && sunquan && yuanshu && zhangfei && guojia && ganning,
                     "v129 lord skills: all generals exist");
            if (liubei && caocao && sunquan && yuanshu && zhangfei && guojia && ganning) {
                // 刘备主公【激将】+ 袁术【伪帝】复制激将
                {
                    Game g(0x593);
                    setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
                    g.p1->setGeneral(liubei);
                    g.seatAt(1)->setGeneral(zhangfei); // 蜀忠臣
                    g.seatAt(2)->setGeneral(yuanshu);  // 反贼袁术（伪帝复制激将）
                    g.seatAt(3)->setGeneral(zhangfei); // 蜀反贼（配合袁术）
                    vr.check(g.hasJijiangActive(g.p1) && g.hasJijiangActive(g.seatAt(2)),
                             "v129 jijiang+weidi: both Liu Bei lord and Yuan Shu Weidi have Jijiang");
                    Card sha1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                    Card sha2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                    g.seatAt(1)->gainCard(sha1, true);
                    g.seatAt(3)->gainCard(sha2, true);
                    int hp5 = g.seatAt(4)->hp, hp2 = g.seatAt(1)->hp;
                    bool ok1 = false, ok2 = false;
                    {
                        ScopedCoutCapture cap;
                        ok1 = g.useJijiang(g.p1, g.seatAt(4));       // 刘备借张飞杀打 seat5（距离 1）
                        ok2 = g.useJijiang(g.seatAt(2), g.seatAt(1)); // 袁术伪帝借蜀反贼杀打 seat2（距离 1）
                    }
                    vr.check(ok1 && g.seatAt(4)->hp == hp5 - 1 && g.seatAt(1)->handCards.empty(),
                             "v129 jijiang: Shu loyalist supplies Sha for Liu Bei");
                    vr.check(ok2 && g.seatAt(1)->hp == hp2 - 1 && g.seatAt(3)->handCards.empty(),
                             "v129 jijiang+weidi: Yuan Shu Weidi copies Jijiang and uses Shu rebel's Sha");
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 jijiang+weidi invariants: " + err);
                }
                // 曹操主公【护驾】+ 袁术【伪帝】复制护驾
                {
                    Game g(0x594);
                    setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
                    g.p1->setGeneral(caocao);
                    g.seatAt(1)->setGeneral(guojia);  // 魏忠臣
                    g.seatAt(2)->setGeneral(yuanshu); // 反贼袁术（伪帝复制护驾）
                    g.seatAt(3)->setGeneral(guojia);  // 魏反贼
                    vr.check(g.hasHujiaActive(g.p1) && g.hasHujiaActive(g.seatAt(2)),
                             "v129 hujia+weidi: both Cao Cao lord and Yuan Shu Weidi have Hujia");
                    Card shan1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                    Card shan2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                    g.seatAt(1)->gainCard(shan1, true);
                    g.seatAt(3)->gainCard(shan2, true);
                    int hp1 = g.p1->hp, hp3 = g.seatAt(2)->hp;
                    {
                        ScopedCoutCapture cap;
                        g.shaStrike(g.seatAt(4), g.p1, 1, false, ELEM_NONE, NULL);
                        g.shaStrike(g.p1, g.seatAt(2), 1, false, ELEM_NONE, NULL);
                    }
                    vr.check(g.p1->hp == hp1 && g.seatAt(1)->handCards.empty(),
                             "v129 hujia: Wei loyalist supplies Shan for Cao Cao");
                    vr.check(g.seatAt(2)->hp == hp3 && g.seatAt(3)->handCards.empty(),
                             "v129 hujia+weidi: Wei rebel supplies Shan for Yuan Shu Weidi");
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 hujia+weidi invariants: " + err);
                }
                // 孙权主公【救援】+ 袁术【伪帝】复制救援（吴势力桃回 2 血）
                {
                    Game g(0x595);
                    setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
                    g.p1->setGeneral(sunquan);
                    g.seatAt(1)->setGeneral(ganning); // 吴忠臣
                    g.seatAt(2)->setGeneral(yuanshu); // 反贼袁术（伪帝复制救援）
                    g.seatAt(3)->setGeneral(ganning); // 吴反贼
                    vr.check(g.hasJiuyuanActive(g.p1) && g.hasJiuyuanActive(g.seatAt(2)),
                             "v129 jiuyuan+weidi: both Sun Quan lord and Yuan Shu Weidi have Jiuyuan");
                    Card tao1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                    Card tao2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                    g.seatAt(1)->gainCard(tao1, true);
                    g.seatAt(3)->gainCard(tao2, true);
                    g.p1->hp = 0;
                    g.seatAt(2)->hp = 0;
                    {
                        ScopedCoutCapture cap;
                        g.resolveDyingState(g.p1);
                        g.resolveDyingState(g.seatAt(2));
                    }
                    vr.check(g.p1->hp == 2 && !g.p1->isDead, "v129 jiuyuan: Wu loyalist Tao heals Sun Quan +2");
                    vr.check(g.seatAt(2)->hp == 2 && !g.seatAt(2)->isDead, "v129 jiuyuan+weidi: Wu rebel Tao heals Yuan Shu +2");
                    // 袁术自身为主公时不自复制主公技
                    g.p1->setGeneral(yuanshu);
                    vr.check(!g.hasJijiangActive(g.p1) && !g.hasHujiaActive(g.p1) && !g.hasJiuyuanActive(g.p1),
                             "v129 weidi self-lord: Yuan Shu as lord has no lord skill to copy");
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 jiuyuan+weidi invariants: " + err);
                }
            }
        }
        // (d3) 身份局终局全口径：仅剩内奸单挑胜 / 全员阵亡平局(isGameOver=true) / 判定阶段闪电传导击杀主公立即终止回合
        {
            // 仅剩内奸存活：主公阵亡 → 内奸胜
            Game g(0x596);
            setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
            g.seatAt(1)->hp = 0; g.seatAt(2)->hp = 0; g.seatAt(3)->hp = 0;
            {
                ScopedCoutCapture cap;
                g.handleDeath(g.seatAt(1));
                g.handleDeath(g.seatAt(2));
                g.handleDeath(g.seatAt(3));
            }
            g.p1->hp = 1;
            {
                ScopedCoutCapture cap;
                g.shaStrike(g.seatAt(4), g.p1, 1, false, ELEM_NONE, NULL);
            }
            vr.check(g.p1->isDead && g.identityWinner() == IDW_RENEGADE,
                     "v129 identity endgame: lord dies with only renegade alive -> renegade wins");
            vr.check(g.mode->isGameOver(&g) && g.mode->pickWinner(&g) == g.seatAt(4),
                     "v129 identity endgame: ModeIdentity reports game over & renegade winner");
            string err;
            vr.check(g.validateInvariants(&err), "v129 identity renegade endgame invariants: " + err);
        }
        {
            // 全员阵亡平局：identityWinner()==IDW_NONE，但 isGameOver() 必须为 true，pickWinner()==NULL
            Game g(0x597);
            setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
            for (int i = 0; i < 5; ++i) {
                g.seatAt(i)->hp = 0;
                ScopedCoutCapture cap;
                g.handleDeath(g.seatAt(i));
            }
            vr.check(g.aliveSeatCount() == 0, "v129 identity all-dead: all 5 seats dead");
            vr.check(g.identityWinner() == IDW_NONE, "v129 identity all-dead: identityWinner is IDW_NONE (draw)");
            vr.check(g.mode->isGameOver(&g), "v129 identity all-dead: ModeIdentity::isGameOver returns true");
            vr.check(g.mode->pickWinner(&g) == NULL, "v129 identity all-dead: pickWinner returns NULL (draw)");
            string err;
            vr.check(g.validateInvariants(&err), "v129 identity all-dead invariants: " + err);
        }
        {
            // 判定阶段闪电命中横置反贼并传导击杀主公：回合立即终止（反贼不进入摸牌/出牌阶段）
            Game g(0x598);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Player* rebel = g.seatAt(1);
            Card sd = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
            Card sp5 = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.point >= 2 && c.point <= 9; });
            vr.check(sd.uid > 0 && sp5.uid > 0, "v129 judge lightning lord-death: setup cards found");
            rebel->judgeArea.push_back(sd);
            rebel->chained = true;
            g.p1->chained = true;
            g.p1->hp = 2; // 闪电 3 点传导必死；rebel 4 血存活
            g.drawPile.push_back(sp5);
            {
                ScopedCoutCapture cap;
                g.startTurn(rebel, g.p1);
            }
            vr.check(g.p1->isDead && g.identityWinner() == IDW_REBELS,
                     "v129 judge lightning lord-death: chained lightning kills lord, rebels win");
            vr.check(!rebel->isDead && rebel->handCards.empty(),
                     "v129 judge lightning lord-death: surviving rebel turn aborted before drawPhase");
            string err;
            vr.check(g.validateInvariants(&err), "v129 judge lightning lord-death invariants: " + err);
        }
    }
}
