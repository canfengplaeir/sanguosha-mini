// ==================== AI 出牌阶段主循环与武将主动技能 AI 决策（v1.2.13 从 ai.cpp 拆出） ====================
// 包含：aiShouldDuel（决斗）、aiShouldKurou（苦肉）、aiPickZhihengCards（制衡）、aiPickQixiCard（奇袭）、aiPlayPhase（出牌阶段优先级主循环）。
#include "game.h"
#include "console.h"
#include "ai.h"
using namespace std;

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
    // 【明牌记牌】确知对手全部手牌且没有【杀】→ 决斗白赚 1 点伤害
    {
        int knownTotal = 0;
        int knownSha = knownOppCount(current, CARD_SHA, knownTotal, opponent);
        if (knownTotal > 0 && oppHand <= knownTotal && knownSha == 0) {
            cout << "AI 明牌(决斗)：已知 " << opponent->name << " 全部手牌中没有【杀】，决斗必胜。" << endl;
            return true;
        }
    }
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
// 应对【古锭刀】：对手装古锭刀时保留至少一张手牌，避免空手时被打伤害+1（陆逊【连营】失最后手牌即刻摸 1，不空手）
if (enemyHasWeapon(current, CARD_GUDING_DAO) && (int)current->handCards.size() <= 1
&& !(current->general != NULL && current->general->hasLianying())) {
// 例外：最后一张牌若足以斩杀，优先收人头
bool lethalSha = (opponent->hp <= 1) && aiHasEffectiveSha(current, opponent)
&& inShaRange(current, opponent)
&& (current->weaponType() == CARD_ZHUGE_LIANNU || current->shaUsedCount < shaLimitFor(current));
if (!lethalSha) {
cout << "AI 顾忌对手的【古锭刀】：保留最后一张手牌，避免空手被增伤。" << endl;
break;
}
}
// 优先级0：装备——按当前局势评估装备价值，穿上更强的武器/防具/坐骑
// 技能联动：白银狮子残血顶替回血、孙尚香枭姬顶替换牌、陆逊连营清手、诸葛连弩多杀保护（方天多人估值见 weaponScoreVsEnemies）
{
// 【2v2 AI 优化】装备价值按“对所有存活敌人分别评估取最高”计算（例如任意敌人有藤甲→朱雀更值、任意敌人有防具→青釭更值；方天画戟按存活敌人数估值）
int curWScore = (current->hasWeapon()) ? weaponScoreVsEnemies(current, (CardType)current->weaponType()) : 0;
int curAScore = (current->hasArmor()) ? armorScoreVsEnemies(current, (CardType)current->armorType()) : 0;
// 【诸葛连弩】多杀保护：手中还有 ≥2 张可用【杀】（含转化杀）且能打到敌人时，避免被普通武器轻易顶掉
int usableShaCount = current->countCard(CARD_SHA);
if (current->general != NULL) usableShaCount += (int)collectConvertSha(current).size();
bool liannuCanHit = false;
if (isMultiPlayerMode()) {
std::vector<Player*> foes = enemiesOf(current);
for (size_t k = 0; k < foes.size(); ++k) {
if (foes[k] != NULL && !foes[k]->isDead && inShaRange(current, foes[k]) && !kongchengBlocks(foes[k])) { liannuCanHit = true; break; }
}
} else {
liannuCanHit = (opponent != NULL && !opponent->isDead && inShaRange(current, opponent));
}
bool protectLiannu = (current->weaponType() == CARD_ZHUGE_LIANNU && usableShaCount >= 2 && liannuCanHit);
if (protectLiannu) curWScore += 70;
bool hasXiaoji = (current->general != NULL && current->general->hasXiaoji());
bool lianyingSingleEquip = (current->general != NULL && current->general->hasLianying()
&& current->handCards.size() == 1
&& (isWeaponCard(current->handCards[0].type) || isArmorCard(current->handCards[0].type) || isMountCard(current->handCards[0].type)));
int bestWi = -1, bestWScore = curWScore, bestAi = -1, bestAScore = curAScore;
// 【AI 适配】敌方有【突袭】（张辽）：手牌会被偷走，装备留在装备区更安全，装备评分整体上调
int tuxiBonus = aiEnemyHasTuxi(current) ? 15 : 0;
if (tuxiBonus > 0) cout << "AI 应对【突袭】：对手会偷手牌，优先把装备穿上。" << endl;
for (size_t i = 0; i < current->handCards.size(); ++i) {
CardType t = current->handCards[i].type;
if (isWeaponCard(t)) {
int s = weaponScoreVsEnemies(current, t) + tuxiBonus;
// 【孙尚香·枭姬】顶替已有武器可摸 2 张（不顶掉受保护的连弩多杀）
if (hasXiaoji && current->hasWeapon() && !protectLiannu) s += 24;
// 【陆逊·连营】手牌仅剩最后一张装备牌：装备上场立刻触发连营摸 1 张
if (lianyingSingleEquip) s += 25;
if (s > bestWScore) { bestWScore = s; bestWi = (int)i; }
} else if (isArmorCard(t)) {
int s = armorScoreVsEnemies(current, t) + tuxiBonus;
// 当前穿的是【白银狮子】：换下立刻回复 1 点体力（相当于一张【桃】），残血时更果断顶替回血
if (current->armorType() == CARD_BAIYIN_SHI && current->hp < current->maxHp) {
int healBonus = (current->hp <= 1) ? 55 : ((current->hp <= 2) ? 38 : 26);
s += healBonus;
}
// 【孙尚香·枭姬】顶替防具可摸 2 张；残血时不轻易卸掉关键保命防具（八卦/仁王/藤甲）
if (hasXiaoji && current->hasArmor()) {
bool keyDefense = (current->hp <= 1 && current->armorType() != CARD_BAIYIN_SHI);
if (!keyDefense) s += 24;
}
if (lianyingSingleEquip) s += 25;
if (s > bestAScore) { bestAScore = s; bestAi = (int)i; }
}
}
if (bestWi >= 0) { equipCard(current, bestWi); continue; }
if (bestAi >= 0) { equipCard(current, bestAi); continue; }
// 坐骑：空槽直接装备；已有同类坐骑时仅在评分高于当前坐骑时更换（枭姬顶替摸 2 / 连营清手摸 1 可触发换装）
int bestMi = -1, bestMScore = 0;
for (size_t i = 0; i < current->handCards.size(); ++i) {
CardType t = current->handCards[i].type;
if (!isMountCard(t)) continue;
int s = mountScoreVsEnemies(current, t) + tuxiBonus;
bool empty = isOffMountCard(t) ? !current->hasOffMount() : !current->hasDefMount();
int curMScore = 0;
if (!empty) {
CardType curMt = isOffMountCard(t) ? (CardType)current->offMountType() : (CardType)current->defMountType();
curMScore = mountScoreVsEnemies(current, curMt) + tuxiBonus;
}
if (hasXiaoji && !empty) s += 24; // 顶替已有坐骑触发【枭姬】摸 2 张
if (lianyingSingleEquip) s += 25; // 最后一张手牌装备坐骑触发【连营】摸 1 张
if (s > curMScore && s > bestMScore) { bestMScore = s; bestMi = (int)i; }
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
// 优先级2f：【火攻】——结合全局记牌器与明牌记忆：确知目标有同花色可弃牌时 100% 必中；
// 目标穿【藤甲】/已横置时更积极；自己可弃花色极单一且无明牌依据时减少盲目空放
if (current->findCard(CARD_HUOGONG) != -1) {
Player* hg = aiPickTarget(current, CARD_HUOGONG);
if (hg != NULL && !hg->handCards.empty()) {
int matched = 0, poolTotal = 0;
int knownSuit = aiHuogongKnownSuit(current, hg);
int pHuo = estimateHuogong(current, hg, matched, poolTotal);
int huoThreshold = (hg->hp <= 1) ? 35 : 50; // 目标残血可斩杀时更积极
bool ownSuit[4] = { false, false, false, false };
for (size_t k = 0; k < current->handCards.size(); ++k) {
const Card& c = current->handCards[k];
if (c.type == CARD_HUOGONG) continue;
if (c.suit >= 0 && c.suit < 4 && cardKeepValue(current, c.type) < 60) ownSuit[c.suit] = true;
}
int ownSuitKinds = 0;
for (int su = 0; su < 4; ++su) if (ownSuit[su]) ++ownSuitKinds;
bool lethalFire = (hg->hp <= 1) || (hg->hp <= 2 && hg->armorType() == CARD_TENGJIA);
if (knownSuit != -1) {
huoThreshold = 0;
cout << "AI 明牌(火攻)：已知 " << hg->name << " 手中有" << suitText(knownSuit)
<< "花色明牌且自己可弃同花色牌，火攻必中（100%）！" << endl;
} else {
// 【AI 优化】目标穿【藤甲】：【火攻】命中是 2 点火焰伤害（藤甲 +1），阈值下调更积极
if (hg->armorType() == CARD_TENGJIA) {
huoThreshold = max(10, huoThreshold - 20);
cout << "AI 应对【藤甲】：【火攻】命中将造成 2 点火焰伤害，阈值下调为 " << huoThreshold << "%。" << endl;
}
// 【铁索连环】目标已横置：属性伤害可传导给其他横置角色
if (hg->chained) huoThreshold = max(10, huoThreshold - 10);
// 手牌花色极单一（仅 0~1 种可弃花色）且没有明牌支撑：非压血斩杀时提高阈值，减少盲目空放
if (ownSuitKinds <= 1 && !lethalFire) {
huoThreshold += 20;
cout << "AI 决策(火攻)：自己可弃花色仅 " << ownSuitKinds << " 种且无明牌依据，降低盲目火攻（阈值 " << huoThreshold << "%）。" << endl;
}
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

// 优先级5：【酒杀】——由 aiTryJiuSha 综合有效杀（实杀/丈八/转化杀）、白银狮子锁伤、明牌闪、斩杀线、
// 方天多目标/铁索传导决策并执行连招（喝酒后立刻出杀，保证【酒】增伤用在本次【杀】上）
if (aiTryJiuSha(current, opponent, pShan, glR2)) continue;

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
