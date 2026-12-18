#pragma once
#include <string>
#include <vector>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <limits>
#include <optional>
#include <random>
#include <memory>
#include <chrono>
#include <utility>

#include "card.h"
#include "player.h"

// 【RAII 守卫】临时设置目标的 ignoreArmorNow（青釭剑无视防具）：
// 进入作用域时写入，离开作用域（正常返回 / 中途 return / 递归调用）时自动恢复原值，不会漏掉重置
class IgnoreArmorGuard {
public:
IgnoreArmorGuard(Player* p, bool enable) : target(p), prev(p ? p->ignoreArmorNow : false) {
if (target) target->ignoreArmorNow = enable;
}
~IgnoreArmorGuard() { if (target) target->ignoreArmorNow = prev; }
IgnoreArmorGuard(const IgnoreArmorGuard&) = delete;
IgnoreArmorGuard& operator=(const IgnoreArmorGuard&) = delete;
private:
Player* target;
bool prev;
};
// ==================== 全局牌池与概率计算辅助 ====================
// 从 self（AI）视角构建“尚未公开的牌池”：
// 初始153张实体牌堆 - 自己手牌 - 双方装备区 - 双方判定区 - 当前弃牌堆
// 注意：牌堆抽空时弃牌堆会洗回牌堆（discardPile 清空），这些牌会自动重新计入未知牌池。
// 多人版本：初始牌堆 - 自己手牌 - 所有角色的装备区（含坐骑）与判定区 - 当前弃牌堆
inline void buildUnknownPoolAll(Player* self, const std::vector<Player*>& all, const std::vector<Card>& discardPile,
                                const int cardNum[CARD_TYPE_COUNT],
                                int pool[CARD_TYPE_COUNT], int &poolTotal) {
    for (int i = 0; i < CARD_TYPE_COUNT; ++i) pool[i] = cardNum[i];
    // 自己手牌对 AI 是已知牌
    for (std::size_t i = 0; i < self->handCards.size(); ++i) pool[(int)self->handCards[i].type]--;
    // 所有角色装备区（武器 / 防具 / 进攻马 / 防御马）与判定区的牌都是明牌
    for (std::size_t k = 0; k < all.size(); ++k) {
        Player* p = all[k];
        if (p == NULL) continue;
        if (p->hasWeapon()) pool[p->weaponType()]--;
        if (p->hasArmor()) pool[p->armorType()]--;
        if (p->hasOffMount()) pool[p->offMountType()]--;
        if (p->hasDefMount()) pool[p->defMountType()]--;
        for (std::size_t i = 0; i < p->judgeArea.size(); ++i) pool[(int)physicalTypeOf(p->judgeArea[i])]--;
    }
    // 当前弃牌堆里的牌也是公开已知、暂时不可能在对手手中
    for (std::size_t i = 0; i < discardPile.size(); ++i) pool[(int)physicalTypeOf(discardPile[i])]--;
    poolTotal = 0;
    for (int i = 0; i < CARD_TYPE_COUNT; ++i) {
        if (pool[i] < 0) pool[i] = 0; // 理论上不会为负（真牌堆守恒），保底防止异常
        poolTotal += pool[i];
    }
}
// 兼容旧签名：只考虑 self 与 opp 两人
inline void buildUnknownPool(Player* self, Player* opp, const std::vector<Card>& discardPile,
                             const int cardNum[CARD_TYPE_COUNT],
                             int pool[CARD_TYPE_COUNT], int &poolTotal) {
    std::vector<Player*> all;
    all.push_back(self);
    if (opp != NULL) all.push_back(opp);
    buildUnknownPoolAll(self, all, discardPile, cardNum, pool, poolTotal);
}
// 从 self 视角构建"尚未公开的牌池"的【花色】分布（AI 决策【火攻】用）：
// 官方牌表总花色分布 - 自己手牌 - 双方装备区 - 双方判定区 - 当前弃牌堆
// 对手手牌属于未知牌池，不扣减
inline void buildUnknownPoolBySuitAll(Player* self, const std::vector<Player*>& all, const std::vector<Card>& discardPile,
                                      bool withMounts, int suitPool[4], int &poolTotal) {
    for (int i = 0; i < 4; ++i) suitPool[i] = 0;
    for (int i = 0; i < DECK_SIZE; ++i) suitPool[DECK[i].suit]++;
    if (withMounts) {
        for (int i = 0; i < MOUNT_DECK_SIZE; ++i) suitPool[MOUNT_DECK[i].suit]++;
    }
    for (std::size_t i = 0; i < self->handCards.size(); ++i) {
        int su = self->handCards[i].suit;
        if (su >= 0 && su < 4) suitPool[su]--;
    }
    for (std::size_t k = 0; k < all.size(); ++k) {
        Player* p = all[k];
        if (p == NULL) continue;
        if (p->hasWeapon() && p->weapon->suit >= 0) suitPool[p->weapon->suit]--;
        if (p->hasArmor() && p->armor->suit >= 0) suitPool[p->armor->suit]--;
        if (p->hasOffMount() && p->offMount->suit >= 0) suitPool[p->offMount->suit]--;
        if (p->hasDefMount() && p->defMount->suit >= 0) suitPool[p->defMount->suit]--;
        for (std::size_t i = 0; i < p->judgeArea.size(); ++i) {
            int su = p->judgeArea[i].suit;
            if (su >= 0 && su < 4) suitPool[su]--;
        }
    }
    for (std::size_t i = 0; i < discardPile.size(); ++i) {
        int su = discardPile[i].suit;
        if (su >= 0 && su < 4) suitPool[su]--;
    }
    poolTotal = 0;
    for (int i = 0; i < 4; ++i) {
        if (suitPool[i] < 0) suitPool[i] = 0;
        poolTotal += suitPool[i];
    }
}
inline void buildUnknownPoolBySuit(Player* self, Player* opp, const std::vector<Card>& discardPile,
                                   bool withMounts, int suitPool[4], int &poolTotal) {
    std::vector<Player*> all;
    all.push_back(self);
    if (opp != NULL) all.push_back(opp);
    buildUnknownPoolBySuitAll(self, all, discardPile, withMounts, suitPool, poolTotal);
}
// 无放回抽样：从 poolTotal 张牌（其中 targetCount 张目标牌）中抽 sampleCount 张，
// 至少抽到一张目标牌的概率
inline double hypergeomAtLeastOne(int poolTotal, int targetCount, int sampleCount) {
    if (sampleCount <= 0 || targetCount <= 0) return 0.0;
    if (targetCount >= poolTotal || sampleCount >= poolTotal) return 1.0;
    if (sampleCount > poolTotal - targetCount) return 1.0; // 必然至少抽到一张
    double pNone = 1.0;
    for (int i = 0; i < sampleCount; ++i) {
        pNone *= (double)(poolTotal - targetCount - i) / (double)(poolTotal - i);
    }
    if (pNone < 0) pNone = 0;
    return 1.0 - pNone;
}
// 组合数 C(n,k)，用于超几何分布精确计算（牌堆规模很小，long double 足够）
inline long double combSmall(int n, int k) {
    if (k < 0 || k > n) return 0.0L;
    if (k > n - k) k = n - k;
    long double r = 1.0L;
    for (int i = 1; i <= k; ++i) {
        r = r * (long double)(n - k + i) / (long double)i;
    }
    return r;
}
// 无放回抽样：从 poolTotal 张牌（其中 targetCount 张目标牌）中抽 sampleCount 张，
// 至少抽到 k 张目标牌的概率
inline double hypergeomAtLeastK(int poolTotal, int targetCount, int sampleCount, int k) {
    if (k <= 0) return 1.0;
    if (poolTotal <= 0 || sampleCount <= 0) return 0.0;
    if (sampleCount > poolTotal) sampleCount = poolTotal;
    if (targetCount > poolTotal) targetCount = poolTotal;
    if (k > targetCount || k > sampleCount) return 0.0;
    long double denom = combSmall(poolTotal, sampleCount);
    if (denom <= 0.0L) return 0.0;
    long double sum = 0.0L;
    int upper = std::min(targetCount, sampleCount);
    for (int i = k; i <= upper; ++i) {
        int other = sampleCount - i;
        if (other < 0 || other > poolTotal - targetCount) continue;
        sum += combSmall(targetCount, i) * combSmall(poolTotal - targetCount, other);
    }
    return (double)(sum / denom);
}
// ==================== AI 装备与手牌价值评估 ====================
// AI 评估一张武器对当前局面的价值（分数越高越值得装备）
inline int weaponScoreForAI(Player* self, Player* opp, CardType t) {
int shaCnt = self->countCard(CARD_SHA);
int score = weaponRank(t) * 10;
switch (t) {
case CARD_ZHUGE_LIANNU:
if (shaCnt >= 2) score += 25;
else if (shaCnt == 1) score += 5;
else score -= 25;              // 手里没杀时连弩几乎白板
// 本回合已经出过【杀】且手里还有杀：只有连弩能继续出，不能中途换掉
if (shaCnt > 0 && self->shaUsedCount >= 1) score += 60;
break;
case CARD_GUDING_DAO:
if (opp->handCards.empty()) score += 30;
else if (opp->handCards.size() == 1) score += 10;
if (opp->armorType() == CARD_BAIYIN_SHI) score -= 20; // 增伤会被白银狮子锁成1
break;
case CARD_GUANSHI_FU:
if (self->handCards.size() >= 3) score += 15;
break;
case CARD_QINGLONG_DAO:
if (shaCnt >= 2) score += 15;
if (opp->armorType() == CARD_RENWANG_DUN) score -= 15;
break;
case CARD_ZHANGBA_MAO:
if (self->handCards.size() >= 2 && shaCnt == 0) score += 20;
if (opp->armorType() == CARD_TENGJIA) score -= 20; // 丈八转化的是普通杀，打不动藤甲
break;
case CARD_HANBING_JIAN:
if (opp->hp >= 2 && opp->totalCards() >= 2) score += 20;
if (opp->hp <= 1) score -= 25; // 需要伤害收人头时寒冰剑没用
break;
case CARD_QINGGANG:
if (opp->hasArmor()) score += 30; // 无视对方防具
break;
case CARD_CIXIONG:
if (shaCnt >= 1 && opp->handCards.size() >= 2) score += 15;
break;
case CARD_ZHUQUE:
if (shaCnt >= 1) score += 10;
if (opp->armorType() == CARD_TENGJIA) score += 45; // 火杀破藤甲并额外+1伤害
break;
case CARD_QILIN:
if (opp->hasOffMount() || opp->hasDefMount()) score += 24; // 2v2：对面有坐骑，命中可射落（优先弃 +1 马）
else score += 5;                                           // 对面无坐骑时只有攻击范围优势
break;
case CARD_FANGTIAN:
score -= 10; // 1v1 没有多目标收益
break;
default: break;
}
return score;
}
// AI 评估一张防具对当前局面的价值
inline int armorScoreForAI(Player* self, Player* opp, CardType t) {
int score = armorRank(t) * 10;
bool qinggang = (opp->weaponType() == CARD_QINGGANG); // 青釭剑无视防具
switch (t) {
case CARD_RENWANG_DUN:
if (opp->weaponType() == CARD_ZHUGE_LIANNU) score += 15;
if (opp->weaponType() == CARD_ZHANGBA_MAO) score -= 15; // 丈八可出红杀
if (qinggang) score -= 30;
break;
case CARD_BAGUA_ZHEN:
if (opp->weaponType() == CARD_ZHUGE_LIANNU || opp->weaponType() == CARD_QINGLONG_DAO) score += 15;
if (qinggang) score -= 30;
break;
case CARD_BAIYIN_SHI:
if (opp->weaponType() == CARD_GUDING_DAO) score += 20; // 克制古锭刀增伤
if (self->hp < self->maxHp) score += 10;          // 日后换下还能回血
if (qinggang) score -= 30;
break;
case CARD_TENGJIA:
if (opp->weaponType() == CARD_ZHUQUE) score -= 35;      // 朱雀羽扇克藤甲
if (qinggang) score -= 30;
break;
default: break;
}
return score;
}
// AI 评估一匹坐骑的价值（进攻马 -1 / 防御马 +1）
inline int mountScoreForAI(Player* self, Player* opp, CardType t) {
(void)self;
int score = 50;
if (isOffMountCard(t)) {
score = 58; // 进攻马：能打到更远的敌人
if (opp != NULL && opp->hasDefMount()) score += 12; // 对手有 +1 马时更值
} else {
score = 52; // 防御马：让敌人更难打到自己
if (opp != NULL && opp->hasOffMount()) score += 8;
}
return score;
}
// 找到一张能对对手生效的【杀】下标；没有返回 -1
// 规则：仁王盾 → 黑杀无效；藤甲 → 普通杀无效（火杀伤害+1，雷杀可命中）；
// 青釭剑无视防具；朱雀羽扇可把普通杀改成火杀
inline int findEffectiveShaIndex(Player* self, Player* opp) {
bool ignoreArmor = (self->weaponType() == CARD_QINGGANG);
int fallback = -1;
for (std::size_t i = 0; i < self->handCards.size(); ++i) {
const Card& c = self->handCards[i];
if (c.type != CARD_SHA) continue;
if (ignoreArmor) return (int)i;
if (opp->armorType() == CARD_RENWANG_DUN && !c.red) continue;
if (opp->armorType() == CARD_TENGJIA) {
if (c.attr == ELEM_FIRE) return (int)i;
if (c.attr == ELEM_THUNDER) { if (fallback < 0) fallback = (int)i; continue; }
if (self->weaponType() == CARD_ZHUQUE) { if (fallback < 0) fallback = (int)i; continue; }
continue;
}
return (int)i;
}
return fallback;
}
inline bool aiHasEffectiveSha(Player* self, Player* opp) {
return findEffectiveShaIndex(self, opp) != -1;
}
// 对手装备【八卦阵】时，估算的实际闪避率（在已有手牌闪概率上再叠加 50% 判定）
inline int dodgeRateWithArmor(Player* opp, int pShan) {
    if (opp->armorType() == CARD_BAGUA_ZHEN) return pShan + (100 - pShan) / 2;
    return pShan;
}
// AI 眼中一张手牌的保留价值（越低越先被弃置 / 用于贯石斧、丈八蛇矛）
inline int cardKeepValue(Player* self, CardType t) {
    switch (t) {
    case CARD_TAO: return 100;
    case CARD_SHAN: return 90;
    case CARD_WUXIE: return 75;
    case CARD_SHA: return 60;
    case CARD_JIU: return 45;
    case CARD_WUZHONGSHENGYOU: return 40;
    case CARD_SHUNSHOU: return 38;
    case CARD_GUOHECHAIQIAO: return 36;
    case CARD_JU_DUEL: return 34;
    case CARD_NANMANRUQIN: return 32;
    case CARD_WANJIANQIFA: return 30;
    case CARD_LEBUSISHU: return 28;
    case CARD_BINGLIANGCUNDUAN: return 26;
    case CARD_SHANDIAN: return 20;
case CARD_WUGU: return 42;
case CARD_HUOGONG: return 36;
case CARD_JIEDAO: return 34;
case CARD_TAOYUAN: return 30;
case CARD_TIESUO: return 24;
    default:
        if (isWeaponCard(t)) {
            int cur = (self->hasWeapon()) ? weaponRank((CardType)self->weaponType()) : 0;
            return weaponRank(t) > cur ? 55 : 18;
        }
        if (isArmorCard(t)) {
            int cur = (self->hasArmor()) ? armorRank((CardType)self->armorType()) : 0;
            return armorRank(t) > cur ? 55 : 18;
        }
        if (isMountCard(t)) {
            bool has = isOffMountCard(t) ? self->hasOffMount() : self->hasDefMount();
            return has ? 18 : 50;
        }
        return 30;
    }
}
// AI 对“装备区某槽位上这张牌”的保留价值（0 武器 1 防具 2 进攻马 3 防御马）：
// 用于制衡是否换掉、奇袭/国色是否把装备区牌当成本时的统一评估。
inline int aiEquippedCardKeepValue(Player* self, int slot, const Card& c) {
switch (slot) {
case 0: return 30 + weaponRank(c.type) * 4; // 寒冰剑 34 ... 诸葛连弩 62
case 1:
if (c.type == CARD_BAIYIN_SHI) return (self != NULL && self->hp < self->maxHp) ? 22 : 42; // 受伤时换掉回血
if (c.type == CARD_TENGJIA) return 50;
if (c.type == CARD_RENWANG_DUN) return 52;
if (c.type == CARD_BAGUA_ZHEN) return 58;
return 45;
case 2: return 38; // 进攻马
case 3: return 42; // 防御马
default: return 45;
}
}
// 一张（虚拟）【杀】在当前局面下能否真正生效（仁王盾 / 藤甲 / 青釭剑 / 朱雀羽扇）
inline bool shaCardEffective(Player* self, Player* opp, const Card& vSha) {
if (self->weaponType() == CARD_QINGGANG) return true;
if (opp->armorType() == CARD_RENWANG_DUN && !vSha.red) return false;
if (opp->armorType() == CARD_TENGJIA) {
if (vSha.attr != ELEM_NONE) return true;
if (self->weaponType() == CARD_ZHUQUE) return true;
return false;
}
return true;
}
// AI 选一张可以当【杀】使用的牌（武圣：红色牌；龙胆：【闪】）；没有返回 -1
inline int aiPickConvertShaIndex(Player* self, Player* opp) {
if (self->general == NULL || self->general->convertTag().empty()) return -1;
int best = -1, bestVal = 100000;
for (std::size_t i = 0; i < self->handCards.size(); ++i) {
const Card& c = self->handCards[i];
if (c.type == CARD_SHA) continue;
if (!self->general->canActAsSha(c)) continue;
Card vSha(CARD_SHA, c.suit, c.point, ELEM_NONE);
if (!shaCardEffective(self, opp, vSha)) continue;
// 龙胆：把【闪】当【杀】时至少留一张【闪】防御（对手残血可斩杀时例外）
if (c.type == CARD_SHAN && self->countCard(CARD_SHAN) <= 1 && opp->hp > 2) continue;
int v = cardKeepValue(self, c.type);
if (v < bestVal) { bestVal = v; best = (int)i; }
}
return best;
}
// AI 评估拆/牵目标装备区某张牌的价值
inline int disruptScoreForAI(Player* thief, Player* target, CardType t, bool toThief) {
    int score = 50;
    switch (t) {
    case CARD_BAGUA_ZHEN: score = 90; break;
    case CARD_RENWANG_DUN: score = 85; break;
    case CARD_ZHUGE_LIANNU: score = target->handCards.empty() ? 75 : 95; break;
    case CARD_GUDING_DAO: score = 75; break;
    case CARD_QINGLONG_DAO: score = 70; break;
    case CARD_GUANSHI_FU: score = ((int)target->handCards.size() >= 2) ? 70 : 45; break;
    case CARD_ZHANGBA_MAO: score = 60; break;
    case CARD_HANBING_JIAN: score = 60; break;
case CARD_TENGJIA: score = 88; break;
case CARD_QINGGANG: score = 65; break;
case CARD_ZHUQUE: score = 60; break;
case CARD_CIXIONG: score = 55; break;
case CARD_QILIN: score = 55; break;
case CARD_FANGTIAN: score = 45; break;
    case CARD_BAIYIN_SHI:
        if (target->hp >= target->maxHp) score = 85;              // 满血时不触发回血
        else if (toThief && thief->hp < thief->maxHp) score = 40; // 牵来自己还能用
        else score = 10;                                          // 否则等于帮对手回 1 血
        break;
    default: break;
    }
    // 牵来能直接补强自己装备区时加分
    if (toThief) {
        if (isWeaponCard(t)) {
            int cur = (thief->hasWeapon()) ? weaponRank((CardType)thief->weaponType()) : 0;
            if (weaponRank(t) > cur) score += 25;
        } else if (isArmorCard(t)) {
            int cur = (thief->hasArmor()) ? armorRank((CardType)thief->armorType()) : 0;
            if (armorRank(t) > cur) score += 25;
        }
    }
    // 【AI 应对·枭姬】目标孙尚香失去装备区的牌会摸两张：拆/牵她的装备反而送牌，价值大幅下调
    if (target != NULL && target->general != NULL && target->general->hasXiaoji()) score -= 35;
    return score;
}
// AI 评估"拆/牵对手一张未知手牌"的价值（按牌型给分，与装备区同一量纲）
inline int handDisruptValue(Player* thief, Player* target, CardType t, bool toThief) {
    (void)thief; (void)target;
    int v = 50;
    switch (t) {
    case CARD_TAO: v = 95; break;
    case CARD_WUXIE: v = 80; break;
    case CARD_SHAN: v = 75; break;
    case CARD_JIU: v = 62; break;
    case CARD_SHA: v = 55; break;
    case CARD_SHUNSHOU: v = 58; break;
    case CARD_GUOHECHAIQIAO: v = 56; break;
    case CARD_WUZHONGSHENGYOU: v = 55; break;
    case CARD_JU_DUEL: v = 52; break;
    case CARD_NANMANRUQIN: v = 52; break;
    case CARD_WANJIANQIFA: v = 50; break;
    case CARD_HUOGONG: v = 50; break;
    case CARD_JIEDAO: v = 46; break;
    case CARD_WUGU: v = 45; break;
    case CARD_TAOYUAN: v = 40; break;
    case CARD_LEBUSISHU: v = 32; break;
    case CARD_BINGLIANGCUNDUAN: v = 30; break;
    case CARD_TIESUO: v = 28; break;
    case CARD_SHANDIAN: v = 25; break;
    default:
        if (isWeaponCard(t) || isArmorCard(t) || isMountCard(t)) v = 55;
        break;
    }
    if (toThief) v += 12; // 牵到自己手里还能用
    return v;
}
// AI 判断对目标使用拆/顺是否划算：对方只剩残血【白银狮子】时，拆掉反而帮其回血
inline bool aiWorthDisrupting(Player* target, bool toThief, Player* thief) {
    if (target == NULL || target->totalCards() == 0) return false;
    // 目标是我方队友（2v2）：只有其判定区存在【乐不思蜀】/【兵粮寸断】/【闪电】时才值得帮拆
    if (thief != NULL && thief != target && thief->team == target->team) {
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
