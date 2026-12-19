#include "selftest_common.h"

// ==================== 规则场景矩阵（二）：官方 FAQ 扩展（v1.2.9 A/B/C：杀链路、武器防具、周瑜与拼点） ====================
// v1.2.11 从 tests/selftest.cpp 的 runVerify() 拆出（行为零变化）；由 runVerify() 调用。
void runVerifyFaqRules(VerifyResult& vr) {
    { // 【v1.2.9】(A) 【杀】结算链路：方天画戟+流离 / 方天+酒 / 青龙偃月刀转化追击与防具过滤 / 转化杀不误触方天
        // (a) 方天画戟多目标 + AI 大乔【流离】：不能转移给使用者/自己/主目标/其他已指定目标；转移出的新目标只结算一次
        {
            Game g(0x550);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_REBEL); // 2反(主目标) 3反(大乔) 4忠 5反
            General* daqiao = findGeneral(predLiuli);
            vr.check(daqiao != NULL, "v129 liuli+fangtian: Da Qiao exists");
            if (daqiao != NULL) {
                Player* p3 = g.seatAt(2);
                p3->setGeneral(daqiao);
                Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card cheap = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                vr.check(ft.uid > 0 && sha.uid > 0 && cheap.uid > 0, "v129 liuli+fangtian: setup cards found");
                g.p1->weapon = ft;
                g.p1->gainCard(sha, true);   // 唯一手牌
                p3->gainCard(cheap, true);   // 大乔唯一可弃牌
                int hp0 = g.p1->hp, hp2 = g.seatAt(1)->hp, hp3 = p3->hp, hp4 = g.seatAt(3)->hp, hp5 = g.seatAt(4)->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.seatAt(1));
                    out = cap.text();
                }
                vr.check(out.find("AI 决策(方天画戟)") != std::string::npos, "v129 liuli+fangtian: AI picks extra targets");
                vr.check(out.find("AI 决策(流离)") != std::string::npos && out.find("转移给") != std::string::npos,
                         "v129 liuli+fangtian: Da Qiao transfers Sha");
                vr.check(g.seatAt(1)->hp == hp2 - 1, "v129 liuli+fangtian: primary target hit once");
                vr.check(p3->hp == hp3, "v129 liuli+fangtian: Da Qiao unharmed after transfer");
                vr.check(g.seatAt(3)->hp == hp4 - 1, "v129 liuli+fangtian: Sha transferred to only legal target (seat4)");
                vr.check(g.seatAt(4)->hp == hp5 - 1, "v129 liuli+fangtian: other extra target hit once");
                vr.check(g.p1->hp == hp0, "v129 liuli+fangtian: user never targeted by Liuli");
                vr.check(p3->handCards.empty() && discardHas(g, cheap), "v129 liuli+fangtian: Da Qiao discarded one card as cost");
                vr.check(discardHas(g, sha), "v129 liuli+fangtian: Sha in discard");
                string err;
                vr.check(g.validateInvariants(&err), "v129 liuli+fangtian invariants: " + err);
            }
        }
        // (a2) 玩家大乔【流离】：只列出“弃置后仍有合法目标”的牌；转移出的新目标不重复结算
        {
            Game g(0x551);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_REBEL, ID_LOYALIST); // 2反(主) 3反(玩家大乔) 4反 5忠
            General* daqiao = findGeneral(predLiuli);
            if (daqiao != NULL) {
                Player* p3 = g.seatAt(2);
                p3->setGeneral(daqiao);
                p3->isAI = false; // 玩家大乔走交互路径
                Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card qg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGGANG; });
                Card cheap = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                vr.check(ft.uid > 0 && sha.uid > 0 && qg.uid > 0 && cheap.uid > 0, "v129 liuli player: setup cards found");
                g.p1->weapon = ft;
                g.p1->gainCard(sha, true);
                p3->weapon = qg;            // 攻击范围 2：弃手牌后仍可及 seat5；弃武器后范围 1 不可及 → 武器选项应被过滤
                p3->gainCard(cheap, true);
                int hp2 = g.seatAt(1)->hp, hp3 = p3->hp, hp4 = g.seatAt(3)->hp, hp5 = g.seatAt(4)->hp;
                std::vector<InputAction> acts;
                acts.push_back(InputAction{0, 1, ""}); // 确认发动流离
                acts.push_back(InputAction{0, 1, ""}); // 弃置唯一列出的手牌
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.seatAt(1));
                    out = cap.text();
                }
                vr.check(out.find("请选择要弃置的牌") != std::string::npos, "v129 liuli player: card menu shown");
                vr.check(out.find("手牌 " + cardLabel(cheap)) != std::string::npos, "v129 liuli player: legal hand card listed");
                vr.check(out.find("武器 " + cardLabel(qg)) == std::string::npos,
                         "v129 liuli player: weapon option filtered out (would leave no target)");
                vr.check(out.find("只有一名可转移的目标") != std::string::npos && out.find("转移给") != std::string::npos,
                         "v129 liuli player: auto-targets the only legal player");
                vr.check(g.seatAt(1)->hp == hp2 - 1, "v129 liuli player: primary hit once");
                vr.check(p3->hp == hp3, "v129 liuli player: Da Qiao unharmed");
                vr.check(g.seatAt(3)->hp == hp4 - 1, "v129 liuli player: other extra target hit once");
                vr.check(g.seatAt(4)->hp == hp5 - 1, "v129 liuli player: transferred target hit exactly once");
                vr.check(p3->weapon.has_value() && p3->handCards.empty(), "v129 liuli player: hand card paid, weapon kept");
                vr.check(discardHas(g, cheap), "v129 liuli player: hand card in discard");
                string err;
                vr.check(g.validateInvariants(&err), "v129 liuli player invariants: " + err);
            }
        }
        // (a3) 【空城】诸葛亮不能成为【流离】的转移目标：无可转移目标时不弃牌、不转移
        {
            Game g(0x552);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_REBEL, ID_LOYALIST);
            General* daqiao = findGeneral(predLiuli);
            General* zhuge = findGeneral(predKongcheng);
            vr.check(daqiao != NULL && zhuge != NULL, "v129 liuli kongcheng: generals exist");
            if (daqiao != NULL && zhuge != NULL) {
                Player* p3 = g.seatAt(2);
                Player* p5 = g.seatAt(4);
                p3->setGeneral(daqiao);
                p3->isAI = false;
                p5->setGeneral(zhuge); // 空城：无手牌
                Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card qg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGGANG; });
                Card cheap = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                vr.check(ft.uid > 0 && sha.uid > 0 && qg.uid > 0 && cheap.uid > 0, "v129 liuli kongcheng: setup cards found");
                g.p1->weapon = ft;
                g.p1->gainCard(sha, true);
                p3->weapon = qg;
                p3->gainCard(cheap, true);
                int hp3 = p3->hp, hp5 = p5->hp;
                std::vector<InputAction> acts;
                acts.push_back(InputAction{0, 1, ""}); // 确认发动流离（但没有任何合法弃牌选项）
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.seatAt(1));
                    out = cap.text();
                }
                vr.check(out.find("没有可转移的目标，无法发动【流离】") != std::string::npos,
                         "v129 liuli kongcheng: Kongcheng target excluded -> cannot transfer");
                vr.check(out.find("发动【流离】，将【杀】转移给") == std::string::npos, "v129 liuli kongcheng: no transfer happened");
                vr.check(p3->hp == hp3 - 1, "v129 liuli kongcheng: Da Qiao takes the Sha");
                vr.check(p3->handCards.size() == 1 && samePhysicalCard(p3->handCards[0], cheap) && p3->weapon.has_value(),
                         "v129 liuli kongcheng: no card paid when transfer fails");
                vr.check(p5->hp == hp5, "v129 liuli kongcheng: Kongcheng Zhuge not hit");
                string err;
                vr.check(g.validateInvariants(&err), "v129 liuli kongcheng invariants: " + err);
            }
        }
        // (b) 方天画戟 + 酒：同一张【杀】的全部目标都获得酒增伤，酒只消耗一次
        {
            Game g(0x553);
            g.setMode(ModeRegistry::get(2));
            { ScopedCoutCapture cap; g.setupTeamSeats(); }
            for (int i = 0; i < g.seatCount(); ++i) {
                Player* p = g.seatAt(i);
                if (p != NULL) { p->isAI = true; p->handCards.clear(); }
            }
            Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
            Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            vr.check(ft.uid > 0 && sha.uid > 0, "v129 fangtian+jiu: setup cards found");
            g.p1->weapon = ft;
            g.p1->gainCard(sha, true);
            g.p1->hasUsedJiu = true;
            g.p1->isJiuActive = true;
            Player* p2 = g.seatAt(1); Player* p3 = g.seatAt(2); Player* p4 = g.seatAt(3);
            int hp1 = g.p1->hp, hp2 = p2->hp, hp3 = p3->hp, hp4 = p4->hp;
            string out;
            {
                ScopedCoutCapture cap;
                g.useSha(g.p1, p2);
                out = cap.text();
            }
            vr.check(out.find("【方天画戟】目标:") != std::string::npos, "v129 fangtian+jiu: multi-target announced");
            vr.check(p2->hp == hp2 - 2 && p3->hp == hp3 - 2, "v129 fangtian+jiu: both enemies take 1+1=2 damage");
            vr.check(p4->hp == hp4 && g.p1->hp == hp1, "v129 fangtian+jiu: ally and user unharmed");
            vr.check(!g.p1->isJiuActive, "v129 fangtian+jiu: Jiu consumed once");
            string err;
            vr.check(g.validateInvariants(&err), "v129 fangtian+jiu invariants: " + err);
        }
        // (c) 青龙偃月刀：追击的【杀】不继承【酒】增伤、不计入本回合【杀】次数
        {
            Game g(0x554);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            Card ql = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
            Card sha1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            Card sha2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            vr.check(ql.uid > 0 && sha1.uid > 0 && sha2.uid > 0 && shan.uid > 0, "v129 qinglong jiu: setup cards found");
            g.p1->weapon = ql;
            g.p1->gainCard(sha1, true);
            g.p1->gainCard(sha2, true);
            g.p2->gainCard(shan, true);
            g.p1->hasUsedJiu = true;
            g.p1->isJiuActive = true;
            int hp2 = g.p2->hp;
            string out;
            {
                ScopedCoutCapture cap;
                g.useSha(g.p1, g.p2);
                out = cap.text();
            }
            vr.check(out.find("发动【青龙偃月刀】") != std::string::npos && out.find("再次对") != std::string::npos,
                     "v129 qinglong jiu: AI chases with second Sha");
            vr.check(g.p2->handCards.empty() && discardHas(g, shan), "v129 qinglong jiu: first Sha dodged with Shan");
            vr.check(g.p2->hp == hp2 - 1, "v129 qinglong jiu: chase deals 1 (Jiu not inherited)");
            vr.check(!g.p1->isJiuActive, "v129 qinglong jiu: Jiu consumed by first Sha");
            vr.check(g.p1->shaUsedCount == 1, "v129 qinglong jiu: chase does not count toward Sha limit");
            vr.check(g.p1->handCards.empty() && g.p1->weapon.has_value(), "v129 qinglong jiu: second Sha consumed, weapon kept");
            string err;
            vr.check(g.validateInvariants(&err), "v129 qinglong jiu invariants: " + err);
        }
        // (d) 青龙偃月刀 + 仁王盾：黑杀不能追击；【武圣】红色手牌可转化追击
        {
            Game g(0x555);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            General* guanyu = findGeneral(predWusheng);
            vr.check(guanyu != NULL, "v129 qinglong wusheng: Guan Yu exists");
            if (guanyu != NULL) {
                g.p1->setGeneral(guanyu);
                Card ql = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
                Card redSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.red; });
                Card blackSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && !c.red; });
                Card heartTao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO && c.suit == SUIT_HEART; });
                Card renwang = takeCardMatching(g, [](const Card& c) { return c.type == CARD_RENWANG_DUN; });
                Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                vr.check(ql.uid > 0 && redSha.uid > 0 && blackSha.uid > 0 && heartTao.uid > 0 && renwang.uid > 0 && shan.uid > 0,
                         "v129 qinglong wusheng: setup cards found");
                g.p1->weapon = ql;
                g.p1->gainCard(redSha, true);
                g.p1->gainCard(blackSha, true);
                g.p1->gainCard(heartTao, true);
                g.p2->armor = renwang;
                g.p2->gainCard(shan, true);
                int hp2 = g.p2->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                }
                vr.check(out.find("发动【武圣】") != std::string::npos && out.find("当【杀】") != std::string::npos,
                         "v129 qinglong wusheng: red hand card converted via Wusheng");
                vr.check(out.find("再次对") != std::string::npos, "v129 qinglong wusheng: chase launched");
                vr.check(g.p2->hp == hp2 - 1, "v129 qinglong wusheng: converted red chase hits through Renwang Dun");
                vr.check(discardHas(g, heartTao) && g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], blackSha),
                         "v129 qinglong wusheng: Tao consumed, black Sha not used (filtered by Renwang Dun)");
                vr.check(g.p1->shaUsedCount == 1, "v129 qinglong wusheng: chase does not count toward Sha limit");
                string err;
                vr.check(g.validateInvariants(&err), "v129 qinglong wusheng invariants: " + err);
            }
        }
        // (d2) 青龙偃月刀 + 武圣装备区红牌（官方 FAQ：可用装备区红色牌当【杀】，AI 优先低代价的装备）
        {
            Game g(0x556);
            g.initDeck(true);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            General* guanyu = findGeneral(predWusheng);
            if (guanyu != NULL) {
                g.p1->setGeneral(guanyu);
                Card ql = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
                Card chitu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
                Card redSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.red; });
                Card heartTao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO && c.suit == SUIT_HEART; });
                Card renwang = takeCardMatching(g, [](const Card& c) { return c.type == CARD_RENWANG_DUN; });
                Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                vr.check(ql.uid > 0 && chitu.uid > 0 && redSha.uid > 0 && heartTao.uid > 0 && renwang.uid > 0 && shan.uid > 0,
                         "v129 qinglong equip wusheng: setup cards found");
                g.p1->weapon = ql;
                g.p1->offMount = chitu;
                g.p1->gainCard(redSha, true);
                g.p1->gainCard(heartTao, true);
                g.p2->armor = renwang;
                g.p2->gainCard(shan, true);
                int hp2 = g.p2->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                }
                vr.check(out.find("发动【武圣】，将" + cardLabel(chitu)) != std::string::npos,
                         "v129 qinglong equip wusheng: AI prefers red mount over Tao as chase cost");
                vr.check(!g.p1->offMount.has_value() && discardHas(g, chitu), "v129 qinglong equip wusheng: red mount consumed");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], heartTao),
                         "v129 qinglong equip wusheng: Tao kept in hand");
                vr.check(g.p2->hp == hp2 - 1, "v129 qinglong equip wusheng: chase hits");
                vr.check(g.p1->weapon.has_value(), "v129 qinglong equip wusheng: weapon kept");
                string err;
                vr.check(g.validateInvariants(&err), "v129 qinglong equip wusheng invariants: " + err);
            }
        }
        // (d3) 青龙偃月刀 + 藤甲：普通杀不能追击，只可选火杀/雷杀
        {
            Game g(0x557);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            Card ql = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
            Card fireSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_FIRE; });
            Card normalSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_NONE; });
            Card thunderSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_THUNDER; });
            Card tengjia = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
            Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
            vr.check(ql.uid > 0 && fireSha.uid > 0 && normalSha.uid > 0 && thunderSha.uid > 0 && tengjia.uid > 0 && shan.uid > 0,
                     "v129 qinglong tengjia: setup cards found");
            if (ql.uid > 0 && fireSha.uid > 0 && normalSha.uid > 0 && thunderSha.uid > 0 && tengjia.uid > 0 && shan.uid > 0) {
                g.p1->weapon = ql;
                g.p1->gainCard(normalSha, true);  // 放最前：普通杀会被藤甲过滤
                g.p1->gainCard(fireSha, true);
                g.p1->gainCard(thunderSha, true);
                g.p2->armor = tengjia;
                g.p2->gainCard(shan, true);
                int hp2 = g.p2->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                }
                vr.check(out.find("再次对") != std::string::npos, "v129 qinglong tengjia: chase launched");
                vr.check(g.p2->hp == hp2 - 1, "v129 qinglong tengjia: thunder Sha chosen (normal Sha filtered) deals 1");
                vr.check(discardHas(g, thunderSha), "v129 qinglong tengjia: thunder Sha consumed as chase");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], normalSha),
                         "v129 qinglong tengjia: normal Sha kept (cannot pass Tengjia)");
                string err;
                vr.check(g.validateInvariants(&err), "v129 qinglong tengjia invariants: " + err);
            }
        }
        // (d4) 玩家青龙偃月刀菜单：只列可生效的牌（仁王盾过滤黑杀），转化牌/装备区有标注
        {
            Game g(0x558);
            g.initDeck(true);
            g.p1->isAI = false; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            General* guanyu = findGeneral(predWusheng);
            vr.check(guanyu != NULL, "v129 qinglong player: Guan Yu exists");
            if (guanyu != NULL) {
                g.p1->setGeneral(guanyu);
                Card ql = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
                Card redSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.red; });
                Card blackSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && !c.red; });
                Card heartTao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO && c.suit == SUIT_HEART; });
                Card chitu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
                Card renwang = takeCardMatching(g, [](const Card& c) { return c.type == CARD_RENWANG_DUN; });
                Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                vr.check(ql.uid > 0 && redSha.uid > 0 && blackSha.uid > 0 && heartTao.uid > 0 && chitu.uid > 0 && renwang.uid > 0 && shan.uid > 0,
                         "v129 qinglong player: setup cards found");
                if (ql.uid > 0 && redSha.uid > 0 && blackSha.uid > 0 && heartTao.uid > 0 && chitu.uid > 0 && renwang.uid > 0 && shan.uid > 0) {
                    g.p1->weapon = ql;
                    g.p1->offMount = chitu;
                    g.p1->gainCard(redSha, true);
                    g.p1->gainCard(blackSha, true);
                    g.p1->gainCard(heartTao, true);
                    g.p2->armor = renwang;
                    g.p2->gainCard(shan, true);
                    int hp2 = g.p2->hp;
                    std::vector<InputAction> acts;
                    acts.push_back(InputAction{0, 1, ""}); // 使用第 1 张手牌（红杀）
                    acts.push_back(InputAction{0, 1, ""}); // 确认发动青龙偃月刀
                    acts.push_back(InputAction{0, 2, ""}); // 选择第 2 个选项（装备区赤兔）
                    ReplayInput in(acts);
                    ScopedConsoleInput inputGuard(&in);
                    string out;
                    {
                        ScopedCoutCapture cap;
                        g.useSha(g.p1, g.p2);
                        out = cap.text();
                    }
                    size_t menuPos = out.find("【青龙偃月刀】请选择要继续使用的【杀】:");
                    vr.check(menuPos != std::string::npos, "v129 qinglong player: chase menu shown");
                    string menu = (menuPos == std::string::npos) ? string() : out.substr(menuPos);
                    vr.check(menu.find(cardLabel(heartTao)) != std::string::npos && menu.find("← 【武圣】转化") != std::string::npos,
                             "v129 qinglong player: convertible hand card listed with tag");
                    vr.check(menu.find(cardLabel(chitu)) != std::string::npos && menu.find("（装备区）") != std::string::npos,
                             "v129 qinglong player: convertible equipment listed with slot tag");
                    vr.check(menu.find(cardLabel(blackSha)) == std::string::npos,
                             "v129 qinglong player: black Sha filtered out by Renwang Dun");
                    vr.check(out.find("发动【武圣】，将" + cardLabel(chitu)) != std::string::npos,
                             "v129 qinglong player: chosen equipment converted via Wusheng");
                    vr.check(!g.p1->offMount.has_value() && discardHas(g, chitu), "v129 qinglong player: red mount consumed");
                    vr.check(g.p1->handCards.size() == 2 && samePhysicalCard(g.p1->handCards[0], blackSha)
                             && samePhysicalCard(g.p1->handCards[1], heartTao),
                             "v129 qinglong player: other hand cards kept");
                    vr.check(g.p2->hp == hp2 - 1, "v129 qinglong player: chase hits");
                    vr.check(g.p1->shaUsedCount == 1, "v129 qinglong player: chase does not count toward Sha limit");
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 qinglong player invariants: " + err);
                }
            }
        }
        // (d5) 龙胆：AI 把唯一一张【闪】当【杀】追击时保留防御（对手体力 > 2 不发动；残血可斩杀时发动）
        {
            for (int phase = 0; phase < 2; ++phase) {
                Game g(0x559 + phase);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                General* zhaoyun = findGeneral(predLongdan);
                vr.check(zhaoyun != NULL, "v129 qinglong longdan: Zhao Yun exists");
                if (zhaoyun != NULL) {
                    g.p1->setGeneral(zhaoyun);
                    Card ql = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGLONG_DAO; });
                    Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                    Card shan1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                    Card shan2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                    vr.check(ql.uid > 0 && sha.uid > 0 && shan1.uid > 0 && shan2.uid > 0, "v129 qinglong longdan: setup cards found");
                    if (ql.uid > 0 && sha.uid > 0 && shan1.uid > 0 && shan2.uid > 0) {
                        g.p1->weapon = ql;
                        g.p1->gainCard(sha, true);
                        g.p1->gainCard(shan1, true);
                        g.p2->gainCard(shan2, true);
                        if (phase == 1) g.p2->hp = 2; // 残血：允许把闪当杀追击
                        int hp2 = g.p2->hp;
                        string out;
                        {
                            ScopedCoutCapture cap;
                            g.useSha(g.p1, g.p2);
                            out = cap.text();
                        }
                        if (phase == 0) {
                            vr.check(out.find("放弃发动【青龙偃月刀】") != std::string::npos,
                                     "v129 qinglong longdan: AI keeps sole Shan when target hp > 2");
                            vr.check(g.p2->hp == hp2 && g.p1->handCards.size() == 1, "v129 qinglong longdan: no chase at hp > 2");
                        } else {
                            vr.check(out.find("发动【龙胆】") != std::string::npos && out.find("再次对") != std::string::npos,
                                     "v129 qinglong longdan: AI converts sole Shan when target at 2 hp");
                            vr.check(g.p2->hp == hp2 - 1, "v129 qinglong longdan: converted chase hits");
                            vr.check(g.p1->handCards.empty() && discardHas(g, shan1), "v129 qinglong longdan: Shan consumed as Sha");
                        }
                        string err;
                        vr.check(g.validateInvariants(&err), "v129 qinglong longdan invariants: " + err);
                    }
                }
            }
        }
        // (e) 转化杀与方天画戟：装备区转化不触发方天；龙胆最后手牌可触发方天；丈八蛇矛不追加额外目标
        {
            Game g(0x55B);
            g.setMode(ModeRegistry::get(2));
            { ScopedCoutCapture cap; g.setupTeamSeats(); }
            for (int i = 0; i < g.seatCount(); ++i) {
                Player* p = g.seatAt(i);
                if (p != NULL) { p->isAI = true; p->handCards.clear(); }
            }
            General* guanyu = findGeneral(predWusheng);
            if (guanyu != NULL) {
                g.p1->setGeneral(guanyu);
                Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
                vr.check(ft.uid > 0, "v129 convert fangtian: Fangtian found");
                g.p1->weapon = ft; // 方天画戟本身是红色装备；无手牌时 r==0 即武器本身
                Player* p2 = g.seatAt(1); Player* p3 = g.seatAt(2); Player* p4 = g.seatAt(3);
                int hp2 = p2->hp, hp3 = p3->hp, hp4 = p4->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useShaWithCard(g.p1, p2, 0, "武圣");
                    out = cap.text();
                }
                vr.check(out.find("【方天画戟】目标:") == std::string::npos,
                         "v129 convert fangtian: weapon-as-Sha does not trigger Fangtian extra targets");
                vr.check(p2->hp == hp2 - 1 && p3->hp == hp3 && p4->hp == hp4,
                         "v129 convert fangtian: only primary target hit");
                vr.check(!g.p1->weapon.has_value() && discardHas(g, ft), "v129 convert fangtian: weapon consumed as Sha");
                string err;
                vr.check(g.validateInvariants(&err), "v129 convert fangtian invariants: " + err);
            }
        }
        {
            Game g(0x55C);
            g.setMode(ModeRegistry::get(2));
            { ScopedCoutCapture cap; g.setupTeamSeats(); }
            for (int i = 0; i < g.seatCount(); ++i) {
                Player* p = g.seatAt(i);
                if (p != NULL) { p->isAI = true; p->handCards.clear(); }
            }
            General* zhaoyun = findGeneral(predLongdan);
            if (zhaoyun != NULL) {
                g.p1->setGeneral(zhaoyun);
                Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
                Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                vr.check(ft.uid > 0 && shan.uid > 0, "v129 longdan fangtian: setup cards found");
                g.p1->weapon = ft;
                g.p1->gainCard(shan, true); // 唯一手牌：龙胆当杀触发方天
                Player* p2 = g.seatAt(1); Player* p3 = g.seatAt(2); Player* p4 = g.seatAt(3);
                int hp2 = p2->hp, hp3 = p3->hp, hp4 = p4->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useShaWithCard(g.p1, p2, 0, "龙胆");
                    out = cap.text();
                }
                vr.check(out.find("【方天画戟】目标:") != std::string::npos, "v129 longdan fangtian: last-hand converted Sha triggers Fangtian");
                vr.check(p2->hp == hp2 - 1 && p3->hp == hp3 - 1 && p4->hp == hp4,
                         "v129 longdan fangtian: primary + one enemy extra target hit, ally skipped");
                vr.check(g.p1->handCards.empty() && g.p1->weapon.has_value(), "v129 longdan fangtian: Shan consumed, weapon kept");
                string err;
                vr.check(g.validateInvariants(&err), "v129 longdan fangtian invariants: " + err);
            }
        }
        {
            Game g(0x55D);
            g.setMode(ModeRegistry::get(2));
            { ScopedCoutCapture cap; g.setupTeamSeats(); }
            for (int i = 0; i < g.seatCount(); ++i) {
                Player* p = g.seatAt(i);
                if (p != NULL) { p->isAI = true; p->handCards.clear(); }
            }
            Card zb = takeCardMatching(g, [](const Card& c) { return c.type == CARD_ZHANGBA_MAO; });
            Card c1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN && !c.red; });
            Card c2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO && !c.red; });
            vr.check(zb.uid > 0 && c1.uid > 0 && c2.uid > 0, "v129 zhangba: setup cards found");
            if (zb.uid > 0 && c1.uid > 0 && c2.uid > 0) {
                g.p1->weapon = zb;
                g.p1->gainCard(c1, true);
                g.p1->gainCard(c2, true);
                Player* p2 = g.seatAt(1); Player* p3 = g.seatAt(2); Player* p4 = g.seatAt(3);
                int hp2 = p2->hp, hp3 = p3->hp, hp4 = p4->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useZhangba(g.p1, p2);
                    out = cap.text();
                }
                vr.check(out.find("当黑色【杀】使用") != std::string::npos, "v129 zhangba: two black cards form black Sha");
                vr.check(p2->hp == hp2 - 1 && p3->hp == hp3 && p4->hp == hp4,
                         "v129 zhangba: only primary target hit, no Fangtian-style extras");
                vr.check(g.p1->handCards.empty() && discardHas(g, c1) && discardHas(g, c2), "v129 zhangba: both cards consumed");
                vr.check(g.p1->shaUsedCount == 1, "v129 zhangba: counts as one Sha");
                string err;
                vr.check(g.validateInvariants(&err), "v129 zhangba invariants: " + err);
            }
        }
        // (e2) 丈八蛇矛一红一黑 = 无色【杀】：不受【仁王盾】影响；两张黑牌 = 黑色【杀】：被【仁王盾】挡下
        {
            for (int phase = 0; phase < 2; ++phase) {
                Game g(0x55E + phase);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card zb = takeCardMatching(g, [](const Card& c) { return c.type == CARD_ZHANGBA_MAO; });
                Card c1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
                Card c2 = takeCardMatching(g, [phase](const Card& c) {
                    return phase == 0 ? (c.type == CARD_TAO && c.red) : (c.type == CARD_GUOHECHAIQIAO && !c.red);
                });
                Card renwang = takeCardMatching(g, [](const Card& c) { return c.type == CARD_RENWANG_DUN; });
                vr.check(zb.uid > 0 && c1.uid > 0 && c2.uid > 0 && renwang.uid > 0, "v129 zhangba renwang: setup cards found");
                if (zb.uid > 0 && c1.uid > 0 && c2.uid > 0 && renwang.uid > 0) {
                    g.p1->weapon = zb;
                    g.p1->gainCard(c1, true); // 黑（闪电）
                    g.p1->gainCard(c2, true); // phase0: 红桃；phase1: 黑
                    g.p2->armor = renwang;
                    int hp2 = g.p2->hp;
                    string out;
                    {
                        ScopedCoutCapture cap;
                        g.useZhangba(g.p1, g.p2);
                        out = cap.text();
                    }
                    if (phase == 0) {
                        vr.check(out.find("视为无色【杀】") != std::string::npos, "v129 zhangba renwang: mixed colors = colorless Sha");
                        vr.check(g.p2->hp == hp2 - 1 && out.find("【仁王盾】使黑色的【杀】无效") == std::string::npos,
                                 "v129 zhangba renwang: colorless Sha bypasses Renwang Dun");
                    } else {
                        vr.check(out.find("【仁王盾】使黑色的【杀】无效") != std::string::npos,
                                 "v129 zhangba renwang: two black cards = black Sha blocked");
                        vr.check(g.p2->hp == hp2, "v129 zhangba renwang: blocked Sha deals no damage");
                    }
                    vr.check(g.p1->handCards.empty(), "v129 zhangba renwang: both cards consumed");
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 zhangba renwang invariants: " + err);
                }
            }
        }
        // (f) 身份局主公阵亡立即中止后续结算：南蛮 / 万箭 / 方天多目标杀 / 铁索连环传导
        {
            Game g(0x560);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Card nm = takeCardMatching(g, [](const Card& c) { return c.type == CARD_NANMANRUQIN; });
            vr.check(nm.uid > 0, "v129 lord death nanman: card found");
            g.seatAt(1)->gainCard(nm, true);
            g.p1->hp = 1;
            g.currentTurnPlayer = g.seatAt(4); // 行动顺序：5反(使用者? 否) → 1主 → 2反(使用者) → 3反 → 4忠
            int hp3 = g.seatAt(2)->hp, hp4 = g.seatAt(3)->hp, hp5 = g.seatAt(4)->hp;
            string out;
            {
                ScopedCoutCapture cap;
                g.useNanman(g.seatAt(1), NULL);
                out = cap.text();
            }
            vr.check(g.p1->isDead, "v129 lord death nanman: lord dies");
            vr.check(g.identityWinner() == IDW_REBELS, "v129 lord death nanman: rebels win");
            vr.check(out.find("中止【南蛮入侵】后续结算") != std::string::npos, "v129 lord death nanman: abort logged");
            vr.check(g.seatAt(4)->hp == hp5 - 1, "v129 lord death nanman: target before lord still resolves");
            vr.check(g.seatAt(2)->hp == hp3 && g.seatAt(3)->hp == hp4, "v129 lord death nanman: targets after lord untouched");
            string err;
            vr.check(g.validateInvariants(&err), "v129 lord death nanman invariants: " + err);
        }
        {
            Game g(0x561);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Card wj = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WANJIANQIFA; });
            vr.check(wj.uid > 0, "v129 lord death wanjian: card found");
            g.seatAt(1)->gainCard(wj, true);
            g.p1->hp = 1;
            g.currentTurnPlayer = g.seatAt(4);
            int hp3 = g.seatAt(2)->hp, hp4 = g.seatAt(3)->hp, hp5 = g.seatAt(4)->hp;
            string out;
            {
                ScopedCoutCapture cap;
                g.useWanjian(g.seatAt(1), NULL);
                out = cap.text();
            }
            vr.check(g.p1->isDead && g.identityWinner() == IDW_REBELS, "v129 lord death wanjian: lord dies, rebels win");
            vr.check(out.find("中止【万箭齐发】后续结算") != std::string::npos, "v129 lord death wanjian: abort logged");
            vr.check(g.seatAt(4)->hp == hp5 - 1, "v129 lord death wanjian: target before lord still resolves");
            vr.check(g.seatAt(2)->hp == hp3 && g.seatAt(3)->hp == hp4, "v129 lord death wanjian: targets after lord untouched");
            string err;
            vr.check(g.validateInvariants(&err), "v129 lord death wanjian invariants: " + err);
        }
        {
            Game g(0x562);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Player* rebelUser = g.seatAt(1); // 2 号位反贼使用方天画戟
            Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
            Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            vr.check(ft.uid > 0 && sha.uid > 0, "v129 lord death fangtian: setup cards found");
            rebelUser->weapon = ft;
            rebelUser->gainCard(sha, true);
            g.p1->hp = 1;
            int hp4 = g.seatAt(3)->hp, hp5 = g.seatAt(4)->hp;
            string out;
            {
                ScopedCoutCapture cap;
                g.useSha(rebelUser, g.p1);
                out = cap.text();
            }
            vr.check(out.find("【方天画戟】目标:") != std::string::npos, "v129 lord death fangtian: multi-target started");
            vr.check(g.p1->isDead && g.identityWinner() == IDW_REBELS, "v129 lord death fangtian: lord dies, rebels win");
            vr.check(out.find("中止此【杀】后续目标结算") != std::string::npos, "v129 lord death fangtian: abort logged");
            vr.check(g.seatAt(3)->hp == hp4 && g.seatAt(4)->hp == hp5, "v129 lord death fangtian: later targets untouched");
            string err;
            vr.check(g.validateInvariants(&err), "v129 lord death fangtian invariants: " + err);
        }
        {
            Game g(0x563);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_REBEL);
            Player* victim = g.seatAt(1); // seat2 被火杀
            Player* attacker = g.seatAt(4); // seat5 使用火杀
            g.p1->chained = true;
            victim->chained = true;
            g.seatAt(2)->chained = true;
            g.p1->hp = 1;
            g.currentTurnPlayer = attacker; // 传导顺序：seat5 → p1 → seat2(跳过) → seat3 → seat4
            int hp2 = victim->hp, hp3 = g.seatAt(2)->hp;
            string out;
            {
                ScopedCoutCapture cap;
                g.shaStrike(attacker, victim, 1, false, ELEM_FIRE, NULL);
                out = cap.text();
            }
            vr.check(g.p1->isDead && g.identityWinner() == IDW_REBELS, "v129 lord death chain: lord dies from propagation");
            vr.check(out.find("中止后续传导") != std::string::npos, "v129 lord death chain: abort logged");
            vr.check(victim->hp == hp2 - 1 && !victim->chained, "v129 lord death chain: initial target resolved");
            vr.check(g.seatAt(2)->hp == hp3 && g.seatAt(2)->chained, "v129 lord death chain: later chained target untouched");
            vr.check(!g.chainLock, "v129 lord death chain: chainLock restored");
            string err;
            vr.check(g.validateInvariants(&err), "v129 lord death chain invariants: " + err);
        }
        // (a4) 大乔【流离】弃置进攻马（-1马）后目标超出范围：进攻马不得作为弃牌选项（玩家 & AI）
        {
            Game g(0x564);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_REBEL, ID_LOYALIST); // 2反(主) 3反(大乔) 4反 5忠
            General* daqiao = findGeneral(predLiuli);
            if (daqiao != NULL) {
                Player* p3 = g.seatAt(2);
                p3->setGeneral(daqiao);
                p3->isAI = false;
                Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card chitu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
                Card cheap = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                vr.check(ft.uid > 0 && sha.uid > 0 && chitu.uid > 0 && cheap.uid > 0, "v129 liuli -1horse: setup cards found");
                g.p1->weapon = ft;
                g.p1->gainCard(sha, true);
                p3->offMount = chitu; // 仅靠进攻马(-1)才能以徒手范围1够到距离2的 seat5；弃掉进攻马后范围不够
                p3->gainCard(cheap, true);
                int hp3 = p3->hp, hp5 = g.seatAt(4)->hp;
                std::vector<InputAction> acts;
                acts.push_back(InputAction{0, 1, ""}); // 确认发动流离
                acts.push_back(InputAction{0, 1, ""}); // 弃置唯一合法牌（手牌过河拆桥）
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.seatAt(1));
                    out = cap.text();
                }
                vr.check(out.find("进攻马 " + cardLabel(chitu)) == std::string::npos,
                         "v129 liuli -1horse: offMount filtered out (discarding it leaves no target in range)");
                vr.check(out.find("手牌 " + cardLabel(cheap)) != std::string::npos,
                         "v129 liuli -1horse: hand card listed as legal cost");
                vr.check(p3->hp == hp3 && g.seatAt(4)->hp == hp5 - 1 && p3->offMount.has_value(),
                         "v129 liuli -1horse: transferred to seat5 while keeping offMount");
                string err;
                vr.check(g.validateInvariants(&err), "v129 liuli -1horse invariants: " + err);
            }
        }
        // (b2) 方天画戟最后手牌【火杀】/【雷杀】命中多目标并触发【铁索连环】传导；装备区红马武圣转化杀不触发方天
        {
            Game g(0x565);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_REBEL); // 2/3/5 反贼，4 忠臣
            Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
            Card fireSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_FIRE; });
            vr.check(ft.uid > 0 && fireSha.uid > 0, "v129 fangtian+fire+chain: setup cards found");
            g.p1->weapon = ft;
            g.p1->gainCard(fireSha, true); // 唯一手牌火杀
            g.seatAt(1)->chained = true;   // seat2 横置
            g.seatAt(3)->chained = true;   // seat4(非方天目标) 横置，应被连环传导
            int hp2 = g.seatAt(1)->hp, hp3 = g.seatAt(2)->hp, hp4 = g.seatAt(3)->hp, hp5 = g.seatAt(4)->hp;
            g.currentTurnPlayer = g.p1;
            string out;
            {
                ScopedCoutCapture cap;
                g.useSha(g.p1, g.seatAt(1));
                out = cap.text();
            }
            vr.check(out.find("【方天画戟】目标:") != std::string::npos, "v129 fangtian+fire+chain: multi-target active");
            vr.check(out.find("【铁索连环】传导") != std::string::npos, "v129 fangtian+fire+chain: chain propagated");
            vr.check(g.seatAt(1)->hp == hp2 - 1 && !g.seatAt(1)->chained, "v129 fangtian+fire+chain: primary hit & unchained");
            vr.check(g.seatAt(3)->hp == hp4 - 1 && !g.seatAt(3)->chained, "v129 fangtian+fire+chain: chained bystander hit");
            vr.check(g.seatAt(2)->hp == hp3 - 1 && g.seatAt(4)->hp == hp5 - 1, "v129 fangtian+fire+chain: extra targets hit");
            string err;
            vr.check(g.validateInvariants(&err), "v129 fangtian+fire+chain invariants: " + err);
        }
        {
            Game g(0x566);
            g.setMode(ModeRegistry::get(2));
            { ScopedCoutCapture cap; g.setupTeamSeats(); }
            for (int i = 0; i < g.seatCount(); ++i) {
                Player* p = g.seatAt(i);
                if (p != NULL) { p->isAI = true; p->handCards.clear(); }
            }
            General* guanyu = findGeneral(predWusheng);
            if (guanyu != NULL) {
                g.p1->setGeneral(guanyu);
                Card ft = takeCardMatching(g, [](const Card& c) { return c.type == CARD_FANGTIAN; });
                Card chitu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
                Card dummy = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                vr.check(ft.uid > 0 && chitu.uid > 0 && dummy.uid > 0, "v129 fangtian red-mount wusheng: setup cards found");
                g.p1->weapon = ft;
                g.p1->offMount = chitu;
                g.p1->gainCard(dummy, true); // 手牌恰有 1 张，但用装备区赤兔转化杀（r = equipZoneIndex(2)）不应触发方天
                int rMount = g.equipZoneIndex(g.p1, 2);
                int hp2 = g.seatAt(1)->hp, hp3 = g.seatAt(2)->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useShaWithCard(g.p1, g.seatAt(1), rMount, "武圣");
                    out = cap.text();
                }
                vr.check(out.find("【方天画戟】目标:") == std::string::npos,
                         "v129 fangtian red-mount wusheng: equipped red mount does not trigger Fangtian");
                vr.check(g.seatAt(1)->hp == hp2 - 1 && g.seatAt(2)->hp == hp3,
                         "v129 fangtian red-mount wusheng: only primary target hit");
                vr.check(!g.p1->offMount.has_value() && g.p1->weapon.has_value() && g.p1->handCards.size() == 1,
                         "v129 fangtian red-mount wusheng: red mount consumed, weapon & hand kept");
                string err;
                vr.check(g.validateInvariants(&err), "v129 fangtian red-mount wusheng invariants: " + err);
            }
        }
    }
    { // 【v1.2.9】(B) 武器、防具与技能官方 FAQ 组合矩阵
        // (b1) 贯石斧：仅 1 张其他牌时不可发动（严格排除自身）；+2 张其他牌时可强制命中（AI & 玩家）；孙尚香 AI 弃双装备触发枭姬无越界
        {
            for (int phase = 0; phase < 3; ++phase) {
                Game g(0x570 + phase);
                g.initDeck(true);
                g.p1->isAI = (phase != 1); // phase 0: AI 1张其他牌不能发；phase 1: 玩家2张牌发动；phase 2: 孙尚香 AI 弃两装备
                g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                if (phase == 2) {
                    General* ssx = findGeneral(predXiaoji);
                    vr.check(ssx != NULL, "v129 guanshi xiaoji: Sun Shangxiang exists");
                    if (ssx != NULL) g.p1->setGeneral(ssx);
                }
                Card gs = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUANSHI_FU; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                vr.check(gs.uid > 0 && sha.uid > 0 && shan.uid > 0, "v129 guanshi: base setup cards found");
                g.p1->weapon = gs;
                g.p1->gainCard(sha, true);
                g.p2->gainCard(shan, true);
                if (phase == 0) {
                    Card c1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                    vr.check(c1.uid > 0, "v129 guanshi 1-card: extra card found");
                    g.p1->gainCard(c1, true); // 贯石斧 + 仅 1 张其他牌 → 不可发动
                    g.p2->hp = 1;
                } else if (phase == 1) {
                    Card c1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                    Card c2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHUNSHOU; });
                    vr.check(c1.uid > 0 && c2.uid > 0, "v129 guanshi player: 2 extra cards found");
                    g.p1->gainCard(c1, true);
                    g.p1->gainCard(c2, true);
                } else {
                    Card m1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
                    Card m2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JUEYING; });
                    vr.check(m1.uid > 0 && m2.uid > 0, "v129 guanshi xiaoji: 2 mounts found");
                    g.p1->offMount = m1;
                    g.p1->defMount = m2; // 无其他手牌，仅两匹坐骑作为贯石斧费用
                    g.p2->hp = 1;
                }
                int hp2 = g.p2->hp;
                string out;
                if (phase == 1) {
                    std::vector<InputAction> acts;
                    acts.push_back(InputAction{0, 1, ""}); // 出唯一一张杀
                    acts.push_back(InputAction{0, 1, ""}); // 确认发动贯石斧
                    acts.push_back(InputAction{0, 1, ""}); // 第 1 张弃牌
                    acts.push_back(InputAction{0, 1, ""}); // 第 2 张弃牌
                    ReplayInput in(acts);
                    ScopedConsoleInput inputGuard(&in);
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                } else {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                }
                if (phase == 0) {
                    vr.check(out.find("发动【贯石斧】") == std::string::npos, "v129 guanshi 1-card: cannot activate (excludes self)");
                    vr.check(g.p2->hp == hp2 && g.p1->weapon.has_value() && g.p1->handCards.size() == 1,
                             "v129 guanshi 1-card: dodged, weapon & lone card intact");
                } else if (phase == 1) {
                    vr.check(out.find("发动【贯石斧】，强制命中") != std::string::npos, "v129 guanshi player: forced hit");
                    vr.check(g.p2->hp == hp2 - 1 && g.p1->weapon.has_value() && g.p1->handCards.empty(),
                             "v129 guanshi player: damage dealt, 2 cards paid, axe kept");
                } else {
                    vr.check(out.find("发动【贯石斧】，强制命中") != std::string::npos, "v129 guanshi xiaoji: AI forces hit");
                    vr.check(g.p2->isDead && g.p1->weapon.has_value(), "v129 guanshi xiaoji: lethal hit, axe kept");
                    vr.check(!g.p1->offMount.has_value() && !g.p1->defMount.has_value() && g.p1->handCards.size() == 4,
                             "v129 guanshi xiaoji: both mounts discarded & Xiaoji drew 4 cards safely");
                }
                string err;
                vr.check(g.validateInvariants(&err), "v129 guanshi invariants: " + err);
            }
        }
        // (b2) 寒冰剑：防止伤害弃目标两张牌，不触发奸雄/遗计/刚烈/反馈；且不弃置判定区牌
        {
            General* targets[4] = {
                findGeneral(predJianxiong), findGeneral(predYiji),
                findGeneral(predGanglie), findGeneral(predFankui)
            };
            const char* tnames[4] = { "CaoCao", "GuoJia", "XiahouDun", "SimaYi" };
            for (int k = 0; k < 4; ++k) {
                vr.check(targets[k] != NULL, string("v129 hanbing vs ") + tnames[k] + ": general exists");
                if (targets[k] == NULL) continue;
                Game g(0x574 + k);
                g.p1->isAI = false; g.p2->isAI = true;
                g.p2->setGeneral(targets[k]);
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card hb = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HANBING_JIAN; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card t1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                Card t2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                Card lebu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
                vr.check(hb.uid > 0 && sha.uid > 0 && t1.uid > 0 && t2.uid > 0 && lebu.uid > 0,
                         string("v129 hanbing vs ") + tnames[k] + ": setup cards found");
                g.p1->weapon = hb;
                g.p1->gainCard(sha, true);
                g.p2->gainCard(t1, true);
                g.p2->gainCard(t2, true);
                g.p2->judgeArea.push_back(lebu);
                int hp1 = g.p1->hp, hp2 = g.p2->hp;
                std::vector<InputAction> acts;
                acts.push_back(InputAction{0, 1, ""}); // 出杀
                acts.push_back(InputAction{0, 1, ""}); // 确认发动寒冰剑
                acts.push_back(InputAction{0, 1, ""}); // 第 1 次弃手牌
                acts.push_back(InputAction{0, 1, ""}); // 第 2 次弃手牌
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                }
                vr.check(out.find("【寒冰剑】放弃伤害") != std::string::npos,
                         string("v129 hanbing vs ") + tnames[k] + ": Hanbing prevents damage");
                vr.check(g.p2->hp == hp2 && g.p1->hp == hp1,
                         string("v129 hanbing vs ") + tnames[k] + ": neither player damaged");
                vr.check(g.p2->handCards.empty() && g.p2->judgeArea.size() == 1,
                         string("v129 hanbing vs ") + tnames[k] + ": 2 hand cards discarded, judge card untouched");
                vr.check(out.find("奸雄") == std::string::npos && out.find("遗计") == std::string::npos
                         && out.find("刚烈") == std::string::npos && out.find("反馈") == std::string::npos,
                         string("v129 hanbing vs ") + tnames[k] + ": onDamaged skill NOT triggered");
                string err;
                vr.check(g.validateInvariants(&err), string("v129 hanbing vs ") + tnames[k] + " invariants: " + err);
            }
            // 目标仅有判定区牌（无手牌/装备）时，寒冰剑不得发动，直接造成伤害
            {
                Game g(0x578);
                g.p1->isAI = false; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card hb = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HANBING_JIAN; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card lebu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
                g.p1->weapon = hb;
                g.p1->gainCard(sha, true);
                g.p2->judgeArea.push_back(lebu);
                int hp2 = g.p2->hp;
                std::vector<InputAction> acts;
                acts.push_back(InputAction{0, 1, ""}); // 出杀
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                }
                vr.check(out.find("寒冰剑") == std::string::npos, "v129 hanbing judge-only: cannot activate on judge-only target");
                vr.check(g.p2->hp == hp2 - 1 && g.p2->judgeArea.size() == 1, "v129 hanbing judge-only: normal 1 dmg, judge intact");
                string err;
                vr.check(g.validateInvariants(&err), "v129 hanbing judge-only invariants: " + err);
            }
        }
        // (b3) 古锭刀 + 白银狮子：空手古锭刀 +1（无防具 2 伤），装备白银狮子时最终伤害仍锁定为 1（含酒亦为 1）
        {
            for (int phase = 0; phase < 2; ++phase) {
                Game g(0x579 + phase);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card gd = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUDING_DAO; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                vr.check(gd.uid > 0 && sha.uid > 0, "v129 guding+baiyin: setup cards found");
                g.p1->weapon = gd;
                g.p1->gainCard(sha, true);
                if (phase == 1) {
                    Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
                    vr.check(by.uid > 0, "v129 guding+baiyin: Baiyin found");
                    g.p2->armor = by;
                    g.p1->hasUsedJiu = true;
                    g.p1->isJiuActive = true; // 1 + 酒1 + 古锭1 = 3 → 白银狮子仍锁 1
                }
                int hp2 = g.p2->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                }
                vr.check(out.find("【古锭刀】目标没有手牌，伤害+1") != std::string::npos, "v129 guding+baiyin: Guding bonus triggered");
                if (phase == 0) {
                    vr.check(g.p2->hp == hp2 - 2, "v129 guding no-armor: deals 2 damage to empty-handed target");
                } else {
                    vr.check(out.find("【白银狮子】将 3 点伤害减免为 1 点") != std::string::npos,
                             "v129 guding+baiyin: Baiyin caps 3 damage to 1");
                    vr.check(g.p2->hp == hp2 - 1, "v129 guding+baiyin: final damage locked at 1");
                }
                string err;
                vr.check(g.validateInvariants(&err), "v129 guding+baiyin invariants: " + err);
            }
        }
        // (b4) 朱雀羽扇 + 藤甲 + 铁索连环：普通杀转火杀命中藤甲(2伤)并传导给另一横置藤甲目标(2+1=3伤)
        {
            Game g(0x57B);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Card zq = takeCardMatching(g, [](const Card& c) { return c.type == CARD_ZHUQUE; });
            Card nSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.attr == ELEM_NONE; });
            Card tj1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
            Card tj2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
            vr.check(zq.uid > 0 && nSha.uid > 0 && tj1.uid > 0 && tj2.uid > 0, "v129 zhuque+tengjia+chain: setup cards found");
            g.p1->weapon = zq;
            g.p1->gainCard(nSha, true);
            g.seatAt(1)->armor = tj1; g.seatAt(1)->chained = true;
            g.seatAt(2)->armor = tj2; g.seatAt(2)->chained = true;
            g.currentTurnPlayer = g.p1;
            int hp2 = g.seatAt(1)->hp, hp3 = g.seatAt(2)->hp;
            string out;
            {
                ScopedCoutCapture cap;
                g.useSha(g.p1, g.seatAt(1));
                out = cap.text();
            }
            vr.check(out.find("发动【朱雀羽扇】，普通【杀】改为火【杀】") != std::string::npos,
                     "v129 zhuque+tengjia+chain: normal Sha converted to Fire Sha");
            vr.check(out.find("【铁索连环】传导") != std::string::npos, "v129 zhuque+tengjia+chain: fire damage chained");
            vr.check(g.seatAt(1)->hp == hp2 - 2 && !g.seatAt(1)->chained, "v129 zhuque+tengjia+chain: primary Tengjia takes 2");
            vr.check(g.seatAt(2)->hp == hp3 - 3 && !g.seatAt(2)->chained, "v129 zhuque+tengjia+chain: chained Tengjia takes 2+1=3");
            string err;
            vr.check(g.validateInvariants(&err), "v129 zhuque+tengjia+chain invariants: " + err);
        }
        // (b5) 麒麟弓射落坐骑：AI 优先射落防御马(+1)；对孙尚香触发【枭姬】
        {
            Game g(0x57C);
            g.initDeck(true);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            General* ssx = findGeneral(predXiaoji);
            if (ssx != NULL) g.p2->setGeneral(ssx);
            Card qlg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QILIN; });
            Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
            Card chitu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_CHITU; });
            Card jueying = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JUEYING; });
            vr.check(qlg.uid > 0 && sha.uid > 0 && chitu.uid > 0 && jueying.uid > 0, "v129 qilin: setup cards found");
            g.p1->weapon = qlg;
            g.p1->gainCard(sha, true);
            g.p2->offMount = chitu;
            g.p2->defMount = jueying;
            int hp2 = g.p2->hp;
            string out;
            {
                ScopedCoutCapture cap;
                g.useSha(g.p1, g.p2);
                out = cap.text();
            }
            vr.check(out.find("发动【麒麟弓】") != std::string::npos, "v129 qilin: AI activates Qilin Bow");
            vr.check(!g.p2->defMount.has_value() && discardHas(g, jueying), "v129 qilin: +1 defMount shot down to discard");
            vr.check(g.p2->offMount.has_value(), "v129 qilin: -1 offMount remains");
            vr.check(g.p2->hp == hp2 - 1, "v129 qilin: damage still dealt");
            vr.check(g.p2->handCards.size() == 2, "v129 qilin: Sun Shangxiang triggers Xiaoji on mount loss");
            string err;
            vr.check(g.validateInvariants(&err), "v129 qilin invariants: " + err);
        }
        // (b6) 仁王盾：防黑普通杀、防黑色雷杀；不防红杀；青釭剑无视仁王盾使黑杀命中
        {
            for (int phase = 0; phase < 4; ++phase) {
                Game g(0x57D + phase);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card rw = takeCardMatching(g, [](const Card& c) { return c.type == CARD_RENWANG_DUN; });
                Card sha = takeCardMatching(g, [phase](const Card& c) {
                    if (c.type != CARD_SHA) return false;
                    if (phase == 0) return !c.red && c.attr == ELEM_NONE;   // 黑色普通杀
                    if (phase == 1) return !c.red && c.attr == ELEM_THUNDER;// 黑色雷杀
                    if (phase == 2) return c.red;                           // 红色杀
                    return !c.red && c.attr == ELEM_NONE;                   // 黑色杀 + 青釭剑
                });
                vr.check(rw.uid > 0 && sha.uid > 0, "v129 renwang matrix: setup cards found");
                g.p2->armor = rw;
                if (phase == 3) {
                    Card qg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGGANG; });
                    vr.check(qg.uid > 0, "v129 renwang matrix: Qinggang found");
                    g.p1->weapon = qg;
                }
                g.p1->gainCard(sha, true);
                int hp2 = g.p2->hp;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                    out = cap.text();
                }
                if (phase == 0 || phase == 1) {
                    vr.check(out.find("【仁王盾】使黑色的【杀】无效") != std::string::npos && g.p2->hp == hp2,
                             phase == 0 ? "v129 renwang: blocks black normal Sha" : "v129 renwang: blocks black thunder Sha");
                } else if (phase == 2) {
                    vr.check(g.p2->hp == hp2 - 1, "v129 renwang: does NOT block red Sha");
                } else {
                    vr.check(out.find("【青釭剑】无视") != std::string::npos && g.p2->hp == hp2 - 1,
                             "v129 renwang: Qinggang ignores Renwang Dun for black Sha");
                }
                string err;
                vr.check(g.validateInvariants(&err), "v129 renwang matrix invariants: " + err);
            }
        }
    }
    { // 【v1.2.9】(C) 周瑜全边界（英姿无限火力 / 反间全边界与玩家花色菜单）与拼点 Game::pindian
        // (c1) 周瑜【英姿】在无限火力模式：摸 drawCount()+1 = 4 张
        {
            Game g(0x581);
            g.modePreset = true;
            g.setMode(ModeRegistry::get(1)); // 无限火力：drawCount() == 3
            General* zy = findGeneral(predYingzi);
            vr.check(zy != NULL, "v129 yingzi barrage: Zhou Yu exists");
            if (zy != NULL) {
                g.p1->setGeneral(zy);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear();
                bool took = false;
                {
                    ScopedCoutCapture cap;
                    took = zy->onDrawPhase(g.p1, g.p2);
                }
                vr.check(took && g.p1->handCards.size() == 4 && g.p1->totalDrawn == 4,
                         "v129 yingzi barrage: draws 3+1=4 cards in Barrage mode");
                string err;
                vr.check(g.validateInvariants(&err), "v129 yingzi barrage invariants: " + err);
            }
        }
        // (c2) 周瑜【反间】对曹操（无伤害牌不触发奸雄）、对夏侯惇（触发刚烈且来源周瑜）、对空城诸葛亮、对藤甲
        {
            General* zy = findGeneral(predFanjian);
            General* caocao = findGeneral(predJianxiong);
            General* xiahou = findGeneral(predGanglie);
            General* zhuge = findGeneral(predKongcheng);
            vr.check(zy && caocao && xiahou && zhuge, "v129 fanjian edges: generals exist");
            if (zy && caocao && xiahou && zhuge) {
                // 对曹操：即使此前弃牌堆存在伤害牌且 hasDamageCard 曾置位，反间伤害也不触发奸雄
                {
                    Game g(0x582);
                    g.p1->setGeneral(zy); g.p2->setGeneral(caocao);
                    g.p1->isAI = true; g.p2->isAI = true;
                    g.p1->handCards.clear(); g.p2->handCards.clear();
                    Card prevSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                    Card sp = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                    Card ht = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                    g.discardPile.push_back(prevSha);
                    g.currentDamageCard = prevSha;
                    g.hasDamageCard = true;
                    g.p1->gainCard(sp, true); g.p1->gainCard(ht, true);
                    int hp2 = g.p2->hp;
                    string out;
                    {
                        ScopedCoutCapture cap;
                        g.useFanjianSkill(g.p1);
                        out = cap.text();
                    }
                    vr.check(g.p2->hp == hp2 - 1, "v129 fanjian caocao: Cao Cao takes 1 damage");
                    vr.check(out.find("奸雄") == std::string::npos, "v129 fanjian caocao: Jianxiong NOT triggered");
                    vr.check(g.p2->handCards.size() == 1 && discardHas(g, prevSha),
                             "v129 fanjian caocao: previous damage card stays in discard");
                    g.hasDamageCard = false;
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 fanjian caocao invariants: " + err);
                }
                // 对夏侯惇：反间伤害触发【刚烈】且来源为周瑜
                {
                    Game g(0x583);
                    g.p1->setGeneral(zy); g.p2->setGeneral(xiahou);
                    g.p1->isAI = true; g.p2->isAI = true;
                    g.p1->handCards.clear(); g.p2->handCards.clear();
                    Card sp = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                    Card ht = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                    Card judgeBlack = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHANDIAN; });
                    g.p1->gainCard(sp, true); g.p1->gainCard(ht, true);
                    g.drawPile.push_back(judgeBlack); // 确保刚烈判定为黑桃（非红桃）生效
                    int hp1 = g.p1->hp, hp2 = g.p2->hp;
                    string out;
                    {
                        ScopedCoutCapture cap;
                        g.useFanjianSkill(g.p1);
                        out = cap.text();
                    }
                    vr.check(g.p2->hp == hp2 - 1, "v129 fanjian xiahou: Xiahou Dun takes 1 damage");
                    vr.check(out.find("刚烈") != std::string::npos && out.find("判定不为红桃，【刚烈】生效") != std::string::npos,
                             "v129 fanjian xiahou: Ganglie triggered with Zhou Yu as source");
                    vr.check(g.p1->hp == hp1 - 1, "v129 fanjian xiahou: Zhou Yu (1 card < 2) takes 1 Ganglie damage");
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 fanjian xiahou invariants: " + err);
                }
                // 对空城诸葛亮 + 装备藤甲：反间允许指定空城，且普通伤害不被藤甲免疫也不 +1
                {
                    Game g(0x584);
                    g.p1->setGeneral(zy); g.p2->setGeneral(zhuge);
                    g.p1->isAI = true; g.p2->isAI = true;
                    g.p1->handCards.clear(); g.p2->handCards.clear(); // 诸葛亮空城中
                    Card tj = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
                    Card sp = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                    Card ht = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                    g.p2->armor = tj;
                    g.p1->gainCard(sp, true); g.p1->gainCard(ht, true);
                    int hp2 = g.p2->hp;
                    bool used = false;
                    {
                        ScopedCoutCapture cap;
                        used = g.useFanjianSkill(g.p1);
                    }
                    vr.check(used, "v129 fanjian kongcheng+tengjia: allowed against Kongcheng Zhuge");
                    vr.check(g.p2->hp == hp2 - 1, "v129 fanjian kongcheng+tengjia: deals exactly 1 non-elemental damage");
                    vr.check(g.p2->handCards.size() == 1, "v129 fanjian kongcheng+tengjia: target gains card");
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 fanjian kongcheng+tengjia invariants: " + err);
                }
                // 反间致濒死：救桃存活（包括刚从周瑜拿到的桃）vs 无桃阵亡
                {
                    for (int phase = 0; phase < 2; ++phase) {
                        Game g(0x585 + phase);
                        g.p1->setGeneral(zy);
                        g.p1->isAI = true; g.p2->isAI = true;
                        g.p1->handCards.clear(); g.p2->handCards.clear();
                        Card sp = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                        Card ht = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                        g.p1->gainCard(sp, true); g.p1->gainCard(ht, true);
                        g.p2->hp = 1;
                        if (phase == 0) {
                            Card saveTao = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                            g.p2->gainCard(saveTao, true);
                        }
                        string out;
                        {
                            ScopedCoutCapture cap;
                            g.useFanjianSkill(g.p1);
                            out = cap.text();
                        }
                        vr.check(out.find("【濒死状态】") != std::string::npos, "v129 fanjian dying: resolves dying state");
                        if (phase == 0) {
                            vr.check(!g.p2->isDead && g.p2->hp == 1, "v129 fanjian dying: target saves self with Tao");
                        } else {
                            vr.check(g.p2->isDead, "v129 fanjian dying: target dies without Tao");
                        }
                        string err;
                        vr.check(g.validateInvariants(&err), "v129 fanjian dying invariants: " + err);
                    }
                }
                // fanjianUsed 回合开始自动重置（真实 startTurn 验证）
                {
                    Game g(0x587);
                    g.p1->setGeneral(zy);
                    g.p1->isAI = false; g.p2->isAI = true;
                    g.p1->fanjianUsed = true;
                    std::vector<InputAction> acts;
                    acts.push_back(InputAction{0, 0, ""}); // 摸牌阶段放弃英姿
                    acts.push_back(InputAction{1, 0, "0"}); // 结束出牌阶段
                    ReplayInput in(acts);
                    ScopedConsoleInput inputGuard(&in);
                    {
                        ScopedCoutCapture cap;
                        g.startTurn(g.p1, g.p2);
                    }
                    vr.check(!g.p1->fanjianUsed, "v129 fanjian reset: startTurn resets fanjianUsed to false");
                    string err;
                    vr.check(g.validateInvariants(&err), "v129 fanjian reset invariants: " + err);
                }
                // 玩家作为反间目标时的花色选择菜单（玩家周瑜→猜中无伤 & 猜错1伤；AI 周瑜→弹出玩家花色菜单）
                {
                    for (int phase = 0; phase < 3; ++phase) {
                        Game g(0x588 + phase);
                        g.p1->setGeneral(zy);
                        g.p1->isAI = (phase == 2); // phase 0/1: 玩家周瑜对玩家目标；phase 2: AI 周瑜对玩家目标
                        g.p2->isAI = false;
                        g.p1->handCards.clear(); g.p2->handCards.clear();
                        Card sp = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                        Card ht = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_TAO; });
                        g.p1->gainCard(sp, true); g.p1->gainCard(ht, true);
                        int hp2 = g.p2->hp;
                        std::vector<InputAction> acts;
                        if (phase < 2) {
                            acts.push_back(InputAction{0, 1, ""}); // 周瑜选目标 p2
                            acts.push_back(InputAction{0, phase == 0 ? 1 : 2, ""}); // 玩家目标选花色：1=黑桃(中) / 2=红桃(错)
                            acts.push_back(InputAction{0, 1, ""}); // 周瑜交出第 1 张（黑桃杀）
                        } else {
                            acts.push_back(InputAction{0, 2, ""}); // 玩家目标在 AI 周瑜反间菜单选 2=红桃
                        }
                        ReplayInput in(acts);
                        ScopedConsoleInput inputGuard(&in);
                        bool used = false;
                        string out;
                        {
                            ScopedCoutCapture cap;
                            used = g.useFanjianSkill(g.p1);
                            out = cap.text();
                        }
                        vr.check(used && out.find("【反间】请选择一种花色:") != std::string::npos,
                                 "v129 fanjian player target: suit menu shown");
                        if (phase == 0) {
                            vr.check(out.find("花色吻合") != std::string::npos && g.p2->hp == hp2,
                                     "v129 fanjian player target: correct suit guess takes 0 damage");
                        } else if (phase == 1) {
                            vr.check(out.find("花色不吻合") != std::string::npos && g.p2->hp == hp2 - 1,
                                     "v129 fanjian player target: wrong suit guess takes 1 damage");
                        } else {
                            vr.check(out.find("选择了花色（红桃）") != std::string::npos && g.p2->hp == hp2 - 1,
                                     "v129 fanjian AI->player target: human choice respected and resolved");
                        }
                        string err;
                        vr.check(g.validateInvariants(&err), "v129 fanjian player target invariants: " + err);
                    }
                }
            }
        }
        // (c3) 拼点接口 Game::pindian 单元与不变量：无手牌 -1 / 大于 1 / 小于 0 / 相等 0 / 陆逊连营 / 物理牌守恒
        {
            Game g(0x58B);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            General* luxun = findGeneral(predLianying);
            vr.check(luxun != NULL, "v129 pindian: Lu Xun exists");
            if (luxun != NULL) g.p1->setGeneral(luxun);
            int resEmpty = 99;
            {
                ScopedCoutCapture cap;
                resEmpty = g.pindian(g.p1, g.p2);
            }
            vr.check(resEmpty == -1, "v129 pindian: empty hands return -1");
            Card high = takeCardMatching(g, [](const Card& c) { return c.point == 13; });
            Card low = takeCardMatching(g, [](const Card& c) { return c.point == 2; });
            vr.check(high.uid > 0 && low.uid > 0, "v129 pindian: setup cards found");
            // 仅一方有手牌 → -1
            g.p1->gainCard(high, true);
            { ScopedCoutCapture cap; vr.check(g.pindian(g.p1, g.p2) == -1, "v129 pindian: target empty returns -1"); }
            vr.check(g.p1->handCards.size() == 1, "v129 pindian: rejected pindian leaves hand untouched");
            // initiator(K=13) > target(2) → 1；陆逊失去最后手牌触发【连营】摸 1 张
            g.p2->gainCard(low, true);
            int resWin = -1;
            {
                ScopedCoutCapture cap;
                resWin = g.pindian(g.p1, g.p2);
            }
            vr.check(resWin == 1, "v129 pindian: 13 > 2 returns 1");
            vr.check(discardHas(g, high) && discardHas(g, low), "v129 pindian: both pindian cards in discard");
            vr.check(g.p1->handCards.size() == 1, "v129 pindian: Lu Xun triggers Lianying and draws 1");
            vr.check(g.p2->handCards.empty(), "v129 pindian: target hand empty after pindian");
            string err;
            vr.check(g.validateInvariants(&err), "v129 pindian win invariants: " + err);
            // 点数相等(7 == 7) → 发起者输(0)
            g.p1->setGeneral(GeneralRegistry::get(0));
            {
                ScopedCoutCapture cap;
                while (!g.p1->handCards.empty()) g.p1->takeHandCardAt(0, true);
            }
            Card tieA = takeCardMatching(g, [](const Card& c) { return c.point == 7; });
            Card tieB = takeCardMatching(g, [](const Card& c) { return c.point == 7; });
            vr.check(tieA.uid > 0 && tieB.uid > 0, "v129 pindian tie: setup cards found");
            g.p1->gainCard(tieA, true);
            g.p2->gainCard(tieB, true);
            int resTie = -1;
            { ScopedCoutCapture cap; resTie = g.pindian(g.p1, g.p2); }
            vr.check(resTie == 0, "v129 pindian: tie (7==7) returns 0 (initiator loses)");
            vr.check(discardHas(g, tieA) && discardHas(g, tieB), "v129 pindian tie: cards in discard");
            // 发起者小于目标(2 < 13) → 0
            Card small2 = takeCardMatching(g, [](const Card& c) { return c.point == 3; });
            Card big2 = takeCardMatching(g, [](const Card& c) { return c.point == 12; });
            g.p1->gainCard(small2, true);
            g.p2->gainCard(big2, true);
            int resLose = -1;
            { ScopedCoutCapture cap; resLose = g.pindian(g.p1, g.p2); }
            vr.check(resLose == 0, "v129 pindian: 3 < 12 returns 0");
            vr.check(g.validateInvariants(&err), "v129 pindian tie/lose invariants: " + err);
        }
    }
}
