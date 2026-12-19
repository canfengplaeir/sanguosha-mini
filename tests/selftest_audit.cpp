#include "selftest_common.h"

// ==================== 规则场景矩阵（三）：v1.2.14 全量官方 FAQ 深度审计回归 ====================
// 覆盖：判定 LIFO 与闪电传递/国色不提前无懈、铁索多连环座次顺序、司马懿鬼才+郭嘉天妒、
// 陆逊连营全路径、孙尚香枭姬全路径+白银狮子换装、濒死求桃座次与 AOE 多人濒死、
// 吕蒙克己/张辽突袭/诸葛亮观星/黄忠烈弓/吕布无双/黄月英集智奇才/甄姬倾国/许褚裸衣/袁术庸肆与规则速查校准。
static bool predKeji(General* g) { return g->isKeji(); }
static bool predTuxi(General* g) { return g->isTuxi(); }
static bool predGuanxing(General* g) { return g->hasGuanxing(); }
static bool predHuangZhong(General* g) { return g->name() == "黄忠"; }
static bool predWushuang(General* g) { return g->isWushuang(); }
static bool predLuoyi(General* g) { return g->isLuoyi(); }
static bool predYongsi(General* g) { return g->isYongsi(); }
static bool predTiandu(General* g) { return g->hasTiandu(); }

void runVerifyAudit(VerifyResult& vr) {
    { // (1) 判定区后置先判（LIFO）、【闪电】传递（跳过已有闪电 / 两人全有绕回自己）与【国色】不提前无懈
        // (1a) 判定区 LIFO 顺序：先贴乐不思蜀 → 再贴兵粮寸断 → 再贴闪电，判定顺序应为 闪电 → 兵粮 → 乐不思蜀
        {
            Game g(0x121401);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            Card lebu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
            Card bing = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BINGLIANGCUNDUAN; });
            Card shanDian = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
            // 牌堆顶（back 最先抽）：[jLebu(红桃->乐失效), jBing(红桃->兵生效), jSd(红桃->闪电未中)]
            Card jSd = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART; });
            Card jBing = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART; });
            Card jLebu = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART; });
            vr.check(lebu.uid > 0 && bing.uid > 0 && shanDian.uid > 0 && jSd.uid > 0 && jBing.uid > 0 && jLebu.uid > 0,
                     "v1214 judge LIFO: setup cards found");
            g.p2->gainCard(lebu, true);
            g.p2->gainCard(bing, true);
            g.p1->gainCard(shanDian, true);
            {
                ScopedCoutCapture cap;
                g.useDelayJudge(g.p2, g.p1, CARD_LEBUSISHU);
                g.useDelayJudge(g.p2, g.p1, CARD_BINGLIANGCUNDUAN);
                g.useDelayJudge(g.p1, g.p1, CARD_SHANDIAN);
            }
            vr.check(g.p1->judgeArea.size() == 3 && g.p1->judgeArea[0].type == CARD_LEBUSISHU
                     && g.p1->judgeArea[1].type == CARD_BINGLIANGCUNDUAN && g.p1->judgeArea[2].type == CARD_SHANDIAN,
                     "v1214 judge LIFO: judgeArea holds [Lebu, Bing, Shandian]");
            g.drawPile.push_back(jLebu); // 第 3 次判定
            g.drawPile.push_back(jBing); // 第 2 次判定
            g.drawPile.push_back(jSd);   // 第 1 次判定（牌堆顶）
            g.skipDrawPhase = false; g.skipPlayPhase = false;
            string out;
            {
                ScopedCoutCapture cap;
                g.judgePhase(g.p1, g.p2);
                out = cap.text();
            }
            size_t posSd = out.find("正在判定: " + cardLabel(shanDian));
            size_t posBg = out.find("正在判定: " + cardLabel(bing));
            size_t posLb = out.find("正在判定: " + cardLabel(lebu));
            vr.check(posSd != string::npos && posBg != string::npos && posLb != string::npos
                     && posSd < posBg && posBg < posLb,
                     "v1214 judge LIFO: judged strictly in reverse order (Shandian -> Bing -> Lebu)");
            vr.check(g.skipDrawPhase && !g.skipPlayPhase,
                     "v1214 judge LIFO: Bing skips draw, Heart Lebu fails");
            vr.check(g.p1->judgeArea.empty() && g.p2->judgeArea.size() == 1
                     && samePhysicalCard(g.p2->judgeArea.back(), shanDian),
                     "v1214 judge LIFO: missed Shandian passed to p2 judgeArea back");
            string err;
            vr.check(g.validateInvariants(&err), "v1214 judge LIFO invariants: " + err);
        }
        // (1b) 【闪电】传递跳过已有【闪电】的座位，且放置于接收者判定区末尾（后置先判）
        {
            Game g(0x121402);
            setupIdentity5(g, ID_REBEL, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Card sd1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
            Card sd2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
            Card lebu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
            Card safe1 = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART; });
            Card safe2 = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART; });
            Card safe3 = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART; });
            vr.check(sd1.uid > 0 && sd2.uid > 0 && lebu.uid > 0 && safe1.uid > 0 && safe2.uid > 0 && safe3.uid > 0,
                     "v1214 shandian skip: setup cards found");
            g.seatAt(0)->judgeArea.push_back(sd1);  // 1 号位有闪电#1
            g.seatAt(1)->judgeArea.push_back(sd2);  // 2 号位已有闪电#2（应被跳过）
            g.seatAt(2)->judgeArea.push_back(lebu); // 3 号位已有乐不思蜀（闪电#1 应置入其末尾）
            g.drawPile.push_back(safe3);
            g.drawPile.push_back(safe2);
            g.drawPile.push_back(safe1);
            {
                ScopedCoutCapture cap;
                g.judgePhase(g.seatAt(0), g.seatAt(1));
            }
            vr.check(g.seatAt(0)->judgeArea.empty(), "v1214 shandian skip: seat1 judgeArea emptied");
            vr.check(g.seatAt(1)->judgeArea.size() == 1 && samePhysicalCard(g.seatAt(1)->judgeArea[0], sd2),
                     "v1214 shandian skip: seat2 (already has Shandian) skipped");
            vr.check(g.seatAt(2)->judgeArea.size() == 2 && samePhysicalCard(g.seatAt(2)->judgeArea[0], lebu)
                     && samePhysicalCard(g.seatAt(2)->judgeArea[1], sd1),
                     "v1214 shandian skip: sd1 placed at back of seat3 judgeArea (LIFO)");
            string out3;
            {
                ScopedCoutCapture cap;
                g.judgePhase(g.seatAt(2), g.seatAt(3));
                out3 = cap.text();
            }
            size_t pSd = out3.find("正在判定: " + cardLabel(sd1));
            size_t pLb = out3.find("正在判定: " + cardLabel(lebu));
            vr.check(pSd != string::npos && pLb != string::npos && pSd < pLb,
                     "v1214 shandian skip: seat3 judges received Shandian before existing Lebu");
            vr.check(g.seatAt(3)->judgeArea.size() == 1 && samePhysicalCard(g.seatAt(3)->judgeArea[0], sd1),
                     "v1214 shandian skip: sd1 passed onward to seat4");
            string err;
            vr.check(g.validateInvariants(&err), "v1214 shandian skip invariants: " + err);
        }
        // (1c) 1v1 双方判定区均有【闪电】：未中时跳过对方绕回自己判定区（不丢弃、不出现双闪电、本回合不重判）
        {
            Game g(0x121403);
            g.p1->isAI = true; g.p2->isAI = true;
            g.p1->handCards.clear(); g.p2->handCards.clear();
            Card sd1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
            Card sd2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHANDIAN; });
            Card safe = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART; });
            vr.check(sd1.uid > 0 && sd2.uid > 0 && safe.uid > 0, "v1214 shandian wrap: setup cards found");
            g.p1->judgeArea.push_back(sd1);
            g.p2->judgeArea.push_back(sd2);
            g.drawPile.push_back(safe);
            {
                ScopedCoutCapture cap;
                g.judgePhase(g.p1, g.p2);
            }
            vr.check(g.p1->judgeArea.size() == 1 && samePhysicalCard(g.p1->judgeArea[0], sd1),
                     "v1214 shandian wrap: wraps back to p1 judgeArea when p2 already holds Shandian");
            vr.check(g.p2->judgeArea.size() == 1 && samePhysicalCard(g.p2->judgeArea[0], sd2),
                     "v1214 shandian wrap: p2 keeps single Shandian");
            string err;
            vr.check(g.validateInvariants(&err), "v1214 shandian wrap invariants: " + err);
        }
        // (1d) 大乔【国色】置入判定区不提前触发【无懈可击】，仅在目标判定阶段询问无懈
        {
            Game g(0x121404);
            General* daqiao = findGeneral(predGuose);
            vr.check(daqiao != NULL, "v1214 guose timing: Da Qiao exists");
            if (daqiao != NULL) {
                g.p1->setGeneral(daqiao);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card dCard = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_DIAMOND && c.type == CARD_SHA; });
                Card wx = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
                vr.check(dCard.uid > 0 && wx.uid > 0, "v1214 guose timing: setup cards found");
                g.p1->gainCard(dCard, true);
                g.p2->gainCard(wx, true);
                g.currentTurnPlayer = g.p1;
                string outPlace;
                {
                    ScopedCoutCapture cap;
                    g.useGuoseAsLebu(g.p1, g.p2, 0);
                    outPlace = cap.text();
                }
                vr.check(outPlace.find("无懈可击") == string::npos,
                         "v1214 guose timing: Wuxie NOT asked at placement time");
                vr.check(g.p2->judgeArea.size() == 1 && g.p2->judgeArea[0].type == CARD_LEBUSISHU
                         && g.p2->handCards.size() == 1 && samePhysicalCard(g.p2->handCards[0], wx),
                         "v1214 guose timing: virtual Lebu placed and p2 retains Wuxie");
                g.currentTurnPlayer = g.p2;
                string outJudge;
                {
                    ScopedCoutCapture cap;
                    g.judgePhase(g.p2, g.p1);
                    outJudge = cap.text();
                }
                vr.check(outJudge.find("延时锦囊被无懈") != string::npos,
                         "v1214 guose timing: Wuxie negates virtual Lebu during target judgePhase");
                vr.check(g.p2->judgeArea.empty() && g.p2->handCards.empty() && discardHas(g, dCard),
                         "v1214 guose timing: physical card restored to discard and Wuxie consumed");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 guose timing invariants: " + err);
            }
        }
    }

    { // (2) 【铁索连环】5 人多连环传导座次顺序（严格从 currentTurnPlayer 起按座次顺序，独立防具结算）
        Game g(0x121405);
        setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
        Card tj1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
        Card tj2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TENGJIA; });
        Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
        vr.check(tj1.uid > 0 && tj2.uid > 0 && by.uid > 0, "v1214 chain order: armors found");
        // currentTurnPlayer = 3 号位（未横置）；1/2/4/5 全部横置；3 号位对 1 号位（藤甲）造成 1 点火焰伤害：
        // 1 号位实受 1+1=2 点（先解横置）；传导起点 = currentTurnPlayer（3 号位）→ 4 号位（白银狮子锁 1）→ 5 号位（受 2）→ 2 号位（藤甲 2+1=3）
        Player* s1 = g.seatAt(0);
        Player* s2 = g.seatAt(1);
        Player* s3 = g.seatAt(2);
        Player* s4 = g.seatAt(3);
        Player* s5 = g.seatAt(4);
        s1->armor = tj1; s1->chained = true; s1->hp = 5; s1->maxHp = 5;
        s2->armor = tj2; s2->chained = true; s2->hp = 5; s2->maxHp = 5;
        s3->chained = false;
        s4->armor = by;  s4->chained = true; s4->hp = 5; s4->maxHp = 5;
        s5->chained = true; s5->hp = 5; s5->maxHp = 5;
        g.currentTurnPlayer = s3;
        string out;
        {
            ScopedCoutCapture cap;
            g.dealSkillDamage(s3, s1, 1, ELEM_FIRE);
            out = cap.text();
        }
        size_t pos4 = out.find("传导：" + s4->name);
        size_t pos5 = out.find("传导：" + s5->name);
        size_t pos2 = out.find("传导：" + s2->name);
        vr.check(pos4 != string::npos && pos5 != string::npos && pos2 != string::npos
                 && pos4 < pos5 && pos5 < pos2,
                 "v1214 chain order: propagates from currentTurnPlayer(seat3) in order seat4 -> seat5 -> seat2");
        vr.check(s1->hp == 3, "v1214 chain order: initial victim with Tengjia takes 1+1=2");
        vr.check(s4->hp == 4, "v1214 chain order: seat4 with Baiyin Shi locks propagated 2 -> 1");
        vr.check(s5->hp == 3, "v1214 chain order: seat5 takes propagated base 2 (unaffected by seat4 Baiyin)");
        vr.check(s2->hp == 2, "v1214 chain order: seat2 with Tengjia takes propagated 2+1=3");
        vr.check(!s1->chained && !s2->chained && !s4->chained && !s5->chained && !g.chainLock,
                 "v1214 chain order: all chained players reset and chainLock restored");
        string err;
        vr.check(g.validateInvariants(&err), "v1214 chain order invariants: " + err);
    }

    { // (3) 司马懿【鬼才】改判 + 郭嘉【天妒】顺序与明牌清理
        General* sima = findGeneral(predGuicai);
        General* guojia = findGeneral(predTiandu);
        vr.check(sima != NULL && guojia != NULL, "v1214 guicai+tiandu: generals exist");
        if (sima != NULL && guojia != NULL) {
            // (3a) 敌方司马懿用明牌黑桃改判郭嘉的红桃乐不思蜀：原红桃入弃牌堆，乐生效，郭嘉天妒拿新黑桃，明牌记忆同步清理
            {
                Game g(0x121406);
                g.p1->setGeneral(guojia);
                g.p2->setGeneral(sima);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card lebu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
                Card origHeart = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_SHA; });
                Card replaceSpade = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_GUOHECHAIQIAO; });
                vr.check(lebu.uid > 0 && origHeart.uid > 0 && replaceSpade.uid > 0, "v1214 guicai+tiandu enemy: cards found");
                g.p1->judgeArea.push_back(lebu);
                g.p2->gainCard(replaceSpade, true);
                g.noteKnownCard(g.p1, g.p2, replaceSpade); // 记录明牌记忆，验证改判后自动清理
                g.drawPile.push_back(origHeart);
                g.currentTurnPlayer = g.p1;
                g.skipPlayPhase = false;
                string out;
                {
                    ScopedCoutCapture cap;
                    g.judgePhase(g.p1, g.p2);
                    out = cap.text();
                }
                vr.check(out.find("对 " + g.p1->name + "有利") != string::npos,
                         "v1214 guicai+tiandu enemy: AI evaluation log accurately notes Heart is favorable to Guo Jia");
                vr.check(g.skipPlayPhase, "v1214 guicai+tiandu enemy: Lebu takes effect after Spade replacement");
                vr.check(discardHas(g, origHeart), "v1214 guicai+tiandu enemy: replaced original Heart in discard");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], replaceSpade),
                         "v1214 guicai+tiandu enemy: Guo Jia Tiandu gains the NEW replacement card");
                vr.check(g.p1->knownOppHand.empty() && g.p2->handCards.empty(),
                         "v1214 guicai+tiandu enemy: known-card memory pruned after Guicai");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 guicai+tiandu enemy invariants: " + err);
            }
            // (3b) 友方司马懿用红桃救郭嘉乐不思蜀：原黑桃入弃牌堆，乐失效，郭嘉天妒获得新红桃
            {
                Game g(0x121407);
                setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
                g.p1->setGeneral(guojia);
                g.seatAt(1)->setGeneral(sima); // 忠臣司马懿（主公友方）
                Card lebu = takeCardMatching(g, [](const Card& c) { return c.type == CARD_LEBUSISHU; });
                Card origSpade = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                Card saveHeart = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_HEART && c.type == CARD_HUOGONG; });
                vr.check(lebu.uid > 0 && origSpade.uid > 0 && saveHeart.uid > 0, "v1214 guicai+tiandu ally: cards found");
                g.p1->judgeArea.push_back(lebu);
                g.seatAt(1)->gainCard(saveHeart, true);
                g.drawPile.push_back(origSpade);
                g.currentTurnPlayer = g.p1;
                g.skipPlayPhase = false;
                {
                    ScopedCoutCapture cap;
                    g.judgePhase(g.p1, g.seatAt(2));
                }
                vr.check(!g.skipPlayPhase, "v1214 guicai+tiandu ally: Lebu fails after ally Heart replacement");
                vr.check(discardHas(g, origSpade), "v1214 guicai+tiandu ally: old Spade in discard");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], saveHeart),
                         "v1214 guicai+tiandu ally: Guo Jia Tiandu gains ally's Heart");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 guicai+tiandu ally invariants: " + err);
            }
        }
    }

    { // (4) 陆逊【连营】全路径触发审计
        General* luxun = findGeneral(predLianying);
        General* lvbu = findGeneral(predWushuang);
        General* zhangliao = findGeneral(predTuxi);
        vr.check(luxun != NULL && lvbu != NULL && zhangliao != NULL, "v1214 lianying paths: generals exist");
        if (luxun != NULL && lvbu != NULL && zhangliao != NULL) {
            // (4a) 响应吕布【无双】：出最后一张【闪】→【连营】摸到第 2 张【闪】→继续打出抵消无双并再次【连营】
            {
                Game g(0x121408);
                g.p1->setGeneral(lvbu); g.p2->setGeneral(luxun);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card shan1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                Card shan2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                Card top3 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                vr.check(sha.uid > 0 && shan1.uid > 0 && shan2.uid > 0 && top3.uid > 0, "v1214 lianying wushuang: cards found");
                g.p1->gainCard(sha, true);
                g.p2->gainCard(shan1, true);
                g.drawPile.push_back(top3);  // 第 2 次连营摸到
                g.drawPile.push_back(shan2); // 第 1 次连营摸到（牌堆顶）
                int hp2 = g.p2->hp;
                {
                    ScopedCoutCapture cap;
                    g.useSha(g.p1, g.p2);
                }
                vr.check(g.p2->hp == hp2, "v1214 lianying wushuang: dodged Lv Bu via Lianying-drawn 2nd Shan");
                vr.check(g.p2->handCards.size() == 1 && samePhysicalCard(g.p2->handCards[0], top3),
                         "v1214 lianying wushuang: 2nd Lianying drew 1 card after 2nd Shan");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 lianying wushuang invariants: " + err);
            }
            // (4b) 【火攻】为最后一张手牌：打出触发连营摸同花色牌 → 弃该牌造成火伤并再次触发连营
            {
                Game g(0x121409);
                g.p1->setGeneral(luxun);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card hg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_HUOGONG; });
                Card targetSpade = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_SHA; });
                Card matchSpade = takeCardMatching(g, [](const Card& c) { return c.suit == SUIT_SPADE && c.type == CARD_GUOHECHAIQIAO; });
                Card nextCard = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                vr.check(hg.uid > 0 && targetSpade.uid > 0 && matchSpade.uid > 0 && nextCard.uid > 0, "v1214 lianying huogong: cards found");
                g.p1->gainCard(hg, true);
                g.p2->gainCard(targetSpade, true);
                g.drawPile.push_back(nextCard);
                g.drawPile.push_back(matchSpade);
                int hp2 = g.p2->hp;
                {
                    ScopedCoutCapture cap;
                    g.useHuogong(g.p1, g.p2);
                }
                vr.check(g.p2->hp == hp2 - 1, "v1214 lianying huogong: Lianying-drawn matching card fuels Huogong damage");
                vr.check(g.p1->handCards.size() == 1 && samePhysicalCard(g.p1->handCards[0], nextCard),
                         "v1214 lianying huogong: discarding fuel card triggers 2nd Lianying");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 lianying huogong invariants: " + err);
            }
            // (4c) 丈八蛇矛同时消耗最后 2 张手牌（仅触发 1 次连营）+ 张辽突袭/过河拆桥/无懈可击失最后手牌均触发连营
            {
                Game g(0x12140A);
                g.p1->setGeneral(luxun); g.p2->setGeneral(zhangliao);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card zb = takeCardMatching(g, [](const Card& c) { return c.type == CARD_ZHANGBA_MAO; });
                Card c1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                Card c2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHUNSHOU; });
                vr.check(zb.uid > 0 && c1.uid > 0 && c2.uid > 0, "v1214 lianying zhangba/tuxi: cards found");
                g.p1->weapon = zb;
                g.p1->gainCard(c1, true);
                g.p1->gainCard(c2, true);
                int drawn0 = g.p1->totalDrawn;
                {
                    ScopedCoutCapture cap;
                    g.useZhangba(g.p1, g.p2);
                }
                vr.check(g.p1->totalDrawn == drawn0 + 1 && g.p1->handCards.size() == 1,
                         "v1214 lianying zhangba: 2 last hand cards trigger Lianying exactly once");
                // 张辽突袭偷走陆逊仅剩的 1 张手牌 → 陆逊触发连营摸 1 张
                int drawn1 = g.p1->totalDrawn;
                {
                    ScopedCoutCapture cap;
                    zhangliao->onDrawPhase(g.p2, g.p1);
                }
                vr.check(g.p1->totalDrawn == drawn1 + 1 && g.p1->handCards.size() == 1 && g.p2->handCards.size() == 1,
                         "v1214 lianying tuxi: Zhang Liao Tuxi on Lu Xun's last card triggers Lianying");
                // 过河拆桥拆陆逊最后一张手牌 → 陆逊触发连营摸 1 张
                Card gh = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUOHECHAIQIAO; });
                g.p2->gainCard(gh, true);
                g.p1->weapon.reset(); g.discardPile.push_back(zb); // 清武器确保拆手牌
                int drawn2 = g.p1->totalDrawn;
                {
                    ScopedCoutCapture cap;
                    g.useGuohe(g.p2, g.p1);
                }
                vr.check(g.p1->totalDrawn == drawn2 + 1 && g.p1->handCards.size() == 1,
                         "v1214 lianying guohe: Guohe on Lu Xun's last card triggers Lianying");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 lianying zhangba/tuxi/guohe invariants: " + err);
            }
        }
    }

    { // (5) 孙尚香【枭姬】全路径离装与【白银狮子】联动（含低牌堆触发洗牌时的中段守恒）
        General* ssx = findGeneral(predXiaoji);
        General* sima = findGeneral(predFankui);
        vr.check(ssx != NULL && sima != NULL, "v1214 xiaoji paths: generals exist");
        if (ssx != NULL && sima != NULL) {
            // (5a) 受伤孙尚香用【八卦阵】顶替【白银狮子】，且牌堆仅剩 1 张迫使【枭姬】摸第 2 张时洗牌：回 1 血 + 摸 2 张 + 牌堆守恒
            {
                Game g(0x12140B);
                g.p1->setGeneral(ssx);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                g.p1->hp = 2; // 2/3 受伤
                Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
                Card bg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAGUA_ZHEN; });
                vr.check(by.uid > 0 && bg.uid > 0, "v1214 xiaoji+baiyin swap: cards found");
                g.p1->armor = by;
                g.p1->gainCard(bg, true);
                // 把牌堆压到仅剩 1 张（其余移至弃牌堆），迫使 draw(2) 在第二张触发洗牌，验证中段无重复 uid
                while (g.drawPile.size() > 1) {
                    g.discardPile.push_back(g.drawPile.back());
                    g.drawPile.pop_back();
                }
                {
                    ScopedCoutCapture cap;
                    g.equipCard(g.p1, 0);
                }
                vr.check(g.p1->hp == 3, "v1214 xiaoji+baiyin swap: Baiyin Shi heals 1 HP (2 -> 3)");
                vr.check(g.p1->armor.has_value() && samePhysicalCard(*g.p1->armor, bg),
                         "v1214 xiaoji+baiyin swap: Bagua Zhen equipped");
                vr.check(g.p1->handCards.size() == 2, "v1214 xiaoji+baiyin swap: Xiaoji drew 2 cards");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 xiaoji+baiyin swap invariants: " + err);
            }
            // (5b) 孙尚香经由 借刀交武器 / 顺手牵羊 / 司马懿反馈 失装备均触发【枭姬】
            {
                Game g(0x12140C);
                g.p1->setGeneral(ssx); g.p2->setGeneral(sima);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card qg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGGANG; });
                Card rw = takeCardMatching(g, [](const Card& c) { return c.type == CARD_RENWANG_DUN; });
                Card jd = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JIEDAO; });
                Card ss = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHUNSHOU; });
                vr.check(qg.uid > 0 && rw.uid > 0 && jd.uid > 0 && ss.uid > 0, "v1214 xiaoji multi-path: cards found");
                g.p1->weapon = qg;
                g.p2->gainCard(jd, true);
                int d0 = g.p1->totalDrawn;
                {
                    ScopedCoutCapture cap;
                    g.useJiedao(g.p2, g.p1); // 孙尚香无杀交出武器 → 触发枭姬
                }
                vr.check(!g.p1->hasWeapon() && g.p1->totalDrawn == d0 + 2,
                         "v1214 xiaoji multi-path: handing weapon via Jiedao triggers Xiaoji (+2)");
                // 顺手牵羊牵走防具 → 触发枭姬
                while (!g.p1->handCards.empty()) g.p1->takeHandCardAt(0, true);
                g.p1->armor = rw;
                g.p2->gainCard(ss, true);
                int d1 = g.p1->totalDrawn;
                {
                    ScopedCoutCapture cap;
                    g.useShunshou(g.p2, g.p1);
                }
                vr.check(!g.p1->hasArmor() && g.p1->totalDrawn == d1 + 2,
                         "v1214 xiaoji multi-path: Shunshou stealing armor triggers Xiaoji (+2)");
                // 司马懿反馈拿走装备 → 触发枭姬
                while (!g.p1->handCards.empty()) g.p1->takeHandCardAt(0, true);
                Card gd = takeCardMatching(g, [](const Card& c) { return c.type == CARD_GUDING_DAO; });
                g.p1->weapon = gd;
                int d2 = g.p1->totalDrawn;
                {
                    ScopedCoutCapture cap;
                    g.dealSkillDamage(g.p1, g.p2, 1);
                }
                vr.check(!g.p1->hasWeapon() && g.p1->totalDrawn == d2 + 2,
                         "v1214 xiaoji multi-path: Sima Yi Fankui taking weapon triggers Xiaoji (+2)");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 xiaoji multi-path invariants: " + err);
            }
        }
    }

    { // (6) 多濒死与求桃座次顺序 + AOE 多人依次濒死 + 华佗回合内不可急救
        // (6a) 5 人身份局：currentTurnPlayer=1号位主公（有桃）先于 2号位濒死忠臣（有酒）被询问，主公先救→忠臣保留酒
        {
            Game g(0x12140D);
            setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Card tao1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            Card jiu2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JIU; });
            Card tao4 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(tao1.uid > 0 && jiu2.uid > 0 && tao4.uid > 0, "v1214 dying order A: cards found");
            g.seatAt(0)->gainCard(tao1, true);
            g.seatAt(1)->gainCard(jiu2, true);
            g.seatAt(3)->gainCard(tao4, true);
            g.seatAt(1)->hp = 0;
            g.currentTurnPlayer = g.seatAt(0); // 1 号位为当前回合角色 → 顺序 1 → 2 → 3 → 4 → 5
            {
                ScopedCoutCapture cap;
                g.resolveDyingState(g.seatAt(1));
            }
            vr.check(!g.seatAt(1)->isDead && g.seatAt(1)->hp == 1, "v1214 dying order A: seat2 rescued to 1 HP");
            vr.check(g.seatAt(0)->handCards.empty(), "v1214 dying order A: seat1 (currentTurnPlayer) used Tao first");
            vr.check(g.seatAt(1)->handCards.size() == 1 && samePhysicalCard(g.seatAt(1)->handCards[0], jiu2),
                     "v1214 dying order A: dying seat2 keeps Jiu because earlier seat1 already rescued");
            vr.check(g.seatAt(3)->handCards.size() == 1 && samePhysicalCard(g.seatAt(3)->handCards[0], tao4),
                     "v1214 dying order A: later seat4 keeps Tao");
            string err;
            vr.check(g.validateInvariants(&err), "v1214 dying order A invariants: " + err);
        }
        // (6b) 濒死需 2 点回复（hp=-1）：1 号位先出 1 桃（-1→0），随后 2 号位自救出 1 酒（0→1），4 号位保留桃
        {
            Game g(0x12140E);
            setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Card tao1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            Card jiu2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JIU; });
            Card tao4 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            g.seatAt(0)->gainCard(tao1, true);
            g.seatAt(1)->gainCard(jiu2, true);
            g.seatAt(3)->gainCard(tao4, true);
            g.seatAt(1)->hp = -1;
            g.currentTurnPlayer = g.seatAt(0);
            {
                ScopedCoutCapture cap;
                g.resolveDyingState(g.seatAt(1));
            }
            vr.check(!g.seatAt(1)->isDead && g.seatAt(1)->hp == 1, "v1214 dying order B: rescued from -1 to +1");
            vr.check(g.seatAt(0)->handCards.empty() && g.seatAt(1)->handCards.empty(),
                     "v1214 dying order B: seat1 Tao (-1->0) then seat2 Jiu (0->1)");
            vr.check(g.seatAt(3)->handCards.size() == 1, "v1214 dying order B: seat4 keeps Tao");
            string err;
            vr.check(g.validateInvariants(&err), "v1214 dying order B invariants: " + err);
        }
        // (6c) AOE（南蛮入侵）多人依次濒死：2 号位忠臣被主公救回，3 号位反贼无救阵亡，4 号位忠臣正常扣血存活
        {
            Game g(0x12140F);
            setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_LOYALIST, ID_RENEGADE);
            Card nm = takeCardMatching(g, [](const Card& c) { return c.type == CARD_NANMANRUQIN; });
            Card tao1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
            vr.check(nm.uid > 0 && tao1.uid > 0, "v1214 aoe multi-dying: cards found");
            g.seatAt(0)->gainCard(nm, true);
            g.seatAt(0)->gainCard(tao1, true);
            g.seatAt(1)->hp = 1; // 忠臣，无杀，濒死后由 1 号位主公救回
            g.seatAt(2)->hp = 1; // 反贼，无杀，无人救阵亡
            g.seatAt(3)->hp = 2; // 忠臣，扣 1 血存活
            g.currentTurnPlayer = g.seatAt(0);
            {
                ScopedCoutCapture cap;
                g.useNanman(g.seatAt(0), NULL);
            }
            vr.check(!g.seatAt(1)->isDead && g.seatAt(1)->hp == 1, "v1214 aoe multi-dying: seat2 rescued by lord");
            vr.check(g.seatAt(2)->isDead, "v1214 aoe multi-dying: seat3 rebel dies in sequence");
            vr.check(!g.seatAt(3)->isDead && g.seatAt(3)->hp == 1, "v1214 aoe multi-dying: seat4 resolves after seat3");
            string err;
            vr.check(g.validateInvariants(&err), "v1214 aoe multi-dying invariants: " + err);
        }
        // (6d) 华佗【急救】：自己回合内不能发动【急救】，回合外可用红牌当桃
        {
            Game g(0x121410);
            General* huatuo = findGeneral(predJijiu);
            vr.check(huatuo != NULL, "v1214 jijiu on-turn: Hua Tuo exists");
            if (huatuo != NULL) {
                g.p1->setGeneral(huatuo);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card redCard = takeCardMatching(g, [](const Card& c) { return c.red && c.type == CARD_SHA; });
                g.p1->gainCard(redCard, true);
                g.p1->hp = 0;
                g.currentTurnPlayer = g.p1; // 自己回合内：不可发动急救
                {
                    ScopedCoutCapture cap;
                    g.resolveDyingState(g.p1);
                }
                vr.check(g.p1->isDead, "v1214 jijiu on-turn: Hua Tuo cannot use Jijiu during his own turn");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 jijiu on-turn invariants: " + err);
            }
        }
    }

    { // (7) 吕蒙【克己】 + 张辽【突袭】 + 诸葛亮【观星】 + 黄忠【烈弓】 + 吕布【无双】 + 黄月英 + 甄姬 + 许褚 + 袁术
        // (7a) 吕蒙【克己】：回合外响应南蛮打出杀不影响克己；自己出牌阶段内决斗打出杀/出杀使克己失效
        {
            General* lvmeng = findGeneral(predKeji);
            vr.check(lvmeng != NULL, "v1214 keji: Lv Meng exists");
            if (lvmeng != NULL) {
                // 回合外响应南蛮打杀 → usedShaThisTurn 保持 false → 自己弃牌阶段仍可克己
                Game g(0x121411);
                g.p1->setGeneral(lvmeng);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card nm = takeCardMatching(g, [](const Card& c) { return c.type == CARD_NANMANRUQIN; });
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card c1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                Card c2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                Card c3 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WUXIE; });
                g.p2->gainCard(nm, true);
                g.p1->gainCard(sha, true);
                g.p1->gainCard(c1, true);
                g.p1->gainCard(c2, true);
                g.p1->gainCard(c3, true);
                g.p1->hp = 1; // 手牌上限 1，现 3 张非杀牌 + 1 杀
                g.currentTurnPlayer = g.p2; // p2 的回合（吕蒙回合外）
                {
                    ScopedCoutCapture cap;
                    g.useNanman(g.p2, g.p1);
                }
                vr.check(!g.p1->usedShaThisTurn, "v1214 keji off-turn: playing Sha in Nanman out of turn does NOT set usedShaThisTurn");
                {
                    ScopedCoutCapture cap;
                    g.discardPhase(g.p1);
                }
                vr.check(g.p1->handCards.size() == 3, "v1214 keji off-turn: Lv Meng triggers Keji and keeps all 3 cards at 1 HP");
                // 自己出牌阶段内通过【决斗】打出【杀】→ usedShaThisTurn 必须置 true → 克己失效，须弃牌至体力上限
                Card duel = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JU_DUEL; });
                Card sha1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                Card sha2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                g.p1->gainCard(duel, true);
                g.p1->gainCard(sha1, true);
                g.p2->gainCard(sha2, true);
                g.currentTurnPlayer = g.p1;
                g.currentPhase = PHASE_PLAY;
                {
                    ScopedCoutCapture cap;
                    g.useDuel(g.p1, g.p2);
                }
                g.currentPhase = PHASE_NONE;
                vr.check(g.p1->usedShaThisTurn, "v1214 keji own-duel: playing Sha during own play-phase Duel sets usedShaThisTurn");
                {
                    ScopedCoutCapture cap;
                    g.discardPhase(g.p1);
                }
                vr.check(g.p1->handCards.size() == 1, "v1214 keji own-duel: Keji disabled, discarded down to hp(1)");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 keji invariants: " + err);
            }
        }
        // (7b) 张辽【突袭】：全场敌方无手牌时优雅回退正常摸牌（摸 2 张，不吞摸牌阶段）
        {
            General* zhangliao = findGeneral(predTuxi);
            vr.check(zhangliao != NULL, "v1214 tuxi empty: Zhang Liao exists");
            if (zhangliao != NULL) {
                Game g(0x121412);
                g.p1->setGeneral(zhangliao);
                g.p1->isAI = false; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                std::vector<InputAction> acts;
                acts.push_back(InputAction{1, 0, "0"}); // 结束出牌阶段
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                string out;
                {
                    ScopedCoutCapture cap;
                    g.startTurn(g.p1, g.p2);
                    out = cap.text();
                }
                vr.check(out.find("没有其他角色有手牌，无法发动，正常摸牌") != string::npos,
                         "v1214 tuxi empty: gracefully falls back to normal draw");
                vr.check(g.p1->totalDrawn == 2 && g.p1->handCards.size() == 2,
                         "v1214 tuxi empty: drew 2 cards normally");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 tuxi empty invariants: " + err);
            }
        }
        // (7c) 诸葛亮【观星】：牌堆不足 5 张但弃牌堆可洗回 → 正常洗回观 5 张；牌堆+弃牌堆共不足 5 张 → 安全钳制不重复发牌
        {
            General* zhuge = findGeneral(predGuanxing);
            vr.check(zhuge != NULL, "v1214 guanxing low-deck: Zhuge Liang exists");
            if (zhuge != NULL) {
                // 场景 1：drawPile=2, discardPile=6, 5 人存活 (X=5) → 洗回弃牌堆并观 5 张
                {
                    Game g(0x121413);
                    setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
                    g.p1->setGeneral(zhuge);
                    // 将多余牌先放入 seatAt(1) 手牌，只留 drawPile=2, discardPile=6
                    while (g.drawPile.size() > 8) {
                        g.seatAt(1)->gainCard(g.drawPile.back(), true);
                        g.drawPile.pop_back();
                    }
                    while (g.drawPile.size() > 2) {
                        g.discardPile.push_back(g.drawPile.back());
                        g.drawPile.pop_back();
                    }
                    vr.check(g.drawPile.size() == 2 && g.discardPile.size() == 6, "v1214 guanxing reshuffle: setup 2+6");
                    string out;
                    {
                        ScopedCoutCapture cap;
                        zhuge->onTurnStart(g.p1, g.seatAt(1));
                        out = cap.text();
                    }
                    vr.check(out.find("观看牌堆顶 5 张牌") != string::npos, "v1214 guanxing reshuffle: viewed 5 cards");
                    vr.check(g.drawPile.size() == 8 && g.discardPile.empty(), "v1214 guanxing reshuffle: all 8 cards in drawPile");
                    string err;
                    vr.check(g.validateInvariants(&err), "v1214 guanxing reshuffle invariants: " + err);
                }
                // 场景 2：drawPile=2, discardPile=1（总共仅 3 张 < 5）→ 安全钳制到 3 张，不触发 initDeck 破坏牌数守恒
                {
                    Game g(0x121414);
                    setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
                    g.p1->setGeneral(zhuge);
                    while (g.drawPile.size() > 3) {
                        g.seatAt(1)->gainCard(g.drawPile.back(), true);
                        g.drawPile.pop_back();
                    }
                    g.discardPile.push_back(g.drawPile.back());
                    g.drawPile.pop_back();
                    vr.check(g.drawPile.size() == 2 && g.discardPile.size() == 1, "v1214 guanxing clamp: setup 2+1");
                    string out;
                    {
                        ScopedCoutCapture cap;
                        zhuge->onTurnStart(g.p1, g.seatAt(1));
                        out = cap.text();
                    }
                    vr.check(out.find("观看牌堆顶 3 张牌") != string::npos, "v1214 guanxing clamp: clamped X from 5 to 3");
                    vr.check(g.drawPile.size() == 3 && g.discardPile.empty(), "v1214 guanxing clamp: 3 cards preserved");
                    string err;
                    vr.check(g.validateInvariants(&err), "v1214 guanxing clamp invariants: " + err);
                }
            }
        }
        // (7d) 黄忠【烈弓】：条件1(手牌>=体力) / 条件2(手牌<=攻击范围) / 两条件均不满足(可闪避)
        {
            General* hz = findGeneral(predHuangZhong);
            vr.check(hz != NULL, "v1214 liegong: Huang Zhong exists");
            if (hz != NULL) {
                for (int phase = 0; phase < 3; ++phase) {
                    Game g(0x121415 + phase);
                    g.p1->setGeneral(hz);
                    g.p1->isAI = true; g.p2->isAI = true;
                    g.p1->handCards.clear(); g.p2->handCards.clear();
                    Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.red; });
                    Card shan = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; });
                    g.p1->gainCard(sha, true);
                    g.p2->gainCard(shan, true);
                    if (phase == 0) {
                        // phase 0: hp=2, range=1, targetHand=2 (2>=hp 且 2>range → 条件1 触发)
                        g.p1->hp = 2;
                        g.p2->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; }), true);
                    } else if (phase == 1) {
                        // phase 1: hp=4, weapon=麒麟弓(range=5), targetHand=3 (3<hp 且 3<=range → 条件2 触发)
                        g.p1->hp = 4;
                        g.p1->weapon = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QILIN; });
                        g.p2->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; }), true);
                        g.p2->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; }), true);
                    } else {
                        // phase 2: hp=4, range=1, targetHand=2 (1 < 2 < 4 → 两条件均不满足，可出闪)
                        g.p1->hp = 4;
                        g.p2->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; }), true);
                    }
                    int hp2 = g.p2->hp;
                    {
                        ScopedCoutCapture cap;
                        g.useSha(g.p1, g.p2);
                    }
                    if (phase < 2) {
                        vr.check(g.p2->hp == hp2 - 1 && g.p2->countCard(CARD_SHAN) == 1,
                                 phase == 0 ? "v1214 liegong cond1 (hand>=hp): unrespondable"
                                            : "v1214 liegong cond2 (hand<=range): unrespondable");
                    } else {
                        vr.check(g.p2->hp == hp2 && g.p2->countCard(CARD_SHAN) == 0,
                                 "v1214 liegong neither: target dodges with Shan");
                    }
                    string err;
                    vr.check(g.validateInvariants(&err), "v1214 liegong invariants: " + err);
                }
            }
        }
        // (7e) 吕布【无双】：出杀需2闪；主动决斗与被决斗对方每次均需出2杀
        {
            General* lvbu = findGeneral(predWushuang);
            vr.check(lvbu != NULL, "v1214 wushuang: Lv Bu exists");
            if (lvbu != NULL) {
                // 出杀 vs 1 闪（受伤且 1 闪被消耗）vs 2 闪（成功闪避）
                for (int shans = 1; shans <= 2; ++shans) {
                    Game g(0x121418 + shans);
                    g.p1->setGeneral(lvbu);
                    g.p1->isAI = true; g.p2->isAI = true;
                    g.p1->handCards.clear(); g.p2->handCards.clear();
                    g.p1->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; }), true);
                    for (int k = 0; k < shans; ++k)
                        g.p2->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHAN; }), true);
                    int hp2 = g.p2->hp;
                    { ScopedCoutCapture cap; g.useSha(g.p1, g.p2); }
                    vr.check(g.p2->handCards.empty(), "v1214 wushuang sha: all Shan consumed");
                    vr.check(shans == 1 ? (g.p2->hp == hp2 - 1) : (g.p2->hp == hp2),
                             shans == 1 ? "v1214 wushuang sha: 1 Shan fails and takes 1 dmg"
                                        : "v1214 wushuang sha: 2 Shans dodge");
                    string err;
                    vr.check(g.validateInvariants(&err), "v1214 wushuang sha invariants: " + err);
                }
                // 被决斗：p2 对吕布用【决斗】，吕布仅需出 1 杀，p2 须出 2 杀（仅 1 杀则 p2 受伤）
                {
                    Game g(0x12141B);
                    g.p1->setGeneral(lvbu);
                    g.p1->isAI = true; g.p2->isAI = true;
                    g.p1->handCards.clear(); g.p2->handCards.clear();
                    g.p2->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_JU_DUEL; }), true);
                    g.p1->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; }), true); // 吕布 1 杀
                    g.p2->gainCard(takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; }), true); // 对手仅 1 杀（不足 2 杀）
                    int hp1 = g.p1->hp, hp2 = g.p2->hp;
                    { ScopedCoutCapture cap; g.useDuel(g.p2, g.p1); }
                    vr.check(g.p1->hp == hp1 && g.p2->hp == hp2 - 1 && g.p1->handCards.empty() && g.p2->handCards.empty(),
                             "v1214 wushuang passive duel: Lv Bu plays 1 Sha, opponent fails with only 1 Sha and takes 1 dmg");
                    string err;
                    vr.check(g.validateInvariants(&err), "v1214 wushuang passive duel invariants: " + err);
                }
            }
        }
        // (7f) 黄月英【集智】（铁索重铸不触发 vs 铁索横置触发）+【奇才】（距离 2 顺手/兵粮合法）
        {
            General* hyy = findGeneral(predJizhi);
            vr.check(hyy != NULL, "v1214 hyy: Huang Yueying exists");
            if (hyy != NULL) {
                Game g(0x12141C);
                setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
                g.p1->setGeneral(hyy);
                Card ts1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TIESUO; });
                Card ts2 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TIESUO; });
                Card targetCard = takeCardMatching(g, [](const Card& c) { return c.type == CARD_TAO; });
                g.p1->gainCard(ts1, true);
                g.p1->gainCard(ts2, true);
                g.seatAt(2)->gainCard(targetCard, true); // 距离 2（5 人局 1 号位到 3 号位距离为 2）
                vr.check(g.distanceBetween(g.p1, g.seatAt(2)) == 2, "v1214 hyy qicai: distance is 2");
                vr.check(g.trickTargetInRange(g.p1, g.seatAt(2), CARD_SHUNSHOU)
                         && g.trickTargetInRange(g.p1, g.seatAt(2), CARD_BINGLIANGCUNDUAN),
                         "v1214 hyy qicai: Shunshou and Bingliang ignore distance 1 limit");
                int d0 = g.p1->totalDrawn;
                { ScopedCoutCapture cap; g.useTiesuoRecast(g.p1); }
                vr.check(g.p1->totalDrawn == d0 + 1, "v1214 hyy jizhi: Tiesuo recast draws 1 only (NO Jizhi)");
                int d1 = g.p1->totalDrawn;
                { ScopedCoutCapture cap; g.useTiesuo(g.p1, g.seatAt(2), 1); }
                vr.check(g.p1->totalDrawn == d1 + 1, "v1214 hyy jizhi: using Tiesuo to chain triggers Jizhi (+1)");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 hyy invariants: " + err);
            }
        }
        // (7g) 甄姬【倾国】：黑色手牌抵消万箭齐发；红色手牌与黑色装备区牌不可当【闪】
        {
            General* zj = findGeneral(predQingguo);
            vr.check(zj != NULL, "v1214 qingguo: Zhen Ji exists");
            if (zj != NULL) {
                Game g(0x12141D);
                g.p2->setGeneral(zj);
                g.p1->isAI = true; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card wj1 = takeCardMatching(g, [](const Card& c) { return c.type == CARD_WANJIANQIFA; });
                Card blkHand = takeCardMatching(g, [](const Card& c) { return !c.red && c.type == CARD_SHA; });
                Card redHand = takeCardMatching(g, [](const Card& c) { return c.red && c.type == CARD_SHA; });
                Card blkEquip = takeCardMatching(g, [](const Card& c) { return !c.red && c.type == CARD_QINGGANG; });
                g.p1->gainCard(wj1, true);
                g.p2->gainCard(blkHand, true);
                g.p2->gainCard(redHand, true);
                g.p2->weapon = blkEquip;
                int hp2 = g.p2->hp;
                { ScopedCoutCapture cap; g.useWanjian(g.p1, g.p2); }
                vr.check(g.p2->hp == hp2 && discardHas(g, blkHand) && g.p2->handCards.size() == 1
                         && samePhysicalCard(g.p2->handCards[0], redHand) && g.p2->weapon.has_value(),
                         "v1214 qingguo: black hand card dodges Wanjian");
                // 仅剩红手牌与黑装备，无法发动【倾国】响应【杀】
                Card sha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA && c.red; });
                g.p1->gainCard(sha, true);
                { ScopedCoutCapture cap; g.useSha(g.p1, g.p2); }
                vr.check(g.p2->hp == hp2 - 1 && g.p2->weapon.has_value() && g.p2->handCards.size() == 1,
                         "v1214 qingguo: red hand card & black equipment cannot act as Shan");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 qingguo invariants: " + err);
            }
        }
        // (7h) 许褚【裸衣】：回合内杀/决斗 +1 伤害；回合结束自动清理 luoyiActive，回合外决斗不再 +1
        {
            General* xuchu = findGeneral(predLuoyi);
            vr.check(xuchu != NULL, "v1214 luoyi: Xu Chu exists");
            if (xuchu != NULL) {
                Game g(0x12141E);
                g.p1->setGeneral(xuchu);
                g.p1->isAI = false; g.p2->isAI = true;
                g.p1->handCards.clear(); g.p2->handCards.clear();
                Card duel = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JU_DUEL; });
                g.p1->gainCard(duel, true);
                int drawnBefore = g.p1->totalDrawn;
                std::vector<InputAction> acts;
                acts.push_back(InputAction{0, 1, ""}); // 摸牌阶段确认发动【裸衣】（摸 1 张）
                acts.push_back(InputAction{1, 0, "0"}); // 结束出牌阶段（本回合不打决斗，测试结束清理）
                ReplayInput in(acts);
                ScopedConsoleInput inputGuard(&in);
                {
                    ScopedCoutCapture cap;
                    g.startTurn(g.p1, g.p2);
                }
                vr.check(g.p1->totalDrawn == drawnBefore + 1, "v1214 luoyi: drew 2-1=1 card");
                vr.check(!g.p1->luoyiActive, "v1214 luoyi: luoyiActive cleared at end of Xu Chu's turn");
                // 回合外对手向许褚发起决斗，许褚赢决斗只造成 1 点伤害（不再 +1）
                g.p1->isAI = true;
                Card oppDuel = takeCardMatching(g, [](const Card& c) { return c.type == CARD_JU_DUEL; });
                Card xSha = takeCardMatching(g, [](const Card& c) { return c.type == CARD_SHA; });
                g.p2->gainCard(oppDuel, true);
                g.p1->gainCard(xSha, true);
                int hp2 = g.p2->hp;
                g.currentTurnPlayer = g.p2;
                { ScopedCoutCapture cap; g.useDuel(g.p2, g.p1); }
                vr.check(g.p2->hp == hp2 - 1, "v1214 luoyi off-turn: off-turn Duel deals normal 1 damage");
                // 回合内开启裸衣后决斗造成 2 点伤害
                g.p1->luoyiActive = true;
                g.currentTurnPlayer = g.p1;
                { ScopedCoutCapture cap; g.useDuel(g.p1, g.p2); }
                vr.check(g.p2->hp == hp2 - 3, "v1214 luoyi on-turn: on-turn Duel deals 1+1=2 damage");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 luoyi invariants: " + err);
            }
        }
        // (7i) 袁术【庸肆】：弃牌阶段须弃置 X 张牌（含装备区，手牌不足时连同装备一并弃置，白银狮子离场回血）
        {
            General* ys = findGeneral(predYongsi);
            General* gy = findGeneral(predWusheng);
            General* sq = findGeneral(predZhiheng);
            vr.check(ys != NULL && gy != NULL && sq != NULL, "v1214 yongsi: generals exist");
            if (ys != NULL && gy != NULL && sq != NULL) {
                Game g(0x12141F);
                setupIdentity5(g, ID_LOYALIST, ID_REBEL, ID_REBEL, ID_RENEGADE);
                g.p1->setGeneral(ys);          // 群(0)
                g.seatAt(1)->setGeneral(gy);   // 蜀(2)
                g.seatAt(2)->setGeneral(sq);   // 吴(3)
                g.seatAt(3)->setGeneral(gy);   // 蜀(2)
                g.seatAt(4)->setGeneral(sq);   // 吴(3) → 共 3 个存活势力（群/蜀/吴）
                vr.check(g.aliveFactionCount() == 3, "v1214 yongsi: 3 distinct alive factions");
                g.p1->hp = 3; // 3/5 受伤（主公+1上限）
                Card by = takeCardMatching(g, [](const Card& c) { return c.type == CARD_BAIYIN_SHI; });
                Card qg = takeCardMatching(g, [](const Card& c) { return c.type == CARD_QINGGANG; });
                vr.check(by.uid > 0 && qg.uid > 0, "v1214 yongsi: equips found");
                g.p1->armor = by;
                g.p1->weapon = qg; // 0 手牌 + 2 装备（总数 2 < 3，庸肆应全部弃置并触发白银狮子回 1 血）
                {
                    ScopedCoutCapture cap;
                    g.discardPhase(g.p1);
                }
                vr.check(!g.p1->hasArmor() && !g.p1->hasWeapon() && discardHas(g, by) && discardHas(g, qg),
                         "v1214 yongsi: discards equipped cards when hand is insufficient");
                vr.check(g.p1->hp == 4, "v1214 yongsi: discarding Baiyin Shi via Yongsi heals 1 HP (3 -> 4)");
                string err;
                vr.check(g.validateInvariants(&err), "v1214 yongsi invariants: " + err);
            }
        }
    }

    { // (8) 控制台规则速查校准（showRuleHelp 覆盖全 27 名具名武将、5 模式、全快捷键与官方 FAQ，无过时表述）
        Game g(0x121420);
        string help;
        {
            ScopedCoutCapture cap;
            g.showRuleHelp();
            help = cap.text();
        }
        vr.check(help.find("27 名具名武将") != string::npos, "v1214 help: lists 27 named generals");
        vr.check(help.find("5 种游戏模式") != string::npos && help.find("身份局·5 人") != string::npos
                 && help.find("身份局·8 人") != string::npos,
                 "v1214 help: lists all 5 modes including 5p/8p identity");
        vr.check(help.find("判定区后置先判（LIFO）") != string::npos
                 && help.find("【铁索连环】属性伤害先解除自身横置") != string::npos
                 && help.find("郭嘉【天妒】获得最终生效的判定牌") != string::npos,
                 "v1214 help: includes official FAQ rules summary");
        vr.check(help.find("c=制衡") != string::npos && help.find("k=苦肉") != string::npos
                 && help.find("q=奇袭/青囊") != string::npos && help.find("g=国色") != string::npos
                 && help.find("r=仁德") != string::npos && help.find("j=结姻/激将") != string::npos
                 && help.find("l=离间") != string::npos && help.find("f=反间") != string::npos,
                 "v1214 help: includes all active skill hotkeys");
        // 核对全部 27 名具名武将名称都在速查文本中出现
        bool all27Present = true;
        for (int i = 1; i < GeneralRegistry::count(); ++i) {
            General* gen = GeneralRegistry::get(i);
            if (gen != NULL && help.find(gen->name()) == string::npos) all27Present = false;
        }
        vr.check(all27Present, "v1214 help: all 27 named generals present in showRuleHelp");
        // 确认无过时表述残留
        vr.check(help.find("第五批 6 名") == string::npos && help.find("为身份局铺路") == string::npos
                 && help.find("弃置任意张手牌") == string::npos && help.find("黑色手牌当【过河拆桥】") == string::npos
                 && help.find("方块手牌当【乐不思蜀】") == string::npos && help.find("红色手牌当【桃】") == string::npos,
                 "v1214 help: no outdated skill/mode descriptions remain");
    }
}
