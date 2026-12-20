#include "game.h"
#include "console.h"
#include "ai.h"
#include "ai_view.h"
#include <cmath>
#include <cstdint>
using namespace std;

// AI 判断对目标使用拆/顺是否划算：对方只剩残血【白银狮子】时，拆掉反而帮其回血
bool aiWorthDisrupting(Player* target, bool toThief, Player* thief) {
    if (target == NULL || target->totalCards() == 0) return false;
    // 目标是我方友方（2v2 队友 / 身份局已表明的友方）：只有其判定区存在【乐不思蜀】/【兵粮寸断】/【闪电】时才值得帮拆
    bool ally = (thief != NULL && thief != target)
        && ((thief->game != NULL) ? thief->game->aiIsAlly(thief, target) : (thief->team == target->team));
    if (ally) {
        for (std::size_t j = 0; j < target->judgeArea.size(); ++j) {
            CardType jt = target->judgeArea[j].type;
            if (jt == CARD_LEBUSISHU || jt == CARD_BINGLIANGCUNDUAN || jt == CARD_SHANDIAN) return true;
        }
        return false;
    }
    // 敌方只剩判定区的牌（乐/兵/闪电）：拆了等于帮对手解除判定，不值得
    if (target->handCards.empty() && !target->hasWeapon() && !target->hasArmor()
        && !target->hasOffMount() && !target->hasDefMount() && !target->judgeArea.empty()) return false;
    if (target->totalCards() == 1 && !target->hasWeapon() && target->armorType() == CARD_BAIYIN_SHI
        && target->handCards.empty() && target->hp < target->maxHp) {
        if (!(toThief && thief->hp < thief->maxHp)) return false;
    }
    // 【陆逊·连营】用【过河拆桥】拆掉其最后一张手牌会立刻触发连营补回一张，等于白亏一张牌，不值得
    if (!toThief && target->general != NULL && target->general->hasLianying()
        && target->handCards.size() == 1 && target->totalCards() == 1) return false;
    return true;
}

// ==================== 无懈可击结算 ====================
// 【AI 优化】AI 的【无懈可击】决策：严格基于公开信念（aiIsAlly/aiIsFoe），按“是否希望该锦囊对 target 生效”的极性确定性判断：
// · asCounter=false（当前尚未被抵消，锦囊将对 target 生效）：仅当希望阻止它生效时出无懈；
// · asCounter=true（当前已被抵消，锦囊将不生效）：仅当希望救回它令其生效时出反无懈。
bool Game::aiShouldUseWuxieImpl(Player* self, Player* target, CardType t, bool asCounter, bool holdLastForJudge) {
Player* other = otherPlayer(self);
bool aimAtSelf = (target == self);
bool aimAtAlly = (target != NULL && !aimAtSelf && aiIsAlly(self, target));
bool aimFriendly = (aimAtSelf || aimAtAlly);
// 自己判定区已挂【乐不思蜀】/【兵粮寸断】且手里仅剩最后一张【无懈可击】：优先留给自己的关键判定
bool ownJudgeThreat = self->hasJudgeCard(CARD_LEBUSISHU) || self->hasJudgeCard(CARD_BINGLIANGCUNDUAN);
bool lastWuxieForOwnJudge = holdLastForJudge && (self->countCard(CARD_WUXIE) <= 1) && ownJudgeThreat;
Card cardInfo(t);
auto logDecision = [&](const char* why) {
cout << "AI 决策(无懈)：" << self->name << " 对【" << cardInfo.name << "】" << why << endl;
};
auto holdForJudge = [&]() -> bool {
if (!lastWuxieForOwnJudge) return false;
logDecision("保留最后一张【无懈可击】应对自己判定区的【乐不思蜀】/【兵粮寸断】。");
return true;
};

// 1) 延时锦囊（乐不思蜀 / 兵粮寸断 / 闪电）：对 target 有害
// 注意：自己判定阶段时 self == currentTurnPlayer 且 aimAtSelf == true，必须走“保护自己”而非“施法者”分支
if (t == CARD_LEBUSISHU || t == CARD_BINGLIANGCUNDUAN || t == CARD_SHANDIAN) {
if (aimFriendly) {
if (asCounter) return false; // 已被无懈保护，绝不反无懈害自己/友方
Player* v = target;
if (t == CARD_LEBUSISHU) {
if (v == self) return true; // 自己跳过整个出牌阶段，必挡
bool core = (v->handCards.size() >= 2 || v->hasWeapon()
|| (v->general != NULL && v->general->shaLimit() > 1) || v->hp <= 2 || v->isLord);
if (!core) return false;
if (lastWuxieForOwnJudge && !v->isLord && v->hp > 1) { holdForJudge(); return false; }
return true;
}
if (t == CARD_BINGLIANGCUNDUAN) {
if (v == self) return true; // 自己少摸 2 张，必挡
bool lowHandCore = (v->handCards.size() <= 2 || v->hasWeapon()
|| (v->general != NULL && v->general->shaLimit() > 1) || v->hp <= 2);
if (!lowHandCore) return false;
if (lastWuxieForOwnJudge && !v->isLord && v->hp > 1) { holdForJudge(); return false; }
return true;
}
return v->hp <= 2; // 闪电命中率低，残血必挡
}
// 延时锦囊指向非友方角色：绝不帮其无懈；若对方用无懈保护自己的乐/兵，则允许反无懈压制
if (!asCounter) return false;
if (t == CARD_SHANDIAN) return false;
if (holdForJudge()) return false;
cout << "AI 决策(无懈)：" << self->name << " 反制对手保护【" << cardInfo.name << "】的【无懈可击】，确保延时锦囊生效。" << endl;
return true;
}

// 2) 增益类锦囊（无中生有 / 五谷丰登 / 桃园结义）：对 target 有利
if (t == CARD_WUZHONGSHENGYOU || t == CARD_WUGU || t == CARD_TAOYUAN) {
if (aimFriendly) {
if (!asCounter) return false; // 本就要对友方/自己生效，绝不无懈
if (t == CARD_WUZHONGSHENGYOU) return (target == self) || !lastWuxieForOwnJudge;
if (t == CARD_WUGU) return (target == self) && !lastWuxieForOwnJudge;
return (target != NULL && target->hp <= 1); // 桃园仅在濒危时反无懈保回血
}
if (asCounter) return false; // 对手增益锦囊已被无懈，不再反制
if (t == CARD_WUZHONGSHENGYOU) {
if (holdForJudge()) return false;
return true; // 直接抵消对手摸 2 张
}
if (t == CARD_TAOYUAN) {
if (target == NULL || target->hp >= target->maxHp) return false;
if (isMultiPlayerMode()) {
if (target->hp <= 1) return true; // 阻止残血对手回血
if (holdForJudge()) return false;
bool allyHurt = false;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && aiIsAlly(self, q) && q->hp < q->maxHp) { allyHurt = true; break; }
}
return !allyHurt;
}
if (holdForJudge()) return false;
Player* e = (target != NULL) ? target : other;
return e != NULL && e->hp < e->maxHp && self->hp >= e->hp;
}
return false;
}

// 3) 自己或友方对友方使用【过河拆桥】（目的是拆掉友方判定区的延时锦囊）：希望其生效
if (t == CARD_GUOHECHAIQIAO && aimFriendly && currentTurnPlayer != NULL && aiIsAlly(self, currentTurnPlayer)) {
if (!asCounter) return false;
return !lastWuxieForOwnJudge;
}

// 4) 伤害/干扰类即时锦囊（决斗 / 南蛮 / 万箭 / 火攻 / 顺手 / 过河 / 借刀 / 铁索）：对 target 有害
if (aimFriendly) {
if (asCounter) return false; // 已被无懈挡下，绝不反无懈害自己/友方
Player* v = target;
// 【郭嘉/曹操 AI 加强】自己有【遗计】/【奸雄】：体力 >= 2 时受伤反而有收益，不浪费无懈
if (v == self && v->hp >= 2 && v->general != NULL
&& (v->general->hasYiji() || v->general->isJianxiong())
&& (t == CARD_NANMANRUQIN || t == CARD_WANJIANQIFA || t == CARD_JU_DUEL || t == CARD_HUOGONG)) {
cout << "AI 决策(无懈)：" << v->name << (v->general->hasYiji() ? " 有【遗计】" : " 有【奸雄】")
<< "，体力 " << v->hp << " 足够，受伤反而有收益，不用【无懈可击】。" << endl;
return false;
}
// —— 顺手/过河：按是否持有关键装备（连弩/防具/+1马/高阶武器）或濒危手牌决定，不再机械交无懈 ——
if (t == CARD_GUOHECHAIQIAO || t == CARD_SHUNSHOU) {
if (v->totalCards() == 0) return false;
bool keyGear = (v->weaponType() == CARD_ZHUGE_LIANNU || v->hasArmor() || v->hasDefMount()
|| (v->hasWeapon() && weaponRank((CardType)v->weaponType()) >= 6));
bool criticalHand = (v->hp <= 2 && (int)v->handCards.size() <= 1)
|| (v->hp <= 1 && (int)v->handCards.size() <= 2);
if (lastWuxieForOwnJudge) {
bool emergency = (v->weaponType() == CARD_ZHUGE_LIANNU) || (v->hp <= 1 && (v->hasArmor() || criticalHand));
if (!emergency) { holdForJudge(); return false; }
return true;
}
return keyGear || criticalHand;
}
// —— 致命即时锦囊：决斗 / 南蛮 / 万箭 / 火攻（濒死必救；非致命且需留无懈给自身判定时不交） ——
if (t == CARD_JU_DUEL) {
if (v->hp <= 1) return true;
if (holdForJudge()) return false;
if (v == self) return v->hp <= 2 || v->countCard(CARD_SHA) == 0;
return v->hp <= 2 || estimateResponse(self, v, CARD_SHA) < 45;
}
if (t == CARD_NANMANRUQIN) {
if (v->armorType() == CARD_TENGJIA) return false; // 藤甲免疫南蛮
bool hasShaResp = (v == self)
? (v->countCard(CARD_SHA) > 0 || (v->general != NULL
&& ((v->general->convertTag() == "武圣" && hasRedHandCard(v))
|| (v->general->convertTag() == "龙胆" && v->findCard(CARD_SHAN) != -1))))
: (estimateResponse(self, v, CARD_SHA) >= 50);
if (v->hp <= 1 && !hasShaResp) return true; // 濒死 AOE：积极无懈救命
if (holdForJudge()) return false;
if (v == self) return v->hp <= 3 && !hasShaResp;
return v->hp <= 2 && estimateResponse(self, v, CARD_SHA) < 60;
}
if (t == CARD_WANJIANQIFA) {
if (v->armorType() == CARD_TENGJIA) return false; // 藤甲免疫万箭
bool hasBlackHand = false;
if (v == self && v->general != NULL && v->general->isQingguo()) {
for (size_t i = 0; i < v->handCards.size(); ++i) if (!v->handCards[i].red) { hasBlackHand = true; break; }
}
bool hasShanResp = (v == self)
? (v->findCard(CARD_SHAN) != -1 || v->armorType() == CARD_BAGUA_ZHEN || hasBlackHand
|| (v->general != NULL && v->general->convertTag() == "龙胆" && v->findCard(CARD_SHA) != -1))
: (v->armorType() == CARD_BAGUA_ZHEN || estimateResponse(self, v, CARD_SHAN) >= 50);
if (v->hp <= 1 && !hasShanResp) return true; // 濒死 AOE：积极无懈救命
if (holdForJudge()) return false;
if (v == self) return v->hp <= 3 && !hasShanResp;
return v->hp <= 2 && v->armorType() != CARD_BAGUA_ZHEN && estimateResponse(self, v, CARD_SHAN) < 60;
}
if (t == CARD_HUOGONG) {
bool lethal = (v->hp <= 1) || (v->hp <= 2 && v->armorType() == CARD_TENGJIA);
if (lethal) return true;
if (holdForJudge()) return false;
return v->hp <= 2 || v->armorType() == CARD_TENGJIA;
}
if (t == CARD_JIEDAO) {
if (holdForJudge()) return false;
return v->hasWeapon();
}
return false; // 铁索等低危锦囊不浪费无懈
}

// 锦囊指向非友方角色：未抵消时绝不帮对手挡；若被对方无懈，则视我方施法权决定是否反无懈救回关键锦囊
if (!asCounter) return false;
if (t == CARD_TIESUO) return false;
if (currentTurnPlayer != NULL && aiIsAlly(self, currentTurnPlayer)) {
if (holdForJudge()) return false;
return true;
}
return false;
}

// 难度分派（v1.4.0）：
// · AI_TACTICAL：完整策略（含己方判定区威胁时保留最后一张无懈等全深度留牌）；
// · AI_STANDARD：与高手同源但关闭“最后一张无懈留防自己判定区”的深度留牌；
// · AI_CASUAL：仅做基础极性判断（对友方/自己有害锦囊就无懈，对敌方被反无懈的有害锦囊才反制）。
bool Game::aiShouldUseWuxieTactical(Player* self, Player* target, CardType t, bool asCounter) {
return aiShouldUseWuxieImpl(self, target, t, asCounter, true);
}
bool Game::aiShouldUseWuxieStandard(Player* self, Player* target, CardType t, bool asCounter) {
return aiShouldUseWuxieImpl(self, target, t, asCounter, false);
}
bool Game::aiShouldUseWuxieCasual(Player* self, Player* target, CardType t, bool asCounter) {
if (self == NULL || target == NULL) return false;
bool aimFriendly = (target == self) || aiIsAlly(self, target);
bool harmful = (t == CARD_LEBUSISHU || t == CARD_BINGLIANGCUNDUAN || t == CARD_SHANDIAN
|| t == CARD_JU_DUEL || t == CARD_NANMANRUQIN || t == CARD_WANJIANQIFA
|| t == CARD_HUOGONG || t == CARD_SHUNSHOU || t == CARD_GUOHECHAIQIAO || t == CARD_JIEDAO);
if (aimFriendly) {
if (!asCounter && harmful) return true;
return false;
}
if (asCounter && harmful && currentTurnPlayer != NULL
&& (currentTurnPlayer == self || aiIsAlly(self, currentTurnPlayer))) return true;
return false;
}
bool Game::aiShouldUseWuxie(Player* self, Player* target, CardType t, bool asCounter) {
if (self == NULL) return false;
if (self->aiDifficulty == AI_CASUAL) return aiShouldUseWuxieCasual(self, target, t, asCounter);
if (self->aiDifficulty == AI_STANDARD) return aiShouldUseWuxieStandard(self, target, t, asCounter);
return aiShouldUseWuxieTactical(self, target, t, asCounter);
}

// ==================== 全局记牌估算 ====================
// 估算对手手里握有某种牌的概率(0~100)，使用全局牌账而不是单回合衰减：
// 1) 总过牌量 D = 对手累计摸牌 totalDrawn + 顺手等获得 gainedCount
// 2) 累计使用/离手牌数 U = totalUsed；手牌守恒：当前手牌 H = D - U
// 3) 当前手牌数 H；弃牌堆 + 判定区 + 装备区等公开牌区由真牌堆状态实时扣减
// 4) 全局未知牌池 = 初始153张 - AI自己手牌 - 双方装备区 - 双方判定区 - 当前弃牌堆
// 5) 对手手牌视为从未知牌池中无放回抽 H 张，计算其中至少有一张 need 的超几何概率
// 构建估算用的未知牌池和抽样手牌数；成功返回 true
bool Game::prepareEstimatePool(Player* self, Player* opponent, int pool[CARD_TYPE_COUNT],
                         int &poolTotal, int &sampleH) {
    poolTotal = 0;
    sampleH = 0;
    int H = (int)opponent->handCards.size();
    if (H <= 0) return false;
    int passed = opponent->totalDrawn + opponent->gainedCount; // 对手总过牌量(含顺手获得)
    int used = opponent->totalUsed;                             // 对手累计使用/离手牌数
    int ledgerHand = passed - used;                             // 全局账本推算的剩余手牌
    sampleH = H;
    if (ledgerHand >= 0 && ledgerHand < sampleH) sampleH = ledgerHand; // 账本偏差时保守取小
    if (sampleH <= 0) return false;
    buildUnknownPoolAll(self, seatOrder, discardPile, cardNum, pool, poolTotal);
    if (poolTotal < sampleH) {
        // 正常真牌堆守恒下不会触发；极端异常时回退为初始牌型比例
        for (int i = 0; i < CARD_TYPE_COUNT; ++i) {
            int usedKnown = opponent->leftByType[i];
            if (usedKnown > cardNum[i]) usedKnown = cardNum[i];
            pool[i] = cardNum[i] - usedKnown;
            if (pool[i] < 0) pool[i] = 0;
        }
        poolTotal = 0;
        for (int i = 0; i < CARD_TYPE_COUNT; ++i) poolTotal += pool[i];
        if (poolTotal <= 0) {
            for (int i = 0; i < CARD_TYPE_COUNT; ++i) pool[i] = cardNum[i];
            poolTotal = cardNumTotal;
        }
    }
    return poolTotal > 0 && sampleH > 0;
}

// 估算对手手里至少有一张某种牌的概率(0~100)
// 【AI 优化】把对手的武将转化技能计入“有效响应牌”张数：
// 关羽【武圣】所有红色牌都能当【杀】（官方牌堆 76/153 为红）；赵云【龙胆】【闪】与【杀】互换
int Game::effectiveResponseCount(Player* opponent, const int pool[CARD_TYPE_COUNT], int poolTotal, CardType need) {
int c = pool[(int)need];
if (opponent == NULL || opponent->general == NULL) return c;
string tag = opponent->general->convertTag();
if (need == CARD_SHA) {
if (tag == "武圣") {
int deckTotal = (cardNumTotal > 0) ? cardNumTotal : 153;
int reds = (int)((double)poolTotal * (double)deckRedCount(deckWithMounts) / (double)deckTotal + 0.5); // 红色牌占比
if (reds > c) c = reds;
} else if (tag == "龙胆") {
c += pool[CARD_SHAN];
}
} else if (need == CARD_SHAN && tag == "龙胆") {
c += pool[CARD_SHA];
} else if (need == CARD_SHAN && opponent->general->isQingguo()) {
// 甄姬【倾国】：所有黑色手牌都能当【闪】
int deckTotal = (cardNumTotal > 0) ? cardNumTotal : 153;
int reds = (int)((double)poolTotal * (double)deckRedCount(deckWithMounts) / (double)deckTotal + 0.5);
int blacks = poolTotal - reds;
if (blacks > c) c = blacks;
}
if (c > poolTotal) c = poolTotal;
return c;
}

// 【AI 优化】明牌记忆：统计 self 确定知道在对手手里的牌（self->knownOppHand）
// 返回其中 type==need 的张数；knownTotal 输出已知手牌总数
int Game::knownOppCount(Player* self, CardType need, int &knownTotal, Player* about) {
PublicGameView view(this, self);
int aboutSeat = (about != NULL) ? view.seatOfPlayer(about) : -1;
knownTotal = 0;
int hit = 0;
const std::vector<Card>& kh = view.knownOppHand();
for (size_t i = 0; i < kh.size(); ++i) {
// 多人模式：只统计“确实在 about 手里”的明牌（牌主未知的历史记录按通用处理）
int ownerSeat = view.knownOppOwnerSeat(i);
if (about != NULL && ownerSeat >= 0 && ownerSeat != aboutSeat) continue;
knownTotal++;
if (kh[i].type == need) ++hit;
}
return hit;
}

// 从未知牌池/未知手牌数中扣除“已知手牌”（它们已不在未知池里）
void Game::subtractKnownHand(Player* self, int pool[CARD_TYPE_COUNT], int &poolTotal, int &sampleH,
int knownTotal, Player* about) {
int lim = (knownTotal < sampleH) ? knownTotal : sampleH;
int removed = 0;
for (size_t i = 0; i < self->knownOppHand.size() && removed < lim; ++i) {
if (about != NULL && i < self->knownOppOwner.size() && self->knownOppOwner[i] != NULL
&& self->knownOppOwner[i] != about) continue;
int t = (int)self->knownOppHand[i].type;
if (pool[t] > 0) pool[t]--;
if (poolTotal > 0) poolTotal--;
sampleH--;
removed++;
}
}

// 估算对手手里至少有一张某种牌的概率(0~100)
int Game::estimateResponse(Player* self, Player* opponent, CardType need) {
int knownTotal = 0;
int knownHit = knownOppCount(self, need, knownTotal, opponent);
if (knownHit > 0) return 100; // 明牌确定有
int pool[CARD_TYPE_COUNT];
int poolTotal = 0, sampleH = 0;
if (!prepareEstimatePool(self, opponent, pool, poolTotal, sampleH)) return 0;
if (knownTotal > 0) subtractKnownHand(self, pool, poolTotal, sampleH, knownTotal, opponent);
if (sampleH <= 0 || poolTotal <= 0) return 0;
int succ = effectiveResponseCount(opponent, pool, poolTotal, need);
double prob = hypergeomAtLeastOne(poolTotal, succ, sampleH);
return (int)(prob * 100.0);
}

// 估算对手手里至少有 k 张某种牌的概率(0~100)，用于【决斗】判断对手杀数是否超过自己
int Game::estimateResponseAtLeast(Player* self, Player* opponent, CardType need, int k) {
if (k <= 0) return 100;
int knownTotal = 0;
int knownHit = knownOppCount(self, need, knownTotal, opponent);
if (knownHit >= k) return 100;
int pool[CARD_TYPE_COUNT];
int poolTotal = 0, sampleH = 0;
if (!prepareEstimatePool(self, opponent, pool, poolTotal, sampleH)) return 0;
if (knownTotal > 0) subtractKnownHand(self, pool, poolTotal, sampleH, knownTotal, opponent);
if (sampleH <= 0 || poolTotal <= 0) return 0;
int succ = effectiveResponseCount(opponent, pool, poolTotal, need);
double prob = hypergeomAtLeastK(poolTotal, succ, sampleH, k - knownHit);
return (int)(prob * 100.0);
}

// 纯公开信息估算目标持有红色牌（手牌或装备区）的概率（0~100），用于应对华佗【急救】且零手牌透视：
// 1) 目标装备区有红牌或 observer 明牌记忆中确知目标持有红牌 → 100；
// 2) 否则从未知牌池（扣除已公开牌与明牌记忆）按红桃+方块张数与目标未知手牌数做超几何估算。
int Game::estimateRedCardProb(Player* observer, Player* target) {
    if (target == NULL || target->isDead) return 0;
    if (observer == target) return hasRedHandCard(target) ? 100 : 0;
    PublicGameView view(this, observer);
    int tSeat = view.seatOfPlayer(target);
    PublicPlayerView tv = view.playerBySeat(tSeat);
    if ((tv.weapon && tv.weapon->red)
        || (tv.armor && tv.armor->red)
        || (tv.offMount && tv.offMount->red)
        || (tv.defMount && tv.defMount->red)) {
        return 100;
    }
    int knownTargetTotal = 0;
    int suitPool[4] = { 0, 0, 0, 0 };
    int poolTotal = 0;
    if (observer != NULL) {
        view.buildUnknownSuitPool(suitPool, poolTotal);
        const std::vector<Card>& kh = view.knownOppHand();
        for (size_t i = 0; i < kh.size(); ++i) {
            const Card& kc = kh[i];
            int ownerSeat = view.knownOppOwnerSeat(i);
            if (tSeat >= 0 && ownerSeat == tSeat) {
                ++knownTargetTotal;
                if (kc.red) return 100;
            }
            if (kc.suit >= 0 && kc.suit < 4 && suitPool[kc.suit] > 0) {
                suitPool[kc.suit]--;
                if (poolTotal > 0) poolTotal--;
            }
        }
    } else {
        for (int i = 0; i < DECK_SIZE; ++i) suitPool[DECK[i].suit]++;
        if (deckWithMounts) {
            for (int i = 0; i < MOUNT_DECK_SIZE; ++i) suitPool[MOUNT_DECK[i].suit]++;
        }
        for (int s = 0; s < 4; ++s) poolTotal += suitPool[s];
    }
    int handH = tv.handCount;
    int unknownH = handH - knownTargetTotal;
    if (unknownH <= 0 || poolTotal <= 0) return 0;
    int redInPool = suitPool[SUIT_HEART] + suitPool[SUIT_DIAMOND];
    if (redInPool <= 0) return 0;
    int sample = min(unknownH, poolTotal);
    double prob = hypergeomAtLeastOne(poolTotal, redInPool, sample);
    int pct = (int)(prob * 100.0 + 0.5);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
}

// ==================== 身份局精确贝叶斯 3 维身份信念（v1.3.0） ====================
// 严格基于公开信息（主公、已阵亡揭示身份、观察者自身身份、公开 lordStance）与剩余槽位精确枚举：
// · 5 人局非主公槽位 (1忠, 2反, 1内)；8 人局非主公槽位 (2忠, 4反, 1内)；其余人数同 assignIdentities；
// · 扣减已知身份（阵亡揭示 + 观察者自身）得到剩余未知槽位 (remLoyal, remRebel, remRenegade)；
// · 对每个存活未知角色按 s = clamp(lordStance / 20.0, -4, 4) 计算正似然权重：
//     wLoyal = exp(s), wRebel = exp(-s), wRenegade = exp(-0.35 * |s|) * 0.85；
// · 递归精确枚举全部剩余合法角色分配并归一化得到边际后验概率，零近似、微秒级、100% 确定性。
std::vector<RoleBelief> Game::computeRoleBeliefsUncached(const Player* observer) const {
    int n = (int)seatOrder.size();
    std::vector<RoleBelief> res((size_t)n, RoleBelief{ 0.0, 0.0, 0.0 });
    if (n <= 0) return res;
    int remLoyal = 1, remRebel = 1, remRenegade = 0;
    if (n == 2) { remLoyal = 0; remRebel = 1; remRenegade = 0; }
    else if (n == 3) { remLoyal = 1; remRebel = 1; remRenegade = 0; }
    else if (n == 4) { remLoyal = 1; remRebel = 1; remRenegade = 1; }
    else if (n == 5) { remLoyal = 1; remRebel = 2; remRenegade = 1; }
    else if (n == 8) { remLoyal = 2; remRebel = 4; remRenegade = 1; }
    else {
        remRenegade = (n >= 4) ? 1 : 0;
        remLoyal = 1;
        remRebel = n - 1 - remLoyal - remRenegade;
        if (remRebel < 1) { remRebel = 1; remLoyal = n - 2 - remRenegade; if (remLoyal < 0) remLoyal = 0; }
    }
    std::vector<int> unknownSeats;
    for (int i = 0; i < n; ++i) {
        const Player* p = seatOrder[i];
        if (p == NULL) continue;
        bool isLordSeat = (p->isLord || p == lordPlayer || p->identity == ID_LORD);
        if (isLordSeat) {
            res[i] = RoleBelief{ 1.0, 0.0, 0.0 };
            continue;
        }
        // 已阵亡角色（身份已公开揭示）或观察者自身（已知自己身份）直接固定并扣减槽位
        if (p->isDead || p == observer) {
            if (p->identity == ID_LOYALIST) { res[i] = RoleBelief{ 1.0, 0.0, 0.0 }; --remLoyal; }
            else if (p->identity == ID_REBEL) { res[i] = RoleBelief{ 0.0, 1.0, 0.0 }; --remRebel; }
            else if (p->identity == ID_RENEGADE) { res[i] = RoleBelief{ 0.0, 0.0, 1.0 }; --remRenegade; }
            continue;
        }
        unknownSeats.push_back(i);
    }
    int U = (int)unknownSeats.size();
    if (U == 0) return res;
    std::vector<double> wL((size_t)U), wR((size_t)U), wN((size_t)U);
    for (int k = 0; k < U; ++k) {
        const Player* p = seatOrder[unknownSeats[k]];
        double s = (double)p->lordStance / 20.0;
        if (s > 4.0) s = 4.0;
        if (s < -4.0) s = -4.0;
        wL[k] = std::exp(s);
        wR[k] = std::exp(-s);
        wN[k] = std::exp(-0.35 * std::fabs(s)) * 0.85;
    }
    if (remLoyal >= 0 && remRebel >= 0 && remRenegade >= 0 && remLoyal + remRebel + remRenegade == U) {
        std::vector<double> sumL((size_t)U, 0.0), sumR((size_t)U, 0.0), sumN((size_t)U, 0.0);
        std::vector<int> assign((size_t)U, 0);
        double totalW = 0.0;
        std::function<void(int, int, int, int, double)> dfs =
            [&](int pos, int rL, int rR, int rN, double prod) {
                if (pos == U) {
                    totalW += prod;
                    for (int k = 0; k < U; ++k) {
                        if (assign[k] == 0) sumL[k] += prod;
                        else if (assign[k] == 1) sumR[k] += prod;
                        else sumN[k] += prod;
                    }
                    return;
                }
                if (rL > 0) { assign[pos] = 0; dfs(pos + 1, rL - 1, rR, rN, prod * wL[pos]); }
                if (rR > 0) { assign[pos] = 1; dfs(pos + 1, rL, rR - 1, rN, prod * wR[pos]); }
                if (rN > 0) { assign[pos] = 2; dfs(pos + 1, rL, rR, rN - 1, prod * wN[pos]); }
            };
        dfs(0, remLoyal, remRebel, remRenegade, 1.0);
        if (totalW > 0.0) {
            for (int k = 0; k < U; ++k) {
                res[unknownSeats[k]] = RoleBelief{ sumL[k] / totalW, sumR[k] / totalW, sumN[k] / totalW };
            }
            return res;
        }
    }
    // 兜底（仅用于非标准测试构造）：独立归一化似然，仅允许剩余槽位 > 0 的身份
    bool allowL = (remLoyal > 0), allowR = (remRebel > 0), allowN = (remRenegade > 0);
    if (!allowL && !allowR && !allowN) { allowL = allowR = allowN = true; }
    for (int k = 0; k < U; ++k) {
        double a = allowL ? wL[k] : 0.0;
        double b = allowR ? wR[k] : 0.0;
        double c = allowN ? wN[k] : 0.0;
        double tot = a + b + c;
        if (tot > 0.0) res[unknownSeats[k]] = RoleBelief{ a / tot, b / tot, c / tot };
    }
    return res;
}

// 公开状态指纹：beliefEpoch（覆盖 recordPublicAction/handleDeath/assignIdentities/setLord/loadSnapshot 等）
// 叠加 lordStance/身份/阵亡/主公指针/观察者等轻量快照，防止测试或外部直接改写公开字段后命中过期缓存。
static std::uint64_t roleBeliefStateSig(const Game* g, const Player* observer) {
    std::uint64_t h = g->beliefEpoch * 1099511628211ULL + 1469598103934665603ULL;
    auto mix = [&](std::uint64_t v) {
        h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    };
    mix((std::uint64_t)g->seatOrder.size());
    mix((std::uint64_t)(std::uintptr_t)observer);
    mix((std::uint64_t)(std::uintptr_t)g->lordPlayer);
    for (size_t i = 0; i < g->seatOrder.size(); ++i) {
        const Player* p = g->seatOrder[i];
        if (p == NULL) { mix(0); continue; }
        mix((std::uint64_t)(std::uintptr_t)p);
        mix((std::uint64_t)(p->lordStance + 256));
        mix((std::uint64_t)p->identity);
        mix(p->isDead ? 1ULL : 0ULL);
        mix(p->isLord ? 2ULL : 0ULL);
    }
    return h;
}

const std::vector<RoleBelief>& Game::cachedRoleBeliefs(const Player* observer) const {
    static const std::vector<RoleBelief> kEmpty;
    if (seatOrder.empty()) return kEmpty;
    int seat = -1;
    for (size_t i = 0; i < seatOrder.size(); ++i) {
        if (seatOrder[i] == observer) { seat = (int)i; break; }
    }
    RoleBeliefCacheSlot* slot = NULL;
    if (seat >= 0 && seat < RoleBeliefCost::MAX_SLOTS) slot = &roleBeliefCache[seat];
    else slot = &roleBeliefExternal;
    std::uint64_t sig = roleBeliefStateSig(this, observer);
    if (slot->stamp == sig && slot->observer == observer && slot->beliefs.size() == seatOrder.size()) {
        return slot->beliefs;
    }
    slot->beliefs = computeRoleBeliefsUncached(observer);
    slot->stamp = sig;
    slot->observer = observer;
    return slot->beliefs;
}

std::vector<RoleBelief> Game::computeRoleBeliefs(const Player* observer) const {
    return cachedRoleBeliefs(observer);
}

// ==================== AI 拆 / 牵 / 寒冰剑：官方规则 + 记牌器 ====================
// 用全局记牌器估算"随机拆/牵对手一张手牌"的期望价值（对手手牌对 AI 不可见）
int Game::aiHandExpectedValue(Player* target, bool toThief, Player* thief, int &poolTotal) {
int pool[CARD_TYPE_COUNT];
poolTotal = 0;
buildUnknownPoolAll(thief, seatOrder, discardPile, cardNum, pool, poolTotal);
// 【明牌记牌】确知在目标手里的牌按实际牌型直接计值，并从“未知手牌”抽样池中扣除以免重复计算
double knownSum = 0.0;
int knownCnt = 0;
if (thief != NULL) {
for (size_t i = 0; i < thief->knownOppHand.size(); ++i) {
Player* owner = (i < thief->knownOppOwner.size()) ? thief->knownOppOwner[i] : NULL;
if (owner != target) continue;
const Card& kc = thief->knownOppHand[i];
++knownCnt;
knownSum += (double)handDisruptValue(thief, target, kc.type, toThief);
int kt = (int)kc.type;
if (kt >= 0 && kt < CARD_TYPE_COUNT && pool[kt] > 0) { pool[kt]--; if (poolTotal > 0) poolTotal--; }
}
}
if (poolTotal <= 0) {
if (knownCnt > 0) return (int)(knownSum / knownCnt + 0.5);
return 55;
}
double ev = 0.0;
for (int i = 0; i < CARD_TYPE_COUNT; ++i) {
if (pool[i] <= 0) continue;
ev += (double)pool[i] / (double)poolTotal * (double)handDisruptValue(thief, target, (CardType)i, toThief);
}
if (knownCnt > 0) {
int handSize = (int)target->handCards.size();
if (handSize <= 0) handSize = knownCnt;
int unknown = handSize - knownCnt;
if (unknown < 0) unknown = 0;
double blended = (knownSum + ev * (double)unknown) / (double)handSize;
return (int)(blended + 0.5);
}
return (int)(ev + 0.5);
}

// 收集目标各区域（手牌/武器/防具）的拆/牵价值；序号 -1 表示"随机一张手牌"
void Game::aiCollectZoneScores(Player* target, bool toThief, Player* thief,
vector<pair<int, int> > &zs, vector<string> &labels, int &poolTotal, bool allowJudge) {
zs.clear();
labels.clear();
poolTotal = 0;
int handSize = (int)target->handCards.size();
if (handSize > 0) {
int ev = aiHandExpectedValue(target, toThief, thief, poolTotal);
zs.push_back(make_pair(ev, -1));
labels.push_back("手牌（随机一张）");
}
int eqIdx = handSize;
if (target->hasWeapon()) {
zs.push_back(make_pair(disruptScoreForAI(thief, target, (CardType)target->weaponType(), toThief), eqIdx));
labels.push_back("武器" + cardLabel(*target->weapon));
++eqIdx;
}
if (target->hasArmor()) {
zs.push_back(make_pair(disruptScoreForAI(thief, target, (CardType)target->armorType(), toThief), eqIdx));
labels.push_back("防具" + cardLabel(*target->armor));
++eqIdx;
}
if (target->hasOffMount()) {
zs.push_back(make_pair(disruptScoreForAI(thief, target, (CardType)target->offMountType(), toThief), eqIdx));
labels.push_back("进攻马" + cardLabel(*target->offMount));
++eqIdx;
}
if (target->hasDefMount()) {
zs.push_back(make_pair(disruptScoreForAI(thief, target, (CardType)target->defMountType(), toThief), eqIdx));
labels.push_back("防御马" + cardLabel(*target->defMount));
++eqIdx;
}
// 【规则修复】判定区也是“区域”：拆/牵可选判定区，但寒冰剑只能弃手牌/装备（allowJudge=false）
size_t judgeStart = zs.size();
if (allowJudge) {
for (size_t j = 0; j < target->judgeArea.size(); ++j) {
zs.push_back(make_pair(toThief ? 14 : 8, eqIdx + (int)j));
labels.push_back("判定区" + cardLabel(target->judgeArea[j]));
}
}
// 【2v2 AI 加强】目标是我方队友（用来帮队友拆掉判定区的乐/兵/闪电）：
// 只考虑判定区并给最高优先级（乐 260 / 兵 230 / 闪电 180），手牌与装备区给负分避免误拆队友的牌
bool allyTarget = (thief != NULL && thief != target && aiIsAlly(thief, target));
if (allyTarget) {
for (size_t i = 0; i < zs.size(); ++i) {
if (i < judgeStart) { zs[i].first = -100; continue; }
size_t j = i - judgeStart;
CardType jt = target->judgeArea[j].type;
int sc = 40;
if (jt == CARD_LEBUSISHU) sc = 260;
else if (jt == CARD_BINGLIANGCUNDUAN) sc = 230;
else if (jt == CARD_SHANDIAN) sc = 180;
zs[i].first = sc;
}
}
}

// AI 选择要拆/牵的区域（官方规则：使用者选区域，手牌随机一张）；返回 takeCardByIndex 的序号
int Game::aiPickTargetZone(Player* target, bool toThief, Player* thief, bool allowJudge) {
if (allowJudge ? (target->totalCards() == 0) : (ownCardCount(target) == 0)) return -1;
vector<pair<int, int> > zs;
vector<string> labels;
int poolTotal = 0;
aiCollectZoneScores(target, toThief, thief, zs, labels, poolTotal, allowJudge);
if (zs.empty()) return -1;
int handSize = (int)target->handCards.size();
bool allyTarget = (thief != NULL && thief != target && aiIsAlly(thief, target));
if (handSize > 0) {
cout << "AI 记牌(" << (toThief ? "牵" : "拆") << ")：对手手牌 " << handSize
<< " 张，未知牌池 " << poolTotal << " 张，估算随机一张手牌价值 " << zs[0].first << "。";
}
int best = 0;
for (size_t i = 1; i < zs.size(); ++i) {
if (zs[i].first > zs[best].first) best = (int)i;
}
cout << "  最终选择" << (toThief ? "牵" : "拆") << (allyTarget ? "友方的" : "对方的") << labels[best]
<< "（价值 " << zs[best].first << "）。" << endl;
if (zs[best].second < 0) return rng.below(handSize);
return zs[best].second;
}

// AI 是否发动【寒冰剑】：伤害收益 vs 用记牌器估算的"弃对手两张牌"收益（官方 FAQ：仅计手牌/装备区）
bool Game::aiShouldUseHanbing(Player* current, Player* opponent, int realDmg) {
vector<pair<int, int> > zs;
vector<string> labels;
int poolTotal = 0;
aiCollectZoneScores(opponent, false, current, zs, labels, poolTotal, false);
sort(zs.rbegin(), zs.rend());
int first = zs.empty() ? 0 : zs[0].first;
int second = (zs.size() > 1) ? zs[1].first : 0;
int disrupt = first + second;
int pTao = estimateResponse(current, opponent, CARD_TAO);
int dmgScore = realDmg * 45;
if (opponent->hp - realDmg <= 0) dmgScore += 100; // 能斩杀，伤害更值
else dmgScore -= pTao / 2;                        // 对手可能有【桃】救回，伤害收益打折
cout << "AI 记牌(寒冰剑)：造成 " << realDmg << " 点伤害收益 " << dmgScore
<< "（对手手里有【桃】概率 " << pTao << "%）；弃对手两张牌期望收益 " << disrupt
<< "（" << first << " + " << second << "）。" << endl;
return disrupt > dmgScore;
}

// ==================== 【酒】与斩杀线决策（v1.2.13 / v1.3.0 评估与执行解耦） ====================
// 仅评估是否值得对 opponent 发动【酒杀】（无任何输出或状态副作用，供 EV 动作评分器使用）
bool Game::aiCanJiuSha(Player* current, Player* opponent, int pShan, int glRisk, int* outBonus) {
    if (outBonus != NULL) *outBonus = 0;
    if (current == NULL || opponent == NULL || current->isDead || opponent->isDead) return false;
    if (kongchengBlocks(opponent)) return false;
    if (current->hasUsedJiu || current->findCard(CARD_JIU) == -1) return false;
    if (current->weaponType() != CARD_ZHUGE_LIANNU && current->shaUsedCount >= shaLimitFor(current)) return false;
    if (!inShaRange(current, opponent)) return false;
    auto hasConvertForJiu = [&]() -> bool {
        if (current->general == NULL || current->general->convertTag().empty()) return false;
        if (aiPickConvertShaIndex(current, opponent) != -1) return true;
        if (!current->general->canConvertFromEquip()) return false;
        int hs2 = (int)current->handCards.size();
        int totalOwn = ownCardCount(current);
        for (int r = hs2; r < totalOwn; ++r) {
            Card c;
            if (!ownCardAt(current, r, c)) continue;
            if (c.type == CARD_SHA || !current->general->canActAsSha(c)) continue;
            Card v(CARD_SHA, c.suit, c.point, ELEM_NONE);
            bool usingW = (current->hasWeapon() && r == hs2);
            if (usingW && current->weaponType() == CARD_ZHUQUE && opponent->armorType() == CARD_TENGJIA) continue;
            if (!shaCardEffective(current, opponent, v)) continue;
            if (distanceBetween(current, opponent) > attackRangeIfUseOwnCard(current, r)) continue;
            return true;
        }
        return false;
    };
    int realShaIdx = findEffectiveShaIndex(current, opponent);
    bool hasRealSha = (realShaIdx != -1);
    bool zhangbaJiuOk = false;
    if (!hasRealSha && current->weaponType() == CARD_ZHANGBA_MAO
        && (int)current->handCards.size() >= 3 && opponent->armorType() != CARD_TENGJIA) {
        if (opponent->armorType() != CARD_RENWANG_DUN) {
            zhangbaJiuOk = true;
        } else {
            int jiuIdx = current->findCard(CARD_JIU);
            for (size_t k = 0; k < current->handCards.size(); ++k) {
                if ((int)k == jiuIdx) continue;
                if (current->handCards[k].red) { zhangbaJiuOk = true; break; }
            }
        }
    }
    if (!hasRealSha && !zhangbaJiuOk && !hasConvertForJiu()) return false;
    bool ignoresArmor = (current->weaponType() == CARD_QINGGANG);
    if (opponent->armorType() == CARD_BAIYIN_SHI && !ignoresArmor) return false;
    bool elemSha = false;
    if (hasRealSha && realShaIdx >= 0 && realShaIdx < (int)current->handCards.size()) {
        const Card& sc = current->handCards[realShaIdx];
        if (sc.attr != ELEM_NONE) elemSha = true;
        if (sc.attr == ELEM_NONE && current->weaponType() == CARD_ZHUQUE && opponent->armorType() == CARD_TENGJIA) elemSha = true;
    }
    bool chainedOtherFoe = false;
    if (elemSha && opponent->chained) {
        for (size_t k = 0; k < seatOrder.size(); ++k) {
            Player* q = seatOrder[k];
            if (q == NULL || q->isDead || q == current || q == opponent) continue;
            if (q->chained && aiIsFoe(current, q) && q->armorType() != CARD_BAIYIN_SHI) { chainedOtherFoe = true; break; }
        }
    }
    int jiuThreshold = (opponent->armorType() == CARD_BAGUA_ZHEN) ? 60 : 40;
    int knownTotal = 0;
    int knownShan = knownOppCount(current, CARD_SHAN, knownTotal, opponent);
    bool liegongSure = (current->general != NULL && current->general->name() == "黄忠"
        && ((int)opponent->handCards.size() >= current->hp || (int)opponent->handCards.size() <= attackRange(current)));
    bool hasShanBreak = (current->weaponType() == CARD_GUANSHI_FU && totalDiscardable(current) >= 3)
        || liegongSure
        || (current->general != NULL && (current->general->isWushuang() || current->general->name() == "马超"));
    if (knownShan > 0 && !hasShanBreak) jiuThreshold = max(5, jiuThreshold - 25);
    int luoyiBonus = (current->general != NULL && current->general->isLuoyi() && current->luoyiActive) ? 1 : 0;
    int jiuDmg = 2 + luoyiBonus;
    int bonus = 0;
    if (opponent->hp <= jiuDmg) { jiuThreshold += 35; bonus += 4; }
    if (opponent->handCards.empty()) { jiuThreshold += 25; bonus += 2; }
    if (hasRealSha && current->weaponType() == CARD_FANGTIAN && (int)current->handCards.size() == 2) {
        std::vector<Player*> cands = legalTargets(current, CARD_SHA);
        int foeTargets = 0;
        for (size_t k = 0; k < cands.size(); ++k) {
            if (cands[k] != NULL && !cands[k]->isDead && (!isMultiPlayerMode() || aiIsFoe(current, cands[k]))) ++foeTargets;
        }
        if (foeTargets >= 2) { jiuThreshold += 30; bonus += 3; }
    }
    if (elemSha && opponent->chained && chainedOtherFoe) { jiuThreshold += 25; bonus += 3; }
    if (current->weaponType() == CARD_GUANSHI_FU && totalDiscardable(current) >= 3) jiuThreshold += 25;
    if (liegongSure) jiuThreshold = 100;
    if (pShan > jiuThreshold || glRisk >= 55) return false;
    if (outBonus != NULL) *outBonus = bonus;
    return true;
}

// ==================== 【酒】与斩杀线决策（v1.2.13） ====================
// AI【酒杀】决策与连招执行：
// 1) 先确认有能真正生效的【杀】：实杀（按距离/仁王盾/藤甲/青釭/朱雀过滤）、丈八蛇矛两牌当杀、或【武圣】/【龙胆】转化杀；
// 2) 避开【白银狮子】锁伤（目标装备白银狮子且无青釭剑时酒增伤会被锁成 1；属性杀经铁索传导给其他横置敌对目标除外）；
// 3) 结合明牌【闪】：确知目标有【闪】且无贯石斧/无双/烈弓/铁骑破闪时降低盲喝；目标残血（酒杀可斩杀）/空手、
//    方天画戟多目标酒杀、铁索属性酒杀传导则更果断。
// 返回 true 表示已喝【酒】并完成出杀（调用方应 continue），false 表示未发动。
bool Game::aiTryJiuSha(Player* current, Player* opponent, int pShan, int glRisk) {
if (current == NULL || opponent == NULL || current->isDead || opponent->isDead) return false;
if (kongchengBlocks(opponent)) return false;
if (current->hasUsedJiu || current->findCard(CARD_JIU) == -1) return false;
if (current->weaponType() != CARD_ZHUGE_LIANNU && current->shaUsedCount >= shaLimitFor(current)) return false;
if (!inShaRange(current, opponent)) return false;
auto pickConvertForJiu = [&]() -> int {
if (current->general == NULL || current->general->convertTag().empty()) return -1;
int ci = aiPickConvertShaIndex(current, opponent);
if (ci != -1) return ci;
if (!current->general->canConvertFromEquip()) return -1;
int hs2 = (int)current->handCards.size();
int totalOwn = ownCardCount(current);
for (int r = hs2; r < totalOwn; ++r) {
Card c;
if (!ownCardAt(current, r, c)) continue;
if (c.type == CARD_SHA || !current->general->canActAsSha(c)) continue;
Card v(CARD_SHA, c.suit, c.point, ELEM_NONE);
bool usingW = (current->hasWeapon() && r == hs2);
if (usingW && current->weaponType() == CARD_ZHUQUE && opponent->armorType() == CARD_TENGJIA) continue;
if (!shaCardEffective(current, opponent, v)) continue;
if (distanceBetween(current, opponent) > attackRangeIfUseOwnCard(current, r)) continue;
return r;
}
return -1;
};
int realShaIdx = findEffectiveShaIndex(current, opponent);
bool hasRealSha = (realShaIdx != -1);
bool zhangbaJiuOk = false;
if (!hasRealSha && current->weaponType() == CARD_ZHANGBA_MAO
&& (int)current->handCards.size() >= 3 && opponent->armorType() != CARD_TENGJIA) {
if (opponent->armorType() != CARD_RENWANG_DUN) {
zhangbaJiuOk = true;
} else {
// 仁王盾：除待喝的那张【酒】外，其余手牌至少需一张红色牌才能合成红杀/无色杀
int jiuIdx = current->findCard(CARD_JIU);
for (size_t k = 0; k < current->handCards.size(); ++k) {
if ((int)k == jiuIdx) continue;
if (current->handCards[k].red) { zhangbaJiuOk = true; break; }
}
}
}
int convIdx = (!hasRealSha && !zhangbaJiuOk) ? pickConvertForJiu() : -1;
bool hasAttackForJiu = hasRealSha || zhangbaJiuOk || (convIdx != -1);
if (!hasAttackForJiu) {
cout << "AI 决策(酒)：没有能命中 " << opponent->name << " 的有效【杀】（距离/防具/转化均不满足），保留【酒】，不空喝。" << endl;
return false;
}
// 本次酒杀的属性（转化杀与丈八为普通杀）
bool elemSha = false;
if (hasRealSha && realShaIdx >= 0 && realShaIdx < (int)current->handCards.size()) {
const Card& sc = current->handCards[realShaIdx];
if (sc.attr != ELEM_NONE) elemSha = true;
if (sc.attr == ELEM_NONE && current->weaponType() == CARD_ZHUQUE && opponent->armorType() == CARD_TENGJIA) elemSha = true;
}
bool chainedOtherFoe = false;
if (elemSha && opponent->chained) {
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* q = seatOrder[k];
if (q == NULL || q->isDead || q == current || q == opponent) continue;
if (q->chained && aiIsFoe(current, q) && q->armorType() != CARD_BAIYIN_SHI) { chainedOtherFoe = true; break; }
}
}
// 【白银狮子】锁伤：目标装备白银狮子且我方无青釭剑 → 伤害（含后续铁索传导基值）会被锁成 1，不浪费【酒】
bool ignoresArmor = (current->weaponType() == CARD_QINGGANG);
bool targetBaiyin = (opponent->armorType() == CARD_BAIYIN_SHI && !ignoresArmor);
if (targetBaiyin) {
cout << "AI 决策(酒)：" << opponent->name << " 装备【白银狮子】且我方无【青釭剑】，酒增伤会被锁定为 1，保留【酒】。" << endl;
return false;
}
int jiuThreshold = (opponent->armorType() == CARD_BAGUA_ZHEN) ? 60 : 40;
// 【明牌记牌】目标确知有【闪】且我方无破闪手段（贯石斧/无双/烈弓/铁骑）→ 降低盲目喝酒
int knownTotal = 0;
int knownShan = knownOppCount(current, CARD_SHAN, knownTotal, opponent);
bool liegongSure = (current->general != NULL && current->general->name() == "黄忠"
&& ((int)opponent->handCards.size() >= current->hp || (int)opponent->handCards.size() <= attackRange(current)));
bool hasShanBreak = (current->weaponType() == CARD_GUANSHI_FU && totalDiscardable(current) >= 3)
|| liegongSure
|| (current->general != NULL && (current->general->isWushuang() || current->general->name() == "马超"));
if (knownShan > 0 && !hasShanBreak) {
jiuThreshold = max(5, jiuThreshold - 25);
cout << "AI 明牌(酒)：已知目标手中有【闪】且我方无破闪手段，降低酒杀意愿（阈值 " << jiuThreshold << "%）。" << endl;
}
// 斩杀/压血：目标残血（酒杀可斩杀或压至濒死）或空手 → 果断喝酒
int luoyiBonus = (current->general != NULL && current->general->isLuoyi() && current->luoyiActive) ? 1 : 0;
int jiuDmg = 2 + luoyiBonus;
if (opponent->hp <= jiuDmg) jiuThreshold += 35;
if (opponent->handCards.empty()) jiuThreshold += 25;
// 【方天画戟】多目标酒杀：喝【酒】后最后一张手牌【杀】可额外指定至多 2 名目标
if (hasRealSha && current->weaponType() == CARD_FANGTIAN && (int)current->handCards.size() == 2) {
std::vector<Player*> cands = legalTargets(current, CARD_SHA);
int foeTargets = 0;
for (size_t k = 0; k < cands.size(); ++k) {
if (cands[k] != NULL && !cands[k]->isDead && (!isMultiPlayerMode() || aiIsFoe(current, cands[k]))) ++foeTargets;
}
if (foeTargets >= 2) {
jiuThreshold += 30;
cout << "AI 决策(酒)：" << current->name << " 手牌仅剩【酒】+【杀】，【方天画戟】可额外指定多目标，酒杀收益高。" << endl;
}
}
// 【铁索连环】属性酒杀传导：属性杀 + 其他非白银狮子横置目标 → 果断喝酒
if (elemSha && opponent->chained && chainedOtherFoe) {
jiuThreshold += 25;
cout << "AI 决策(酒)：属性【杀】可经【铁索连环】传导给其他横置目标，酒杀收益高。" << endl;
}
// 【贯石斧】可弃牌强制命中 / 【烈弓】必中，酒杀更稳
if (current->weaponType() == CARD_GUANSHI_FU && totalDiscardable(current) >= 3) jiuThreshold += 25;
if (liegongSure) jiuThreshold = 100;
if (pShan > jiuThreshold || glRisk >= 55) return false;
cout << "AI 记牌：对手总过牌 " << (opponent->totalDrawn + opponent->gainedCount)
<< " 张，累计离手/使用 " << opponent->totalUsed << " 张，当前手牌 "
<< opponent->handCards.size() << " 张，估算其有闪概率 " << pShan
<< "%（阈值 " << jiuThreshold << "%），酒杀！" << endl;
useJiu(current);
if (current->isDead || opponent->isDead) return true;
if (!current->isJiuActive) return true; // 理论上不会发生（已校验手里有酒且未使用）
// 喝酒后立刻出杀，保证【酒】的增伤用在本次【杀】上（实杀 / 丈八 / 转化杀）
if (hasRealSha) {
useSha(current, opponent);
} else if (zhangbaJiuOk) {
useZhangba(current, opponent);
} else {
int r2 = pickConvertForJiu(); // 酒已离手，重新取转化牌下标
if (r2 != -1) {
Card cc;
ownCardAt(current, r2, cc);
cout << "AI 决策(" << current->general->convertTag() << ")：将" << cardLabel(cc)
<< (r2 >= (int)current->handCards.size() ? "（装备区）" : "") << " 当【杀】使用。" << endl;
useShaWithCard(current, opponent, r2, current->general->convertTag());
}
}
return true;
}

// 【2v2 AI 加强】拆/顺目标：优先帮队友拆掉判定区的【乐不思蜀】/【兵粮寸断】/【闪电】；否则按常规选敌方目标
Player* Game::aiPickDisruptTarget(Player* current, bool toThief) {
(void)toThief;
if (current == NULL) return NULL;
if (isMultiPlayerMode()) {
Player* bestAlly = NULL;
int bestScore = 0;
vector<Player*> mates = alliesOf(current);
for (size_t i = 0; i < mates.size(); ++i) {
Player* al = mates[i];
for (size_t j = 0; j < al->judgeArea.size(); ++j) {
CardType jt = al->judgeArea[j].type;
int sc = 0;
if (jt == CARD_LEBUSISHU) sc = 100;
else if (jt == CARD_BINGLIANGCUNDUAN) sc = 85;
else if (jt == CARD_SHANDIAN) sc = 70;
if (sc > bestScore) { bestScore = sc; bestAlly = al; }
}
}
if (bestAlly != NULL) return bestAlly;
}
return aiPickTarget(current, CARD_GUOHECHAIQIAO);
}

// 【明牌记牌】火攻必中判定：若 AI 确知目标手里有某花色 s 的牌，且自己手里有同花色可弃牌
// （排除【火攻】本身与保留价值 >= 60 的保命牌），对目标使用【火攻】可 100% 命中；返回花色 0..3，否则 -1。
int Game::aiHuogongKnownSuit(Player* self, Player* target) {
if (self == NULL || target == NULL) return -1;
PublicGameView view(this, self);
int targetSeat = view.seatOfPlayer(target);
if (targetSeat < 0) return -1;
bool haveDiscardSuit[4] = { false, false, false, false };
const std::vector<Card>& selfHand = view.selfHand();
for (size_t i = 0; i < selfHand.size(); ++i) {
const Card& c = selfHand[i];
if (c.type == CARD_HUOGONG) continue;
if (c.suit < 0 || c.suit > 3) continue;
if (cardKeepValue(self, c.type) < 60) haveDiscardSuit[c.suit] = true;
}
bool any = false;
for (int s = 0; s < 4; ++s) if (haveDiscardSuit[s]) any = true;
if (!any) return -1;
const std::vector<Card>& kh = view.knownOppHand();
for (size_t i = 0; i < kh.size(); ++i) {
if (view.knownOppOwnerSeat(i) != targetSeat) continue;
int su = kh[i].suit;
if (su >= 0 && su < 4 && haveDiscardSuit[su]) return su;
}
return -1;
}

// ==================== AI 火攻相关记牌估算 ====================
// 估算 AI 使用【火攻】的命中率(0~100)：
// 目标会挑我缺的花色展示，因此命中率 = 对手手牌中至少有一张牌的花色，是我手里"弃得起"的花色
int Game::estimateHuogong(Player* self, Player* opponent, int &matchedPool, int &poolTotal) {
int suitPool[4];
buildUnknownPoolBySuitAll(self, seatOrder, discardPile, deckWithMounts, suitPool, poolTotal);
matchedPool = 0;
int H = (int)opponent->handCards.size();
if (H <= 0) return 0;
// 【明牌记牌】确知目标手里有我可弃同花色明牌 → 火攻 100% 必中
if (aiHuogongKnownSuit(self, opponent) != -1) {
for (int su = 0; su < 4; ++su) matchedPool += suitPool[su];
return 100;
}
if (poolTotal <= 0) return 0;
bool haveSuit[4] = {false, false, false, false};
for (size_t i = 0; i < self->handCards.size(); ++i) {
const Card& c = self->handCards[i];
if (c.type == CARD_HUOGONG) continue;
if (c.suit < 0 || c.suit > 3) continue;
if (cardKeepValue(self, c.type) < 60) haveSuit[c.suit] = true;
}
for (int su = 0; su < 4; ++su) if (haveSuit[su]) matchedPool += suitPool[su];
if (matchedPool <= 0) return 0;
int sample = min(H, poolTotal);
return (int)(hypergeomAtLeastOne(poolTotal, matchedPool, sample) * 100.0);
}

// AI 作为【火攻】目标时选择展示哪张手牌：挑"攻击者最不可能凑出同花色"的那张
int Game::aiPickRevealIndex(Player* target, Player* attacker) {
(void)attacker;
if (target == NULL || target->handCards.empty()) return -1; // 无手牌可选
int suitPool[4];
int poolTotal = 0;
buildUnknownPoolBySuitAll(target, seatOrder, discardPile, deckWithMounts, suitPool, poolTotal);
int best = 0, bestCnt = 100000;
for (size_t i = 0; i < target->handCards.size(); ++i) {
int su = target->handCards[i].suit;
int cnt = (su >= 0 && su < 4) ? suitPool[su] : 0;
if (cnt < bestCnt) { bestCnt = cnt; best = (int)i; }
}
return best;
}

// AI 取牌：优先拆/牵对方关键装备，并避开帮残血对手触发【白银狮子】回血
bool Game::aiTakeOneCardFrom(Player* target, bool toThief, Player* thief) {
int idx = aiPickTargetZone(target, toThief, thief);
if (idx == -1) return false;
return takeCardByIndex(target, idx, toThief, thief);
}


// ==================== 2v2 AI 优化：辅助评估函数 ====================
// 敌人威胁评估（越高越应该优先压制/集火）：体力、手牌、武器（尤其连弩）、防具、多刀武将、距离
int Game::enemyThreat(Player* from, Player* foe) const {
if (foe == NULL || foe->isDead) return 0;
int s = foe->hp * 8 + (int)foe->handCards.size() * 4;
if (foe->hasWeapon()) {
CardType w = (CardType)foe->weaponType();
s += 8 + weaponRank(w) * 3;
if (w == CARD_ZHUGE_LIANNU) s += 18;
if (w == CARD_QINGGANG) s += 6;
if (w == CARD_QINGLONG_DAO) s += 4;
}
if (foe->hasArmor()) s += 4 + armorRank((CardType)foe->armorType()) * 3;
if (foe->hasOffMount()) s += 3;
if (foe->hasDefMount()) s += 3;
if (foe->general != NULL && foe->general->shaLimit() > 1) s += 14; // 张飞类多刀武将
if (foe->general != NULL) s += foe->general->aiThreatMod(); // 标准版扩展武将的集火优先级修正（孙权/黄盖 ↑，甄姬/郭嘉/曹操 ↓）
if (from != NULL) {
int d = distanceBetween(foe, from);
s += (4 - d) * 3;
}
return s;
}

// 2v2：武器对“所有存活敌人”的最高评分（1v1 等价于原 weaponScoreForAI；多人模式传存活敌人数给方天画戟多目标估值）
int Game::weaponScoreVsEnemies(Player* self, CardType t) {
if (!isMultiPlayerMode()) {
Player* e = firstAliveEnemy(self);
return weaponScoreForAI(self, e != NULL ? e : p2, t, 1);
}
std::vector<Player*> foes = enemiesOf(self);
if (foes.empty()) return weaponScoreForAI(self, p2, t, 1);
int multiN = (int)foes.size();
int best = -100000;
for (size_t i = 0; i < foes.size(); ++i) {
int sc = weaponScoreForAI(self, foes[i], t, multiN);
if (sc > best) best = sc;
}
return best;
}

int Game::armorScoreVsEnemies(Player* self, CardType t) {
if (!isMultiPlayerMode()) {
Player* e = firstAliveEnemy(self);
return armorScoreForAI(self, e != NULL ? e : p2, t);
}
std::vector<Player*> foes = enemiesOf(self);
if (foes.empty()) return armorScoreForAI(self, p2, t);
int best = -100000;
for (size_t i = 0; i < foes.size(); ++i) {
int sc = armorScoreForAI(self, foes[i], t);
if (sc > best) best = sc;
}
return best;
}

int Game::mountScoreVsEnemies(Player* self, CardType t) {
if (!isMultiPlayerMode()) {
Player* e = firstAliveEnemy(self);
return mountScoreForAI(self, e, t);
}
std::vector<Player*> foes = enemiesOf(self);
if (foes.empty()) return mountScoreForAI(self, NULL, t);
int best = -100000;
bool anyOutOfRange = false;
bool anyCanHitMe = false;
for (size_t i = 0; i < foes.size(); ++i) {
int sc = mountScoreForAI(self, foes[i], t);
if (sc > best) best = sc;
if (!inShaRange(self, foes[i])) anyOutOfRange = true;
if (inShaRange(foes[i], self)) anyCanHitMe = true;
}
if (isOffMountCard(t) && anyOutOfRange) best += 8; // 进攻马：能帮自己够到原本打不到的敌人
if (isDefMountCard(t) && anyCanHitMe) best += 6;   // 防御马：敌人在攻击范围内时更值
return best;
}

// 2v2：群体锦囊【南蛮入侵】/【万箭齐发】的期望收益 = Σ 受伤概率 × 权重
// 队友受伤为负（残血队友权重更高），敌方受伤为正（残血敌人可能直接击杀）
double Game::teamAoeValue(Player* current, CardType t) {
if (!isMultiPlayerMode()) return 0.0;
CardType need = (t == CARD_NANMANRUQIN) ? CARD_SHA : CARD_SHAN;
double gain = 0.0;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == NULL || q->isDead || q == current) continue;
if (q->armorType() == CARD_TENGJIA) continue; // 藤甲：南蛮 / 万箭均无效
int pResp = estimateResponse(current, q, need); // 用记牌器估算，不偷看任何人的手牌
if (need == CARD_SHAN && q->armorType() == CARD_BAGUA_ZHEN) pResp = dodgeRateWithArmor(q, pResp);
double hurt = 1.0 - (double)pResp / 100.0;
int h = aiHostility(current, q);
if (h < 0) {
gain -= hurt * (q->hp <= 1 ? 2.4 : 1.0) * (-h / 100.0);
} else if (h == 0) {
// 身份未明：可能误伤友方，只按较低权重计收益
gain += hurt * (q->hp <= 1 ? 2.0 : 1.0) * 0.35;
} else {
gain += hurt * (q->hp <= 1 ? 2.0 : 1.0) * (h / 100.0);
}
}
return gain;
}

// 2v2：【借刀杀人】让被借刀者去打谁——优先敌方（逼敌人打自己队友），再挑残血、最缺【闪】的
Player* Game::bestJiedaoForcedTarget(Player* current, Player* victim) {
if (current == NULL || victim == NULL) return NULL;
Player* best = NULL;
double bestScore = -1e9;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == NULL || q->isDead || q == victim) continue;
if (!inShaRange(victim, q)) continue;
double s = 0.0;
int h = aiHostility(current, q);
bool isEnemy = (h > 0);
s += isEnemy ? 100.0 : -100.0;                       // 只考虑让敌人打敌人
if (isEnemy) {
s += (4 - q->hp) * 8.0;                          // 残血敌人优先
s += (100 - estimateResponse(current, q, CARD_SHAN)) * 0.25; // 越缺【闪】越值得逼杀
if (q->armorType() == CARD_BAGUA_ZHEN) s -= 10.0;
s += h * 0.1;                                    // 已表明敌意越高越优先（身份局）
}
if (s > bestScore) { bestScore = s; best = q; }
}
if (best != NULL && aiHostility(current, best) <= 0) return NULL; // 范围内没有敌人就不借刀
return best;
}

// 2v2：是否有存活敌人装备了指定武器（如【古锭刀】）
bool Game::enemyHasWeapon(Player* current, CardType w) const {
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == NULL || q->isDead || q == current) continue;
if (!isMultiPlayerMode()) { if (q != (current == p1 ? p2 : p1)) continue; }
else if (aiIsAlly(current, q)) continue;
if (q->weaponType() == w) return true;
}
return false;
}

// ==================== 【五谷丰登】多人局阵营收益评估（v1.3.0） ====================
// 1v1 自己先挑最赚（高正分）；2v2 / 身份局综合公开友方数（含自己）vs 敌方权重（结合 aiHostility）：
// 若己方明显人数劣势（netDiff <= -1.0）且非残血急需找桃、非手牌溢出，则返回 0 不白给敌方送牌。
int Game::aiWuguScore(Player* current, bool isOverflow) {
    if (current == NULL || current->isDead) return 0;
    if (!isMultiPlayerMode()) return 104;
    double allyWeight = 1.0; // 包含自己
    double foeWeight = 0.0;
    for (size_t i = 0; i < seatOrder.size(); ++i) {
        Player* q = seatOrder[i];
        if (q == NULL || q->isDead || q == current) continue;
        int h = aiHostility(current, q);
        if (h < 0) allyWeight += (double)(-h) / 100.0;
        else if (h > 0) foeWeight += (double)h / 100.0;
        else foeWeight += 0.55; // 身份未明者保守计入潜在资敌权重
    }
    double netDiff = allyWeight - foeWeight;
    bool desperateLowHp = (current->hp <= 1 && current->findCard(CARD_TAO) == -1);
    if (netDiff <= -1.0) {
        if (desperateLowHp) return 86;
        if (isOverflow && netDiff >= -1.5) return 24;
        return 0; // 敌众我寡且不缺命不溢出：绝不白开五谷给敌方送牌
    }
    int score = 96 + (int)(netDiff * 10.0);
    if (score < 84) score = 84;
    if (score > 108) score = 108;
    return score;
}

// ==================== 弃牌阶段手牌结构协同估值（v1.3.0） ====================
// 上下文感知的动态弃牌估值（分数越高越保留，越低越先弃置）：
// 1) 诸葛连弩 / 咆哮 / 无限火力多杀时大幅提高【杀】保留价值；
// 2) 手中有可用【杀】时保留 1 张【酒】配对；无【杀】且非 1 血时优先丢【酒】；
// 3) 残血（hp <= 2）严格保证【桃】>【闪】>【无懈】；
// 4) 保持 2~3 种花色多样性防【火攻】/【反间】压制，同类重复牌优先弃冗余花色；
// 5) 兼顾华佗红牌急救 / 甄姬黑牌倾国 / 赵云龙胆防身等武将协同。
int Game::aiDiscardCardValue(Player* current, int handIdx) {
    if (current == NULL || handIdx < 0 || handIdx >= (int)current->handCards.size()) return 0;
    const Card& c = current->handCards[handIdx];
    int v = aiKeepValue(current, c.type);
    int shaCnt = 0, shanCnt = 0, jiuCnt = 0, sameTypeCnt = 0;
    int suitCnt[4] = { 0, 0, 0, 0 };
    for (size_t i = 0; i < current->handCards.size(); ++i) {
        const Card& hc = current->handCards[i];
        if (hc.type == CARD_SHA) ++shaCnt;
        else if (hc.type == CARD_SHAN) ++shanCnt;
        else if (hc.type == CARD_JIU) ++jiuCnt;
        if (hc.type == c.type) ++sameTypeCnt;
        if (hc.suit >= 0 && hc.suit < 4) suitCnt[hc.suit]++;
    }
    int distinctSuits = 0;
    for (int s = 0; s < 4; ++s) if (suitCnt[s] > 0) ++distinctSuits;
    bool multiSha = (current->weaponType() == CARD_ZHUGE_LIANNU)
        || (current->general != NULL && current->general->shaLimit() > 1)
        || (mode != NULL && mode->shaLimit() > 1);
    bool hasSha = (shaCnt > 0) || (current->weaponType() == CARD_ZHANGBA_MAO && (int)current->handCards.size() >= 3);

    // 1) 诸葛连弩 / 咆哮多杀协同
    if (c.type == CARD_SHA) {
        if (multiSha) v += 32;
        else if (shaCnt >= 3) v -= 12;
    }
    // 2) 酒杀配对（有杀留 1 张酒，无杀非濒死优先丢酒）
    if (c.type == CARD_JIU) {
        if (current->hp <= 1) {
            v += 35; // 1 血时酒可濒死自救
        } else if (hasSha) {
            if (jiuCnt == 1) v += 22;
            else v -= 18; // 多余的酒优先弃掉
        } else {
            v -= 22;
        }
    }
    // 3) 残血（hp <= 2）严格层级：桃 > 闪 > 无懈
    if (current->hp <= 2) {
        if (c.type == CARD_TAO) v += 120;
        else if (c.type == CARD_SHAN) v += 80;
        else if (c.type == CARD_WUXIE) v += 55;
        else if (c.type == CARD_JIU && current->hp == 1) v += 25;
    } else if (c.type == CARD_SHAN && shanCnt >= 3) {
        v -= 10; // 健康时超过 2 张闪适当降权，避免挤占进攻协同
    }
    // 4) 花色多样性与同类冗余去重
    if (c.suit >= 0 && c.suit < 4) {
        if (suitCnt[c.suit] == 1 && distinctSuits <= 3) v += 6;
        else if (suitCnt[c.suit] >= 3) v -= 5 * (suitCnt[c.suit] - 2);
    }
    if (sameTypeCnt >= 2 && c.type != CARD_TAO && c.type != CARD_SHAN && c.type != CARD_WUXIE
        && !(multiSha && c.type == CARD_SHA)) {
        v -= 6;
    }
    // 5) 武将特色防身协同
    if (current->general != NULL) {
        if (current->general->isJijiu() && c.red) v += (current->hp <= 2 ? 30 : 16);
        if (current->general->isQingguo() && !c.red) v += (current->hp <= 2 ? 25 : 12);
        if (current->general->convertTag() == "龙胆" && c.type == CARD_SHA && current->hp <= 2) v += 45;
        if (current->general->convertTag() == "武圣" && multiSha && c.red) v += 14;
    }
    return v;
}

// 休闲 / 标准难度弃牌：只按单卡基础保留价值选择（标准叠加对手技能语境），不做组合协同估值
int Game::aiPickDiscardIndexBasic(Player* current, bool withContext) {
if (current == NULL || current->handCards.empty()) return -1;
int discardIdx = 0;
int lowest = 1000000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
int v = withContext ? aiKeepValue(current, current->handCards[i].type)
                    : cardKeepValue(current, current->handCards[i].type);
if (v < lowest) { lowest = v; discardIdx = (int)i; }
}
return discardIdx;
}

int Game::aiPickDiscardIndex(Player* current) {
    if (current == NULL || current->handCards.empty()) return -1;
    int discardIdx = 0;
    int lowest = 1000000;
    for (size_t i = 0; i < current->handCards.size(); ++i) {
        int v = aiDiscardCardValue(current, (int)i);
        if (v < lowest) { lowest = v; discardIdx = (int)i; }
    }
    return discardIdx;
}

// 袁术【庸肆】弃牌选择（在手牌与装备区之间综合取舍）：
// · 受伤装备【白银狮子】优先借庸肆弃置白嫖回 1 血；
// · 对手装备【古锭刀】且手牌仅剩 1 张但有装备可弃时，保护最后一张手牌避免空手挨刀。
int Game::aiPickYongsiDiscard(Player* current) {
    if (current == NULL || ownCardCount(current) <= 0) return -1;
    bool guardLastHand = enemyHasWeapon(current, CARD_GUDING_DAO)
        && current->handCards.size() == 1
        && ownCardCount(current) > 1;
    int bestR = 0;
    int lowest = 1000000;
    for (size_t i = 0; i < current->handCards.size(); ++i) {
        int v = aiDiscardCardValue(current, (int)i);
        if (guardLastHand) v += 45;
        if (v < lowest) { lowest = v; bestR = (int)i; }
    }
    const std::optional<Card>* eqSlots[4] = { &current->weapon, &current->armor, &current->offMount, &current->defMount };
    for (int s = 0; s < 4; ++s) {
        if (!eqSlots[s]->has_value()) continue;
        const Card& ec = **eqSlots[s];
        int v = aiEquippedCardKeepValue(current, s, ec);
        if (s == 1 && ec.type == CARD_BAIYIN_SHI && current->hp < current->maxHp) {
            v = (current->hp <= 2) ? -80 : -40; // 受伤白银狮子借庸肆弃置白嫖回血！
        } else if (s == 1 && current->hp <= 2) {
            v += 25; // 残血保护防具
        }
        if (v < lowest) { lowest = v; bestR = equipZoneIndex(current, s); }
    }
    return bestR;
}
