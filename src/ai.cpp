#include "game.h"
#include "console.h"
#include "ai.h"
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
// 【AI 优化】AI 的【无懈可击】决策：不再掷骰子，按“锦囊类别 + 是否指向自己 + 自身状态”确定性判断
// asCounter=true 表示场上已有一张【无懈可击】，轮到 AI 考虑是否反制（把原锦囊救回来）
bool Game::aiShouldUseWuxie(Player* self, Player* target, CardType t, bool asCounter) {
Player* other = otherPlayer(self);
bool aimAtSelf = (target == self);
bool aimAtAlly = (target != NULL && !aimAtSelf && aiIsAlly(self, target));
if (self == currentTurnPlayer && !aimAtAlly) {
// 自己使用的锦囊：只在被对方无懈时反制，救回自己的关键锦囊
if (!asCounter) return false;
return !(t == CARD_TIESUO || t == CARD_TAOYUAN || t == CARD_SHANDIAN);
}
if (aimAtSelf || aimAtAlly) {
// 锦囊指向自己或队友：按“被保护者”的状态判断是否值得用【无懈可击】
Player* v = target;
if (asCounter) {
return !(t == CARD_TIESUO || t == CARD_TAOYUAN || t == CARD_SHANDIAN);
}
// 【郭嘉/曹操 AI 加强】自己有【遗计】/【奸雄】：体力 >= 2 时受到伤害反而有收益（摸 2 张 / 拿回伤害牌），
// 面对【南蛮入侵】【万箭齐发】【决斗】【火攻】不必浪费【无懈可击】硬挡（手里有响应牌仍会正常响应）。
if (!asCounter && v == self && v->hp >= 2 && v->general != NULL
&& (v->general->hasYiji() || v->general->isJianxiong())
&& (t == CARD_NANMANRUQIN || t == CARD_WANJIANQIFA || t == CARD_JU_DUEL || t == CARD_HUOGONG)) {
cout << "AI 决策(无懈)：" << v->name << (v->general->hasYiji() ? " 有【遗计】" : " 有【奸雄】")
<< "，体力 " << v->hp << " 足够，受伤反而有收益，不用【无懈可击】。" << endl;
return false;
}
if (t == CARD_LEBUSISHU) return true;               // 跳过整个出牌阶段，必挡
if (t == CARD_BINGLIANGCUNDUAN) return true;        // 少摸 2 张，必挡
if (t == CARD_GUOHECHAIQIAO || t == CARD_SHUNSHOU) return v->totalCards() > 0;
// 【2v2 AI 优化】队友手牌对 AI 不可见：用记牌器估算其“有没有响应牌”，不再翻看队友实际手牌；
// 自己则直接用已知手牌判断
if (t == CARD_JU_DUEL) {
if (v == self) return v->hp <= 2 || v->countCard(CARD_SHA) == 0;
return v->hp <= 2 || estimateResponse(self, v, CARD_SHA) < 45;
}
if (t == CARD_NANMANRUQIN) {
if (v == self) return v->hp <= 3 && v->countCard(CARD_SHA) == 0;
return v->hp <= 2 && estimateResponse(self, v, CARD_SHA) < 60;
}
if (t == CARD_WANJIANQIFA) {
if (v == self) return v->hp <= 3 && v->findCard(CARD_SHAN) == -1 && v->armorType() != CARD_BAGUA_ZHEN;
return v->hp <= 2 && v->armorType() != CARD_BAGUA_ZHEN && estimateResponse(self, v, CARD_SHAN) < 60;
}
if (t == CARD_HUOGONG) return v->hp <= 2;
if (t == CARD_SHANDIAN) return v->hp <= 2;          // 闪电命中率低，平时不浪费无懈
if (t == CARD_JIEDAO) return v->hasWeapon();
return false;
}
// 锦囊指向敌方
if (asCounter) return false;                        // 敌方自己的锦囊被无懈，不必反制
// 【AI 应对·集智】敌方是黄月英：她使用任何非延时锦囊都会先摸一张牌，用【无懈可击】压制其过牌链
if (target != NULL && target->general != NULL && target->general->hasJizhi()
&& (t == CARD_WUZHONGSHENGYOU || t == CARD_SHUNSHOU || t == CARD_GUOHECHAIQIAO
|| t == CARD_JU_DUEL || t == CARD_NANMANRUQIN || t == CARD_WANJIANQIFA
|| t == CARD_HUOGONG || t == CARD_TAOYUAN)) {
cout << "AI 应对【集智】：对手黄月英使用锦囊会先摸一张牌，使用【无懈可击】压制其过牌。" << endl;
return true;
}
if (t == CARD_WUZHONGSHENGYOU) return true;         // 直接抵消对手摸 2 张
if (t == CARD_TAOYUAN) {
if (target == NULL || target->hp >= target->maxHp) return false; // 对方回不了血，不值得交无懈
if (isMultiPlayerMode()) {
// 多人（2v2 / 身份局）：敌方残血（马上要被救回）必挡；我方无人缺血时，纯属资敌的回复也挡掉
if (target->hp <= 1) return true;
bool allyHurt = false;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && aiIsAlly(self, q) && q->hp < q->maxHp) { allyHurt = true; break; }
}
return !allyHurt;
}
Player* e = (target != NULL) ? target : other;
return e != NULL && e->hp < e->maxHp && self->hp >= e->hp;
}
return false;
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
knownTotal = 0;
int hit = 0;
for (size_t i = 0; i < self->knownOppHand.size(); ++i) {
// 多人模式：只统计“确实在 about 手里”的明牌（牌主未知的历史记录按通用处理）
if (about != NULL && i < self->knownOppOwner.size() && self->knownOppOwner[i] != NULL
&& self->knownOppOwner[i] != about) continue;
knownTotal++;
if (self->knownOppHand[i].type == need) ++hit;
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

// ==================== AI 拆 / 牵 / 寒冰剑：官方规则 + 记牌器 ====================
// 用全局记牌器估算"随机拆/牵对手一张手牌"的期望价值（对手手牌对 AI 不可见）
int Game::aiHandExpectedValue(Player* target, bool toThief, Player* thief, int &poolTotal) {
int pool[CARD_TYPE_COUNT];
poolTotal = 0;
buildUnknownPoolAll(thief, seatOrder, discardPile, cardNum, pool, poolTotal);
if (poolTotal <= 0) return 55;
double ev = 0.0;
for (int i = 0; i < CARD_TYPE_COUNT; ++i) {
if (pool[i] <= 0) continue;
ev += (double)pool[i] / (double)poolTotal * (double)handDisruptValue(thief, target, (CardType)i, toThief);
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

// AI 是否应该发起【决斗】：
// 1) 决斗由对手先出【杀】，双方杀数相同时 AI 占优（对手先耗尽）；
// 2) 只有估算对手持有的【杀】超过自己时才可能反伤，超过容忍度就不打；
// 3) 对手装备【八卦阵】/【仁王盾】时，决斗不依赖【闪】也不受黑杀无效影响，可适当积极。
bool Game::aiShouldDuel(Player* current, Player* opponent, int pSha) {
    // 【AI 适配·裸衣】对手许褚已发动【裸衣】：决斗中他造成的伤害+1，残血 AI 不主动决斗
    if (opponent->general != NULL && opponent->general->isLuoyi() && opponent->luoyiActive
        && opponent->hp > 1 && current->hp <= 2) {
        cout << "AI 顾忌【裸衣】：对手是已发动【裸衣】的许褚，自己体力仅 " << current->hp
        << " 点，决斗反伤可能直接致死，暂不决斗。" << endl;
        return false;
    }
    // 【AI 适配·刚烈】对手是夏侯惇且未濒死：每次决斗伤害都会触发【刚烈】反制，体力/手牌不足时不决斗
    if (opponent->general != NULL && opponent->general->isGanglie() && opponent->hp > 1) {
        int after = (int)current->handCards.size() - 2; // 打出【决斗】后还要留至少两张牌应对刚烈
        if (current->hp <= 2 || after < 2) {
            cout << "AI 顾忌【刚烈】：对手是夏侯惇，自己体力 " << current->hp << "、手牌 "
            << current->handCards.size() << " 张，不足以承受刚烈反制，不与 " << opponent->name
            << " 决斗。" << endl;
            return false;
        }
    }
    int ownSha = current->countCard(CARD_SHA);
    // 【AI 优化】把武将技能可转化的【杀】（武圣/龙胆）与【丈八蛇矛】的虚拟杀也算作自己的弹药
    if (current->general != NULL) ownSha += (int)collectConvertSha(current).size();
    if (current->weaponType() == CARD_ZHANGBA_MAO) ownSha += (int)current->handCards.size() / 2;
    // 【无双】适配：与吕布【决斗】的一方每次需打出两张【杀】
    int needSelf = duelResponseNeed(current, opponent);   // 自己每次要打几张【杀】
    int needOpp = duelResponseNeed(opponent, current);    // 对手每次要打几张【杀】
    int oppHand = (int)opponent->handCards.size();
    if (oppHand == 0) return true;
    // 对手大概率没有杀：决斗几乎白赚 1 点伤害（对手每次要两张杀时门槛放宽）
    if (pSha <= (needOpp == 2 ? 55 : 35)) return true;
    // 自己弹药不足一次完整响应：对手只要能响应就会反伤
    int ownUnits = ownSha / needSelf;
    if (ownUnits <= 0) return (needSelf == 1) && (pSha <= 40);
    // 对手至少要能响应 ownUnits+1 次才会让 AI 先出完而受伤
    int pOppMore = estimateResponseAtLeast(current, opponent, CARD_SHA, (ownUnits + 1) * needOpp);
    int riskLimit = 40;
    if (opponent->armorType() == CARD_BAGUA_ZHEN || opponent->armorType() == CARD_RENWANG_DUN) riskLimit = 50;
    if (needOpp == 2) riskLimit += 15; // 对手每次要两张【杀】，决斗风险明显更低
    if (current->general != NULL && current->general->isLuoyi() && current->luoyiActive) riskLimit += 10; // 自己裸衣决斗伤害+1
    if (current->hp <= 1) {
        riskLimit = 15; // 自己残血，决斗反伤可能直接致死，严格保守
    } else if (opponent->hp <= 1) {
        riskLimit += 5; // 对手残血，决斗成功即可斩杀，可略积极
    }
    return pOppMore <= riskLimit;
}

// ==================== 标准版扩展武将 AI 加强 ====================
// 【黄盖·苦肉】是否应该发动：综合体力 / 手牌数 / 手里是否有【桃】自救
bool Game::aiShouldKurou(Player* current, Player* opponent) {
(void)opponent;
if (current == NULL || current->isDead || current->general == NULL || !current->general->isKurou()) return false;
int hp = current->hp;
int hand = (int)current->handCards.size();
if (hp <= 0) return false;
if (hp == 1) {
// 1 血：手里有【桃】且手牌 ≤ 2 张 → 苦肉进濒死用【桃】自救回到 1 血，再摸 2 张新牌（用桃换 2 张牌继续爆发）
return (current->findCard(CARD_TAO) != -1 && hand <= 2);
}
if (hp == 2) {
return hand < 2; // 2 血：只在手牌 0~1 张时苦肉补牌
}
// 3 血以上：手牌不多于体力就苦肉（保持进攻压力，把手牌补到体力+2）
return hand <= hp;
}

// 【孙权·制衡】挑出值得换掉的牌：
// 1) 低价值牌（保留价值 < 55：铁索/闪电/劣质装备等）；
// 2) 多余的【杀】：本回合已经打不出有效【杀】时只留 1 张，其余换掉；
// 3) 多余的【闪】：超过 2 张时，多出来的换掉；
// 4) 没有【杀】可配合的【酒】：换掉；能组成【酒杀】时保留。
vector<int> Game::aiPickZhihengCards(Player* current, Player* opponent) {
vector<int> picks;
if (current == NULL) return picks;
int shaCnt = current->countCard(CARD_SHA);
bool canShaNow = canUseShaCount(current);
bool shaUseful = (opponent != NULL && canShaNow && inShaRange(current, opponent) && aiHasEffectiveSha(current, opponent));
bool jiuCombo = (opponent != NULL && canShaNow && !current->hasUsedJiu && inShaRange(current, opponent)
&& aiHasEffectiveSha(current, opponent) && opponent->armorType() != CARD_BAIYIN_SHI
&& shaCnt > 0);
int keptSha = 0, keptShan = 0;
for (size_t i = 0; i < current->handCards.size(); ++i) {
const Card& c = current->handCards[i];
CardType t = c.type;
int v = aiKeepValue(current, t);
bool swap = false;
if (t == CARD_SHAN) {
++keptShan;
if (keptShan > 2) swap = true; // 保留 2 张【闪】足够
} else if (t == CARD_SHA) {
++keptSha;
if (!shaUseful && keptSha > 1) swap = true; // 打不出去的杀：只留 1 张，其余换掉
} else if (t == CARD_JIU) {
if (!jiuCombo) swap = true; // 没有杀可配合的酒换掉
} else if (v < 55) {
swap = true;
}
if (swap) picks.push_back((int)i);
}
// 【官方规则】制衡可弃置装备区的牌（AI 对装备区的评估）：
// 1) 自己受伤且装备【白银狮子】：弃置回血 + 过牌；
// 2) 手中有同槽位更强装备（武器/防具按 weaponRank/armorRank）：弃置当前较弱装备腾位并白赚一张牌。
if (current->hp < current->maxHp && current->armorType() == CARD_BAIYIN_SHI) {
picks.push_back(equipZoneIndex(current, 1));
}
if (current->hasWeapon()) {
int curRank = weaponRank((CardType)current->weaponType());
bool hasBetter = false;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (isWeaponCard(current->handCards[i].type) && weaponRank(current->handCards[i].type) > curRank) {
hasBetter = true; break;
}
}
if (hasBetter) picks.push_back(equipZoneIndex(current, 0));
}
if (current->hasArmor()) {
int curRank = armorRank((CardType)current->armorType());
bool hasBetter = false;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (isArmorCard(current->handCards[i].type) && armorRank(current->handCards[i].type) > curRank) {
hasBetter = true; break;
}
}
if (hasBetter) {
int r = equipZoneIndex(current, 1);
bool already = false;
for (size_t k = 0; k < picks.size(); ++k) if (picks[k] == r) already = true;
if (!already) picks.push_back(r);
}
}
sort(picks.begin(), picks.end());
picks.erase(unique(picks.begin(), picks.end()), picks.end());
return picks;
}

// 【甘宁·奇袭】挑一张最适合当【过河拆桥】的黑色手牌；没有合适的返回 -1
// 保命牌（桃/闪/无懈）绝不转化；能输出的唯一【杀】、能配合的【酒】尽量保留；
// 打不出去的"死杀"（无次数/无距离/被防具克制）、多余的杀、无配合的酒、低价值黑牌优先转化。
int Game::aiPickQixiCard(Player* current, Player* opponent, bool targetingAllyJudge) {
if (current == NULL) return -1;
int shaCnt = current->countCard(CARD_SHA);
bool canShaNow = canUseShaCount(current);
bool shaInRangeNow = (opponent != NULL && inShaRange(current, opponent));
bool effectiveSha = (opponent != NULL && aiHasEffectiveSha(current, opponent));
bool jiuCombo = (opponent != NULL && canShaNow && !current->hasUsedJiu && shaInRangeNow
&& effectiveSha && opponent->armorType() != CARD_BAIYIN_SHI && shaCnt > 0);
int best = -1, bestCost = 100000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
const Card& c = current->handCards[i];
if (c.red) continue; // 【奇袭】只能转化黑色牌
CardType t = c.type;
if (t == CARD_TAO || t == CARD_SHAN || t == CARD_WUXIE) continue; // 保命牌不拿去奇袭
int cost = aiKeepValue(current, t);
if (t == CARD_SHA) {
if (!canShaNow || !shaInRangeNow || !effectiveSha) cost = 30; // 本回合打不出去的杀
else if (shaCnt >= 2) cost = 48;                              // 多余的杀
else cost = 65;                                               // 留着输出的唯一杀
} else if (t == CARD_JIU) {
cost = jiuCombo ? 58 : 34;                                    // 能酒杀则保留，否则可转化
} else if (t == CARD_WUZHONGSHENGYOU) {
cost = 42;
}
if (cost < bestCost) { bestCost = cost; best = (int)i; }
}
// 【官方规则】奇袭可用装备区里的黑色牌当【过河拆桥】：按装备槽位评估保留价值
const std::optional<Card>* slots[4] = { &current->weapon, &current->armor, &current->offMount, &current->defMount };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if ((**slots[k]).red) continue;
int r = equipZoneIndex(current, k);
int cost = aiEquippedCardKeepValue(current, k, **slots[k]);
if (cost < bestCost) { bestCost = cost; best = r; }
}
int threshold = targetingAllyJudge ? 60 : 55;
return (bestCost < threshold) ? best : -1;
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

// ==================== AI 核心出牌逻辑 (优先级决策循环) ====================
void Game::aiPlayPhase(Player* current, Player* opponent) {
cout << "\n[AI 出牌阶段] " << current->name << " 思考中..." << endl;
if (isMultiPlayerMode()) {
opponent = aiPickPrimaryEnemy(current);
if (opponent == NULL) { cout << "  没有可攻击的角色，结束出牌阶段。" << endl; return; }
cout << "  AI 目标评估：本回合主要进攻 " << opponent->seat << "号位 " << opponent->name
<< "（距离 " << distanceBetween(current, opponent)
<< (inShaRange(current, opponent) ? "，可杀）" : "，暂不可及，改用锦囊/装备）") << endl;
}
if (current->general != NULL && current->general->shaLimit() > 1) {
cout << "  AI 技能【" << generalSkillText(current) << "】：本回合使用【杀】无次数限制。" << endl;
}
int safetyLimit = 60; // 陆逊【连营】可能连续补牌，放宽循环上限
while (safetyLimit-- > 0) {
// [修复3] 死亡检查
if (current->isDead) break;
if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) break; // 身份局胜负已分：立即停止出牌
if (isMultiPlayerMode()) {
opponent = aiPickPrimaryEnemy(current); // 每轮重新评估最合适的进攻目标
if (opponent == NULL) break;
} else if (opponent == NULL || opponent->isDead) break;
int handLimit = max(1, current->hp) + mode->handLimitBonus();
// 【袁术·庸肆】弃牌阶段开始时还要额外弃 X 张手牌，AI 按“实际可保留手牌 = 体力上限 + X”判断是否溢出手牌
int yongsiPenalty = 0;
if (current->general != NULL && current->general->isYongsi()) yongsiPenalty = aliveFactionCount();
int opponentHandSize = (int)opponent->handCards.size();
(void)opponentHandSize;
// 【黄盖·苦肉 AI 加强】由 aiShouldKurou 综合判断（手牌数 / 体力 / 手里是否有【桃】自救）
if (current->general != NULL && current->general->isKurou() && aiShouldKurou(current, opponent)) {
cout << "AI 决策(苦肉)：体力 " << current->hp << "，手牌 " << current->handCards.size()
<< (current->hp == 1 ? " 张（有【桃】自救，苦肉换牌）" : " 张（苦肉补牌）")
<< "，发动【苦肉】。" << endl;
useKurouSkill(current);
continue;
}
// 应对【古锭刀】：对手装古锭刀时保留至少一张手牌，避免空手时被打伤害+1
if (enemyHasWeapon(current, CARD_GUDING_DAO) && (int)current->handCards.size() <= 1) {
// 例外：最后一张牌若足以斩杀，优先收人头
bool lethalSha = (opponent->hp <= 1) && aiHasEffectiveSha(current, opponent)
&& inShaRange(current, opponent)
&& (current->weaponType() == CARD_ZHUGE_LIANNU || current->shaUsedCount < shaLimitFor(current));
if (!lethalSha) {
cout << "AI 顾忌对手的【古锭刀】：保留最后一张手牌，避免空手被增伤。" << endl;
break;
}
}
// 优先级0：装备——按当前局势评估装备价值，穿上更强的武器/防具
{
// 【2v2 AI 优化】装备价值按“对所有存活敌人分别评估取最高”计算（例如任意敌人有藤甲→朱雀更值、任意敌人有防具→青釭更值）
int curWScore = (current->hasWeapon()) ? weaponScoreVsEnemies(current, (CardType)current->weaponType()) : 0;
int curAScore = (current->hasArmor()) ? armorScoreVsEnemies(current, (CardType)current->armorType()) : 0;
int bestWi = -1, bestWScore = curWScore, bestAi = -1, bestAScore = curAScore;
// 【AI 适配】敌方有【突袭】（张辽）：手牌会被偷走，装备留在装备区更安全，装备评分整体上调
int tuxiBonus = aiEnemyHasTuxi(current) ? 15 : 0;
if (tuxiBonus > 0) cout << "AI 应对【突袭】：对手会偷手牌，优先把装备穿上。" << endl;
for (size_t i = 0; i < current->handCards.size(); ++i) {
CardType t = current->handCards[i].type;
if (isWeaponCard(t)) {
int s = weaponScoreVsEnemies(current, t) + tuxiBonus;
if (s > bestWScore) { bestWScore = s; bestWi = (int)i; }
} else if (isArmorCard(t)) {
int s = armorScoreVsEnemies(current, t) + tuxiBonus;
// 当前穿的是【白银狮子】：换下会回复1点体力，残血时换装更划算
if (current->armorType() == CARD_BAIYIN_SHI && current->hp < current->maxHp) s += 15;
if (s > bestAScore) { bestAScore = s; bestAi = (int)i; }
}
}
if (bestWi >= 0) { equipCard(current, bestWi); continue; }
if (bestAi >= 0) { equipCard(current, bestAi); continue; }
// 坐骑：空槽直接装备；已有同类坐骑时只有评分更高才更换
int bestMi = -1, bestMScore = 0;
for (size_t i = 0; i < current->handCards.size(); ++i) {
CardType t = current->handCards[i].type;
if (!isMountCard(t)) continue;
int s = mountScoreVsEnemies(current, t) + tuxiBonus;
bool empty = isOffMountCard(t) ? !current->hasOffMount() : !current->hasDefMount();
if (s > (empty ? 0 : 50) && s > bestMScore) { bestMScore = s; bestMi = (int)i; }
}
if (bestMi >= 0) { equipCard(current, bestMi); continue; }
}
// 优先级1：生存——血量不满先吃【桃】
if (current->hp < current->maxHp && current->findCard(CARD_TAO) != -1) {
cout << "AI 决策(回血)：血量未满，使用【桃】。" << endl;
useTao(current);
continue;
}
// 优先级2：过牌——先【无中生有】扩大选择面
if (current->findCard(CARD_WUZHONGSHENGYOU) != -1) {
cout << "AI 决策(过牌)：使用【无中生有】补充手牌。" << endl;
useWuzhongshengyou(current);
continue;
}
// 优先级2b：过牌——【五谷丰登】自己先挑一张，稳赚一张牌
if (current->findCard(CARD_WUGU) != -1) {
cout << "AI 决策(过牌)：使用【五谷丰登】，自己先挑一张。" << endl;
useWugu(current, opponent);
continue;
}
// 优先级2c：【桃园结义】——自己缺血且不亏时使用
bool taoyuanOK = isMultiPlayerMode()
? teamTaoyuanGood(current)
: (current->hp < current->maxHp && (opponent->hp >= opponent->maxHp || current->hp <= opponent->hp));
if (current->findCard(CARD_TAOYUAN) != -1 && taoyuanOK) {
cout << "AI 决策(回复)：使用【桃园结义】，双方各回复1点体力。" << endl;
useTaoyuan(current, opponent);
continue;
}
// 优先级2d：【铁索连环】——有属性伤害来源就横置对手，否则重铸过牌
if (current->findCard(CARD_TIESUO) != -1) {
bool hasElemSource = (current->findCard(CARD_HUOGONG) != -1);
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (current->handCards[i].type == CARD_SHA && current->handCards[i].attr != ELEM_NONE) {
hasElemSource = true;
}
}
if (current->weaponType() == CARD_ZHUQUE && current->findCard(CARD_SHA) != -1) hasElemSource = true;
bool canChain = false;
if (hasElemSource) {
if (isMultiPlayerMode()) {
// 【2v2 修复】主攻目标可能已横置，但只要还有未横置的敌人，就应继续用铁索横置之
Player* tt = aiPickTarget(current, CARD_TIESUO);
canChain = (tt != NULL && !tt->chained);
} else {
canChain = (opponent != NULL && !opponent->chained);
}
}
if (canChain) {
cout << "AI 决策(铁索)：手有属性伤害来源，横置对手，准备传导属性伤害。" << endl;
useTiesuo(current, opponent, 1);
} else {
cout << "AI 决策(铁索)：暂无属性伤害来源或可横置目标均已横置，重铸【铁索连环】换一张牌。" << endl;
useTiesuo(current, opponent, 4);
}
continue;
}
// 优先级2e：【借刀杀人】——对手装备武器时，逼其出杀或弃掉武器
if (current->findCard(CARD_JIEDAO) != -1) {
Player* victim = isMultiPlayerMode() ? aiPickJiedaoVictim(current)
: ((opponent->hasWeapon() && inShaRange(opponent, current)) ? opponent : NULL);
if (victim != NULL) {
cout << "AI 决策(借刀)：" << victim->name << " 装备武器，使用【借刀杀人】逼其出杀或交出武器。" << endl;
useJiedao(current, victim);
continue;
}
}
// 优先级2f：【火攻】——和【酒杀】同一套思路：用全局记牌器估算命中率，超过阈值才打
// 目标会挑我缺的花色展示，所以命中率 = 对手手牌里至少有一张牌的花色是我"弃得起"的花色
if (current->findCard(CARD_HUOGONG) != -1) {
Player* hg = aiPickTarget(current, CARD_HUOGONG);
if (hg != NULL && !hg->handCards.empty()) {
int matched = 0, poolTotal = 0;
int pHuo = estimateHuogong(current, hg, matched, poolTotal);
int huoThreshold = (hg->hp <= 1) ? 35 : 50; // 目标残血可斩杀时更积极
// 【AI 优化】目标穿【藤甲】：【火攻】命中是 2 点火焰伤害（藤甲 +1），阈值下调更积极
if (hg->armorType() == CARD_TENGJIA) {
huoThreshold = max(10, huoThreshold - 20);
cout << "AI 应对【藤甲】：【火攻】命中将造成 2 点火焰伤害，阈值下调为 " << huoThreshold << "%。" << endl;
}
if (pHuo >= huoThreshold) {
cout << "AI 记牌(火攻)：" << hg->name << " 手牌 " << hg->handCards.size() << " 张，未知牌池 "
<< poolTotal << " 张，其中与我可弃花色相同的共 " << matched
<< " 张，估算火攻可命中概率 " << pHuo << "%（阈值 " << huoThreshold << "%），火攻！" << endl;
useHuogong(current, hg);
continue;
}
cout << "AI 记牌(火攻)：估算可命中概率仅 " << pHuo << "%（阈值 " << huoThreshold
<< "%），暂不使用【火攻】。" << endl;
}
}
// 优先级3：控场——对手判定区为空时贴延时锦囊
// 【AI 优化】乐不思蜀：只要对手手里/场上有牌（或有威胁）就贴，跳过一个出牌阶段的收益远高于留牌；
// 兵粮寸断：直接断掉对手下回合 2 张过牌，条件满足就贴（官方：兵粮限距离 1）。
{
Player* lt = aiPickTarget(current, CARD_LEBUSISHU);
Player* bt = aiPickTarget(current, CARD_BINGLIANGCUNDUAN);
bool ltGuicai = (lt != NULL && lt->general != NULL && lt->general->isGuicai() && !lt->handCards.empty());
bool btGuicai = (bt != NULL && bt->general != NULL && bt->general->isGuicai() && !bt->handCards.empty());
if (lt != NULL && lt->judgeArea.empty() && current->findCard(CARD_LEBUSISHU) != -1
&& (lt->handCards.size() >= 1 || lt->totalCards() >= 1 || lt->hp <= 2)) {
if (ltGuicai) {
cout << "AI 应对【鬼才】：" << lt->name << " 有手牌可以改判，【乐不思蜀】很可能被改成红桃失效，暂不贴。" << endl;
} else {
cout << "AI 决策(控场)：" << lt->name << " 手牌 " << lt->handCards.size()
<< " 张，贴【乐不思蜀】限制其出牌阶段。" << endl;
useDelayJudge(current, lt, CARD_LEBUSISHU);
continue;
}
}
if (bt != NULL && bt->judgeArea.empty() && current->findCard(CARD_BINGLIANGCUNDUAN) != -1
&& trickTargetInRange(current, bt, CARD_BINGLIANGCUNDUAN)) {
if (btGuicai) {
cout << "AI 应对【鬼才】：" << bt->name << " 有手牌可以改判，【兵粮寸断】很可能被改成梅花失效，暂不贴。" << endl;
} else {
cout << "AI 决策(控场)：对 " << bt->name << " 贴【兵粮寸断】，断掉其下回合 2 张摸牌。" << endl;
useDelayJudge(current, bt, CARD_BINGLIANGCUNDUAN);
continue;
}
}
// 【大乔·国色】没有真【乐不思蜀】时，把一张方块手牌当【乐不思蜀】使用（跳过【桃】【闪】【无懈】等保命牌）
if (current->general != NULL && current->general->hasGuose()
&& current->findCard(CARD_LEBUSISHU) == -1 && lt != NULL
&& lt->judgeArea.empty() && lt->totalCards() > 0) {
if (ltGuicai) {
cout << "AI 应对【鬼才】：" << lt->name << " 有手牌可以改判，【国色】转化的【乐不思蜀】同样难生效，暂不使用。" << endl;
} else {
int gi = aiPickGuoseCard(current, opponent, false);
if (gi != -1) {
Card gc;
ownCardAt(current, gi, gc);
cout << "AI 决策(国色)：将方块牌" << cardLabel(gc)
<< (gi >= (int)current->handCards.size() ? "（装备区）" : "")
<< " 当【乐不思蜀】对 " << lt->name << " 使用。" << endl;
useGuoseAsLebu(current, lt, gi);
continue;
}
}
}
}
// 优先级4：收益更高的先手——【顺手牵羊】直接抢牌，削弱对手防御
{
Player* st = aiPickTarget(current, CARD_SHUNSHOU); // 1v1 同样走 legalTargets（陆逊【谦逊】会被自动过滤）
if (st != NULL && aiWorthDisrupting(st, true, current) && current->findCard(CARD_SHUNSHOU) != -1
&& trickTargetInRange(current, st, CARD_SHUNSHOU)) {
cout << "AI 决策(削弱)：用【顺手牵羊】抢 " << st->name << " 的牌，优先拿走关键装备。" << endl;
useShunshou(current, st);
continue;
}
}
// 优先级4b：削弱——【过河拆桥】先拆对手手牌/装备；2v2 若队友判定区有乐/兵/闪电，优先帮队友拆掉
{
Player* gt = isMultiPlayerMode() ? aiPickDisruptTarget(current, false) : aiPickTarget(current, CARD_GUOHECHAIQIAO);
if (gt != NULL && aiWorthDisrupting(gt, false, current)) {
bool allyJudge = aiIsAlly(current, gt);
if (allyJudge) {
// 友方判定区有乐/兵/闪电：有真实的【过河拆桥】先用它；没有则留给下面的【奇袭】处理
if (current->findCard(CARD_GUOHECHAIQIAO) != -1) {
cout << "AI 决策(解控)：友方 " << gt->name << " 判定区有延时锦囊，用【过河拆桥】帮其拆除。" << endl;
useGuohe(current, gt);
continue;
}
} else if (current->findCard(CARD_GUOHECHAIQIAO) != -1) {
cout << "AI 决策(削弱)：先【过河拆桥】拆 " << gt->name << " 的牌，优先拆掉关键装备。" << endl;
useGuohe(current, gt);
continue;
}
}
}
// 优先级4b'：【甘宁·奇袭】——挑一张黑色手牌当【过河拆桥】（AI 加强：保命牌不动，死杀/多余杀/无配合酒优先；
// 2v2 优先帮队友拆掉判定区的【乐不思蜀】/【兵粮寸断】/【闪电】）
if (current->general != NULL && current->general->isQixi()) {
Player* qt = isMultiPlayerMode() ? aiPickDisruptTarget(current, false) : aiPickTarget(current, CARD_GUOHECHAIQIAO);
if (qt != NULL && aiWorthDisrupting(qt, false, current)) {
bool allyJudge = aiIsAlly(current, qt);
int qi = aiPickQixiCard(current, opponent, allyJudge);
if (qi != -1) {
Card qc;
ownCardAt(current, qi, qc);
cout << "AI 决策(奇袭)：将黑色牌" << cardLabel(qc)
<< (qi >= (int)current->handCards.size() ? "（装备区）" : "")
<< " 当【过河拆桥】对 " << (allyJudge ? "友方 " : "") << qt->name << " 使用。" << endl;
useQixiAsGuohe(current, qt, qi);
continue;
}
}
}
// 全局记牌估算：对手握有【闪】/【杀】的概率（考虑对手总过牌量、当前手牌数、累计使用牌数及全局已明牌）
int pShan = estimateDodgeVs(current, opponent); // 【无双】时按“至少两张【闪】”估算
int pSha = estimateResponse(current, opponent, CARD_SHA);
if (shaResponseNeed(current) > 1) {
cout << "AI 应对【无双】：对手需两张【闪】才能抵消，估算其握有两张【闪】概率 " << pShan << "%。" << endl;
}
if (kongchengBlocks(opponent)) {
cout << "AI 应对【空城】：" << opponent->name
<< " 没有手牌，不能成为【杀】/【决斗】的目标，跳过相关进攻。" << endl;
}
// 应对【八卦阵】：把防具判定带来的额外闪避率计入
if (opponent->armorType() == CARD_BAGUA_ZHEN) {
int adjusted = dodgeRateWithArmor(opponent, pShan);
cout << "AI 应对【八卦阵】：对手实际闪避率由 " << pShan << "% 上调为 " << adjusted << "%。" << endl;
pShan = adjusted;
}
// 【AI 适配·鬼才】对手（司马懿）有手牌时可以把【八卦阵】判定改成红色，八卦阵几乎必定生效
if (opponent->armorType() == CARD_BAGUA_ZHEN && opponent->general != NULL
&& opponent->general->isGuicai() && !opponent->handCards.empty()) {
cout << "AI 应对【鬼才】：" << opponent->name << " 有手牌可改判，【八卦阵】几乎必定生效，闪避率按 95% 估算。" << endl;
pShan = max(pShan, 95);
}
// 【AI 适配·裸衣】对手许褚本回合已发动【裸衣】：其【杀】/【决斗】伤害+1，更该留【闪】并谨慎决斗
if (opponent->general != NULL && opponent->general->isLuoyi() && opponent->luoyiActive) {
cout << "AI 应对【裸衣】：" << opponent->name << " 已发动【裸衣】，本回合其【杀】/【决斗】伤害+1，优先保住【闪】。" << endl;
}
// 【AI 适配·流离】对手大乔成为【杀】目标时可弃牌转移给其攻击范围内的另一名角色
if (opponent->general != NULL && opponent->general->hasLiuli()) {
bool canLiuli = false;
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* q = seatOrder[k];
if (q != NULL && !q->isDead && q != opponent && q != current && inShaRange(opponent, q)) { canLiuli = true; break; }
}
if (canLiuli && opponent->totalCards() > 0) {
cout << "AI 应对【流离】：" << opponent->name << " 有牌可弃，且攻击范围内有其他角色可接刀，【杀】可能被转移。" << endl;
}
}
// 【AI 应对·第五批武将】对手技能风险提示（与牌局实际相关的才打印）
if (opponent->general != NULL) {
if (opponent->general->isRende()) {
cout << "AI 应对【仁德】：对手可把牌交给其他角色并回复体力，优先压制其手牌与血线。" << endl;
}
if (opponent->general->hasJizhi()) {
cout << "AI 应对【集智】：对手使用锦囊会摸一张牌，锦囊尽量用【无懈可击】抵消。" << endl;
}
if (opponent->general->hasXiaoji() && opponent->totalCards() > 0) {
cout << "AI 应对【枭姬】：对手失去装备区的牌会摸两张，拆/牵她时避开装备、优先拆手牌。" << endl;
}
if (opponent->general->isKeji() && !opponent->usedShaThisTurn) {
cout << "AI 应对【克己】：对手本回合未出【杀】会跳过弃牌阶段囤牌，尽早拆牌/压血。" << endl;
}
if (opponent->general->isJijiu() && currentTurnPlayer != opponent && opponent->general != NULL) {
bool hasRed = false;
for (size_t k = 0; k < opponent->handCards.size(); ++k) if (opponent->handCards[k].red) { hasRed = true; break; }
if (hasRed) cout << "AI 应对【急救】：对手回合外红色手牌可当【桃】，残血时不要低估其自救/救同伴的能力。" << endl;
}
if (opponent->general->isLijian() && !opponent->lijianUsed) {
cout << "AI 应对【离间】：对手可弃牌令两名男性角色决斗，男性角色注意保留【杀】。" << endl;
}
if (opponent->general->isFanjian() && !opponent->fanjianUsed && !opponent->handCards.empty()) {
cout << "AI 应对【反间】：对手可令你选择花色并交给你一张手牌，花色不符将受 1 点伤害；按其手牌花色分布估算，优先选择其手中预期最多的花色（若其兼有多种花色则难以避免）。" << endl;
}
if (hasJijiangActive(opponent) && isMultiPlayerMode()) {
cout << "AI 应对【激将】：对手为主公技持有者，可令同势力角色替其出【杀】，对同势力角色保留【闪】。" << endl;
}
if (hasHujiaActive(opponent)) {
cout << "AI 应对【护驾】：对手可令同势力角色替其出【闪】，优先拆掉其手牌。" << endl;
}
if (hasJiuyuanActive(opponent)) {
cout << "AI 应对【救援】：其他吴势力角色用【桃】救对手时额外回复1点体力，斩杀需多备一手伤害。" << endl;
}
}
// 【AI 适配·刚烈】对手（夏侯惇）受伤后会判定反击（约 75% 生效）：估算攻击后自己够不够牌/血承受反制
auto ganglieRisk = [&](Player* tgt, int spent) -> int {
if (tgt == NULL || tgt->general == NULL || !tgt->general->isGanglie()) return 0;
if (tgt->hp <= 1) return 0; // 残血可能直接击杀，不再顾忌（若被【桃】救回才触发，属少数情况）
int after = (int)current->handCards.size() - spent;
if (current->hp <= 1) return 95;
if (current->hp == 2) return (after < 2) ? 95 : 55;
if (after < 2) return 85;   // 手牌不足两张 → 刚烈生效只能硬吃 1 点伤害
if (after == 2) return 40;  // 只能弃光手牌换免伤
return 20;
};
bool foeGanglie = (opponent->general != NULL && opponent->general->isGanglie());
int glR1 = ganglieRisk(opponent, 1);
int glR2 = ganglieRisk(opponent, 2);
bool glNoSha = (glR1 >= 60);   // 风险过高：放弃非斩杀【杀】
bool glNoDuel = (glR2 >= 55);
if (foeGanglie) {
cout << "AI 应对【刚烈】：" << opponent->name << " 受伤后会判定反击（约 75% 生效）；自己体力 " << current->hp
<< "、手牌 " << current->handCards.size() << " 张，攻击风险评估 " << glR1
<< (glNoSha ? "，手牌/体力不足以承受反制，放弃非斩杀【杀】。" : "，可以承受反制，正常进攻。") << endl;
}
// ==================== 调整后的进攻组合顺序 ====================
// 核心思路：
// 1) 【南蛮入侵】先于【决斗】：先逼对手交出一张【杀】或直接受伤，再决斗时对手杀更少；
// 2) 【万箭齐发】先于【酒】/【杀】：先逼出【闪】，后续【杀】才更容易命中；
// 3) 【决斗】先于普通【杀】：普通【杀】会消耗自己的【杀】，先决斗可把杀保留作决斗弹药；
// 4) 【酒杀】直接连招：喝酒后立刻出杀，避免中间再用【杀】浪费加成。
bool canUseShaNow = (current->weaponType() == CARD_ZHUGE_LIANNU || current->shaUsedCount < shaLimitFor(current));
bool hasDuel = current->findCard(CARD_JU_DUEL) != -1;

// 优先级4c：【南蛮入侵】——有决斗时作为连招先手，否则按记牌概率判断
if (current->findCard(CARD_NANMANRUQIN) != -1) {
bool useNm = false;
if (isMultiPlayerMode()) {
// 【多人 AI 优化】逐人估算“没【杀】的概率 × 收益权重”（队友受伤为负、敌方残血为正），正期望才放
double aoeVal = teamAoeValue(current, CARD_NANMANRUQIN);
useNm = (aoeVal >= 0.5) || (hasDuel && aoeVal >= -0.25);
cout << "AI 多人评估：【南蛮入侵】期望收益 " << aoeVal
<< (useNm ? "，决定使用。" : "，收益不足/可能误伤，暂不使用。") << endl;
} else {
useNm = opponent->armorType() != CARD_TENGJIA && (hasDuel || pSha <= 50) && glR1 < 70;
}
if (useNm) {
if (hasDuel) {
cout << "AI 连招：先放【南蛮入侵】逼对手交【杀】/受伤，为后续【决斗】消耗其【杀】。"
<< "（估算有杀概率 " << pSha << "%）" << endl;
} else if (opponent->armorType() == CARD_BAGUA_ZHEN) {
cout << "AI 针对【八卦阵】：用【南蛮入侵】绕过【闪】的判定。"
<< "（估算有杀概率 " << pSha << "%）" << endl;
} else {
cout << "AI 记牌：估算对手有杀概率 " << pSha << "%，放【南蛮入侵】。" << endl;
}
useNanman(current, opponent);
continue;
}
}

// 优先级4d：【万箭齐发】——有后续【杀】/丈八虚拟杀时先用它逼【闪】，再进入酒杀/杀
bool shaInRange = inShaRange(current, opponent);
bool followUpSha = canUseShaNow && shaInRange && aiHasEffectiveSha(current, opponent);
bool followUpZhangba = canUseShaNow && shaInRange && current->weaponType() == CARD_ZHANGBA_MAO
&& (int)current->handCards.size() >= 3; // 打出万箭后还留至少2张给丈八
bool hasFollowUpAttack = followUpSha || followUpZhangba;
if (current->findCard(CARD_WANJIANQIFA) != -1) {
bool useWj = false;
if (isMultiPlayerMode()) {
double aoeVal = teamAoeValue(current, CARD_WANJIANQIFA);
useWj = (aoeVal >= 0.5 && (hasFollowUpAttack || pShan < 60)) || (aoeVal >= 1.3);
cout << "AI 多人评估：【万箭齐发】期望收益 " << aoeVal
<< (useWj ? "，决定使用。" : "，收益不足/可能误伤，暂不使用。") << endl;
} else {
useWj = opponent->armorType() != CARD_TENGJIA && (hasFollowUpAttack || pShan < 50) && glR1 < 70;
}
if (useWj) {
if (hasFollowUpAttack) {
if (opponent->armorType() == CARD_BAGUA_ZHEN) {
cout << "AI 连招：先用【万箭齐发】逼出对手手牌【闪】/试探【八卦阵】，再用后续攻击提高命中率。"
<< "（当前估算闪避率 " << pShan << "%）" << endl;
} else {
cout << "AI 连招：先用【万箭齐发】逼出对手的【闪】，再接【酒杀】/【杀】提高命中率。"
<< "（当前估算有闪概率 " << pShan << "%）" << endl;
}
} else {
cout << "AI 记牌：估算对手有闪概率 " << pShan << "%，放【万箭齐发】。" << endl;
}
useWanjian(current, opponent);
continue;
}
}

// 优先级5：【酒杀】——万箭之后再根据更新后的记牌决定；1v1对手可能有【桃】，残血也正常酒杀
// 应对【白银狮子】：伤害锁1，喝酒无意义；【仁王盾】只出有效红杀已由 aiHasEffectiveSha 保证
int jiuThreshold = (opponent->armorType() == CARD_BAGUA_ZHEN) ? 60 : 40;
if (canUseShaNow
&& shaInRange
&& !kongchengBlocks(opponent)
&& aiHasEffectiveSha(current, opponent)
&& opponent->armorType() != CARD_BAIYIN_SHI
&& !current->hasUsedJiu && current->findCard(CARD_JIU) != -1
&& pShan <= jiuThreshold && glR2 < 55) {
cout << "AI 记牌：对手总过牌 " << (opponent->totalDrawn + opponent->gainedCount)
<< " 张，累计离手/使用 " << opponent->totalUsed << " 张，当前手牌 "
<< opponent->handCards.size() << " 张，估算其有闪概率 " << pShan
<< "%（阈值 " << jiuThreshold << "%），酒杀！" << endl;
useJiu(current);
// 喝酒后立刻出杀，保证【酒】的增伤用在本次【杀】上
if (!current->isDead && !opponent->isDead) useSha(current, opponent);
continue;
}

// 优先级6：【决斗】——放在普通【杀】之前，保留自己的【杀】作为决斗弹药
{
Player* dt = aiPickTarget(current, CARD_JU_DUEL);
if (hasDuel && dt != NULL && !kongchengBlocks(dt) && glNoDuel) {
cout << "AI 顾忌【刚烈】：自己体力/手牌不足以承受 " << dt->name << " 的反制，暂不发动【决斗】。" << endl;
}
if (hasDuel && dt != NULL && !kongchengBlocks(dt) && !glNoDuel
&& aiShouldDuel(current, dt, estimateResponse(current, dt, CARD_SHA))) {
cout << "AI 决策(决斗)：估算 " << dt->name << " 有杀概率 "
<< estimateResponse(current, dt, CARD_SHA) << "% ，自己手牌有 "
<< current->countCard(CARD_SHA) << " 张【杀】";
if (dt->armorType() == CARD_BAGUA_ZHEN || dt->armorType() == CARD_RENWANG_DUN) {
cout << "；决斗无视对方防具，优先用决斗绕过防御";
}
cout << "。" << endl;
useDuel(current, dt);
continue;
}
}

// 优先级7：常规输出——【杀】（连弩不受次数限制；面对仁王盾只出红杀）
if (canUseShaNow && shaInRange && !kongchengBlocks(opponent) && aiHasEffectiveSha(current, opponent) && !glNoSha) {
if (opponent->armorType() == CARD_RENWANG_DUN) {
cout << "AI 应对【仁王盾】：跳过黑色【杀】，只使用红色【杀】。" << endl;
}
useSha(current, opponent);
continue;
}

// 优先级7b：【丈八蛇矛】——无有效【杀】但有矛和两张手牌时两牌当杀（虚拟杀无色，无视仁王盾）
if (current->weaponType() == CARD_ZHANGBA_MAO && current->shaUsedCount < shaLimitFor(current)
&& shaInRange
&& !kongchengBlocks(opponent)
&& opponent->armorType() != CARD_TENGJIA
&& glR2 < 60
&& !aiHasEffectiveSha(current, opponent) && (int)current->handCards.size() >= 2) {
cout << "AI 决策(丈八)：无有效【杀】，两牌当杀。" << endl;
useZhangba(current, opponent);
continue;
}
// 优先级7c：武将技能——把牌当【杀】使用（武圣：红色牌；龙胆：【闪】）
if (current->general != NULL && !current->general->convertTag().empty()
&& shaInRange
&& !kongchengBlocks(opponent)
&& !glNoSha
&& !aiHasEffectiveSha(current, opponent)
&& (current->weaponType() == CARD_ZHUGE_LIANNU || current->shaUsedCount < shaLimitFor(current))) {
int ci = aiPickConvertShaIndex(current, opponent);
if (ci == -1 && current->general->canConvertFromEquip()) {
// 官方 FAQ：【武圣】也可用装备区里的红色牌当【杀】。AI 在手中没有可转化牌时考虑装备区，
// 并校验“用掉的若是武器本身，则攻击范围按无武器计算”。
int hs2 = (int)current->handCards.size();
int bestVal = 100000;
for (int r = hs2; r < ownCardCount(current); ++r) {
Card c;
if (!ownCardAt(current, r, c)) continue;
if (c.type == CARD_SHA || !current->general->canActAsSha(c)) continue;
Card v(CARD_SHA, c.suit, c.point, ELEM_NONE);
bool usingW = (current->hasWeapon() && r == hs2);
if (usingW && current->weaponType() == CARD_ZHUQUE && opponent->armorType() == CARD_TENGJIA) continue;
if (!shaCardEffective(current, opponent, v)) continue;
if (distanceBetween(current, opponent) > attackRangeIfUseOwnCard(current, r)) continue;
int val = 45; // 装备区牌的保留价值折算
if (val < bestVal) { bestVal = val; ci = r; }
}
}
if (ci != -1) {
Card convCard;
ownCardAt(current, ci, convCard);
cout << "AI 决策(" << current->general->convertTag() << ")：手中没有有效【杀】，把"
<< cardLabel(convCard) << (ci >= (int)current->handCards.size() ? "（装备区）" : "") << " 当【杀】使用。" << endl;
useShaWithCard(current, opponent, ci, current->general->convertTag());
continue;
}
}
// 优先级7d：第五批武将主动技能（每回合各尝试一次）
// 刘备【仁德】/ 孙尚香【结姻】/ 华佗【青囊】/ 貂蝉【离间】/ 刘备主公技【激将】
if (current->general != NULL) {
if (current->general->isRende() && !(current->aiTriedMask & 1)) {
current->aiTriedMask |= 1;
if (useRendeSkill(current)) continue;
}
if (current->general->isJieyin() && !(current->aiTriedMask & 2)) {
current->aiTriedMask |= 2;
if (useJieyinSkill(current)) continue;
}
if (current->general->isQingnang() && !(current->aiTriedMask & 4)) {
current->aiTriedMask |= 4;
if (useQingnangSkill(current)) continue;
}
if (current->general->isLijian() && !(current->aiTriedMask & 8)) {
current->aiTriedMask |= 8;
if (useLijianSkill(current)) continue;
}
if (current->general->isFanjian() && !(current->aiTriedMask & 16)) {
current->aiTriedMask |= 16;
if (useFanjianSkill(current)) continue;
}
// 主公技【激将】：手里没有有效【杀】时向蜀势力同队队友借【杀】（主公为刘备，或袁术【伪帝】复制）
if (hasJijiangActive(current) && !current->jijiangTried && canUseShaNow && shaInRange
&& !kongchengBlocks(opponent) && !aiHasEffectiveSha(current, opponent)) {
bool hasShuAlly = false;
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* q = seatOrder[k];
if (q != NULL && !q->isDead && q != current && aiIsAlly(current, q) && q->general != NULL
&& q->general->faction() == 2 && !q->handCards.empty()) { hasShuAlly = true; break; }
}
if (hasShuAlly) {
cout << "AI 决策(激将)：手中没有有效【杀】，尝试发动主公技【激将】向同势力角色借【杀】。" << endl;
if (useJijiang(current, opponent)) continue;
} else {
current->jijiangTried = true; // 没有同队蜀势力队友，本回合不再重复检查
}
}
}
// 优先级10：【闪电】——仅在自己握有【无懈可击】自保时才挂
bool foeGuanxing = (opponent != NULL && opponent->general != NULL && opponent->general->hasGuanxing());
bool foeGuicai = (opponent != NULL && opponent->general != NULL && opponent->general->isGuicai()
&& !opponent->handCards.empty());
if (foeGuanxing && !current->hasJudgeCard(CARD_SHANDIAN) && current->findCard(CARD_SHANDIAN) != -1) {
cout << "AI 应对【观星】：对手可控制牌堆顶规避判定，不对其挂【闪电】。" << endl;
} else if (foeGuicai && !current->hasJudgeCard(CARD_SHANDIAN) && current->findCard(CARD_SHANDIAN) != -1) {
cout << "AI 应对【鬼才】：对手（司马懿）有手牌可把判定改成黑桃 2~9 反劈自己，不挂【闪电】。" << endl;
} else if (!current->hasJudgeCard(CARD_SHANDIAN) && current->findCard(CARD_SHANDIAN) != -1
&& current->findCard(CARD_WUXIE) != -1) {
cout << "AI 决策(闪电)：手握【无懈可击】自保，挂【闪电】博弈。" << endl;
useDelayJudge(current, opponent, CARD_SHANDIAN);
continue;
}
// 兜底(防弃)：手牌溢出时，把时机欠佳的牌打出去，好过白白弃掉（袁术按庸肆额外弃牌后的实际保留上限判断）
if ((int)current->handCards.size() > handLimit + yongsiPenalty) {
// 与常规顺序一致：有南蛮先放南蛮，再考虑决斗
if (current->findCard(CARD_NANMANRUQIN) != -1 && opponent->armorType() != CARD_TENGJIA) {
cout << "AI 决策(防弃)：手牌溢出，强行【南蛮入侵】避免被弃。" << endl;
useNanman(current, opponent);
continue;
}
if (current->findCard(CARD_JU_DUEL) != -1 && !kongchengBlocks(opponent)) {
cout << "AI 决策(防弃)：手牌溢出，强行【决斗】避免被弃。" << endl;
useDuel(current, opponent);
continue;
}
if (current->findCard(CARD_SHANDIAN) != -1 && !current->hasJudgeCard(CARD_SHANDIAN) && !foeGuicai) {
cout << "AI 决策(防弃)：手牌溢出，挂【闪电】避免被弃。" << endl;
useDelayJudge(current, opponent, CARD_SHANDIAN);
continue;
}
if (aiWorthDisrupting(opponent, true, current) && current->findCard(CARD_SHUNSHOU) != -1
&& trickTargetInRange(current, opponent, CARD_SHUNSHOU)) {
cout << "AI 决策(防弃)：手牌溢出，强行【顺手牵羊】避免被弃。" << endl;
useShunshou(current, opponent);
continue;
}
if (current->findCard(CARD_WANJIANQIFA) != -1 && opponent->armorType() != CARD_TENGJIA) {
cout << "AI 决策(防弃)：手牌溢出，强行【万箭齐发】避免被弃。" << endl;
useWanjian(current, opponent);
continue;
}
}
// 优先级11：【孙权·制衡】——没有值得出的牌时，把低价值 / 多余的牌换掉（每回合限一次，由 aiPickZhihengCards 挑选）
if (current->general != NULL && current->general->isZhiheng() && !current->zhihengUsed) {
if (useZhihengSkill(current)) continue; // 摸到新牌后回到循环继续判断
}
// 优先级12：诸葛亮【空城】——把手牌尽量打光，让回合结束时处于无手牌状态（免疫【杀】/【决斗】）
if (current->general != NULL && current->general->hasKongcheng() && !current->handCards.empty()
&& opponent != NULL && !opponent->isDead
&& !(current->hp < current->maxHp && current->findCard(CARD_TAO) != -1)
&& current->findCard(CARD_WUXIE) == -1) {
bool did = false;
if (!current->hasUsedJiu && current->findCard(CARD_JIU) != -1) {
cout << "AI 决策(空城)：用掉手中的【酒】，尽量清空手牌以进入【空城】。" << endl;
useJiu(current);
did = true;
} else if (current->findCard(CARD_LEBUSISHU) != -1 && !opponent->hasJudgeCard(CARD_LEBUSISHU)) {
cout << "AI 决策(空城)：把手中的【乐不思蜀】贴给 " << opponent->name << "，清空手牌进入【空城】。" << endl;
useDelayJudge(current, opponent, CARD_LEBUSISHU);
did = true;
} else if (current->findCard(CARD_BINGLIANGCUNDUAN) != -1 && !opponent->hasJudgeCard(CARD_BINGLIANGCUNDUAN)
&& trickTargetInRange(current, opponent, CARD_BINGLIANGCUNDUAN)) {
cout << "AI 决策(空城)：把手中的【兵粮寸断】贴给 " << opponent->name << "，清空手牌进入【空城】。" << endl;
useDelayJudge(current, opponent, CARD_BINGLIANGCUNDUAN);
did = true;
}
if (did) continue;
}
break; // 没有值得出的牌，结束出牌阶段
}
cout << "AI 评估：出牌阶段结束。" << endl;
}

// ==================== AI 火攻相关记牌估算 ====================
// 估算 AI 使用【火攻】的命中率(0~100)：
// 目标会挑我缺的花色展示，因此命中率 = 对手手牌中至少有一张牌的花色，是我手里"弃得起"的花色
int Game::estimateHuogong(Player* self, Player* opponent, int &matchedPool, int &poolTotal) {
int suitPool[4];
buildUnknownPoolBySuitAll(self, seatOrder, discardPile, deckWithMounts, suitPool, poolTotal);
matchedPool = 0;
int H = (int)opponent->handCards.size();
if (H <= 0 || poolTotal <= 0) return 0;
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

// 2v2：武器对“所有存活敌人”的最高评分（1v1 等价于原 weaponScoreForAI）
int Game::weaponScoreVsEnemies(Player* self, CardType t) {
if (!isMultiPlayerMode()) {
Player* e = firstAliveEnemy(self);
return weaponScoreForAI(self, e != NULL ? e : p2, t);
}
std::vector<Player*> foes = enemiesOf(self);
if (foes.empty()) return weaponScoreForAI(self, p2, t);
int best = -100000;
for (size_t i = 0; i < foes.size(); ++i) {
int sc = weaponScoreForAI(self, foes[i], t);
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
