#include "game.h"
#include "console.h"
#include "ai.h"
using namespace std;

// ==================== 【杀】结算链路（v1.2.11 从 game_cards.cpp 拆出）====================
// 包含：shaStrike（流离/雌雄双股剑/贯石斧/青龙偃月刀/古锭刀/寒冰剑/麒麟弓/仁王盾/藤甲等）、
// 丈八蛇矛、转化杀（武圣/龙胆）、方天画戟多目标与【杀】的玩家/AI 使用入口。
// 【杀】命中结算：含全部武器/防具效果
// shaColor：0=黑色 1=红色 2=无色（丈八蛇矛一红一黑为无色杀，不受【仁王盾】影响）
// shaAttr：0普通 1火 2雷（【藤甲】/属性传导判定）
void Game::shaStrike(Player* current, Player* opponent, int shaColor, bool jiuBonus, int shaAttr, const Card* srcCard,
std::vector<Player*>* shaTargets) {
if (current != NULL && isInOwnPlayPhase(current)) current->usedShaThisTurn = true; // 【吕蒙·克己】：仅在自己出牌阶段内使用【杀】置位
if (current != NULL && opponent != NULL) recordPublicAction(current, opponent, -4); // 公开对目标使用【杀】
// ==================== 【大乔·流离】：成为【杀】的目标时，可弃置一张牌将【杀】转移给攻击范围内的另一名角色 ====================
// 同一张【杀】已指定的目标集合（主目标 + 方天画戟额外目标 + 之前流离得到的新目标）：
// 官方 FAQ：流离的转移目标必须是“除使用者外，不是此【杀】目标”的角色，不能转移给已被同一张【杀】指定的角色
std::vector<Player*> designated;
if (shaTargets != NULL) designated = *shaTargets;
bool opponentListed = false;
for (size_t k = 0; k < designated.size(); ++k) if (designated[k] == opponent) { opponentListed = true; break; }
if (!opponentListed && opponent != NULL) designated.push_back(opponent);
int liuliGuard = 0;
while (opponent != NULL && !opponent->isDead && opponent->general != NULL
&& opponent->general->hasLiuli() && current != NULL && !current->isDead && liuliGuard++ < 4) {
int eqCnt = (opponent->hasWeapon() ? 1 : 0) + (opponent->hasArmor() ? 1 : 0)
+ (opponent->hasOffMount() ? 1 : 0) + (opponent->hasDefMount() ? 1 : 0);
int hs = (int)opponent->handCards.size();
if (hs + eqCnt == 0) break; // 无牌可弃，无法发动【流离】
// 【官方 FAQ】若弃置的是装备区里的武器牌，可转移目标须按“弃置武器后”的攻击范围计算（无武器默认范围 1）。
// 因此先按“某张弃牌 r 弃置后仍可转移给哪些角色”计算合法目标，再选牌/选目标，
// 避免先按原武器范围选目标、再弃武器造成越范围转移的非法结算。
auto liuliTargetsAfter = [&](int r) -> vector<Player*> {
bool discardsWeapon = (opponent->hasWeapon() && r == equipZoneIndex(opponent, 0));
bool discardsOffMount = (opponent->hasOffMount() && r == equipZoneIndex(opponent, 2));
int range = discardsWeapon ? 1 : attackRange(opponent);
vector<Player*> ts;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == NULL || q->isDead || q == opponent || q == current) continue;
bool alreadyTarget = false;
for (size_t k = 0; k < designated.size(); ++k) {
if (designated[k] == q) { alreadyTarget = true; break; }
}
if (alreadyTarget) continue; // 同一张【杀】已指定的其他目标不能成为流离的转移目标
if (kongchengBlocks(q)) continue;
int dist = distanceBetween(opponent, q);
if (discardsOffMount) {
dist = seatDistance(opponent, q);
if (opponent->general != NULL) dist += opponent->general->distMod();
dist += opponent->distMod + q->defDistMod;
if (q->hasDefMount()) dist += 1;
if (mode != NULL) dist += mode->distanceBonus();
if (dist < 1) dist = 1;
}
if (dist <= range) ts.push_back(q);
}
return ts;
};
const char* liuliEqName[4] = { "武器", "防具", "进攻马", "防御马" };
std::optional<Card>* liuliSlots[4] = { &opponent->weapon, &opponent->armor, &opponent->offMount, &opponent->defMount };
if (opponent->isAI) {
// 遍历 (弃牌 r, 敌方目标 dest) 组合：代价最低优先，其次目标体力最低
int bestR = -1, bestVal = 100000;
Player* dest = NULL;
int r = 0;
for (int i = 0; i < hs; ++i, ++r) {
vector<Player*> ts = liuliTargetsAfter(r);
Player* bestDest = NULL;
for (size_t k = 0; k < ts.size(); ++k) {
if (aiIsAlly(opponent, ts[k])) continue;
if (bestDest == NULL || ts[k]->hp < bestDest->hp) bestDest = ts[k];
}
if (bestDest == NULL) continue;
int v = aiKeepValue(opponent, opponent->handCards[i].type);
if (v < bestVal || (v == bestVal && dest != NULL && bestDest->hp < dest->hp)) {
bestVal = v; bestR = r; dest = bestDest;
}
}
int equipCost[4] = { 50, 65, 35, 40 };
for (int k = 0; k < 4; ++k) {
if (!liuliSlots[k]->has_value()) continue;
vector<Player*> ts = liuliTargetsAfter(r);
Player* bestDest = NULL;
for (size_t j = 0; j < ts.size(); ++j) {
if (aiIsAlly(opponent, ts[j])) continue;
if (bestDest == NULL || ts[j]->hp < bestDest->hp) bestDest = ts[j];
}
if (bestDest != NULL) {
int v = equipCost[k];
if (v < bestVal || (v == bestVal && dest != NULL && bestDest->hp < dest->hp)) {
bestVal = v; bestR = r; dest = bestDest;
}
}
++r;
}
if (bestR == -1) {
cout << "AI 决策(流离)：" << opponent->name << " 攻击范围内没有可转移的其他目标，不发动。" << endl;
break;
}
if (bestVal > 70) {
cout << "AI 决策(流离)：可弃牌代价过高（" << bestVal << " 分），不发动，正常应对【杀】。" << endl;
break;
}
cout << "AI 决策(流离)：弃置一张牌，把 " << current->name << " 的【杀】转移给 " << dest->name
<< "（弃牌代价 " << bestVal << " 分）。" << endl;
discardOwnCardAt(opponent, bestR);
Player* old = opponent;
opponent = dest;
designated.push_back(dest);
if (shaTargets != NULL) shaTargets->push_back(dest);
cout << "  " << old->name << " 发动【流离】，将【杀】转移给 " << opponent->name << "！" << endl;
continue;
}
// 玩家：是否发动、弃哪张牌、转移给谁由玩家自行选择（先弃牌，再按弃牌后的攻击范围选目标）
if (!confirm(opponent, "是否发动【流离】（弃置一张牌，将此【杀】转移给你攻击范围内的另一名角色）?")) {
cout << "  " << opponent->name << " 放弃发动【流离】。" << endl;
break;
}
vector<int> optR; vector<string> optLabel;
int rr = 0;
for (int i = 0; i < hs; ++i, ++rr) {
if (liuliTargetsAfter(rr).empty()) continue;
optR.push_back(rr);
optLabel.push_back("手牌 " + cardLabel(opponent->handCards[i]));
}
for (int k = 0; k < 4; ++k) {
if (!liuliSlots[k]->has_value()) continue;
if (!liuliTargetsAfter(rr).empty()) {
optR.push_back(rr);
optLabel.push_back(string(liuliEqName[k]) + " " + cardLabel(**liuliSlots[k]));
}
++rr;
}
if (optR.empty()) {
cout << "  " << opponent->name << " 弃置任意一张牌后都没有可转移的目标，无法发动【流离】。" << endl;
break;
}
cout << "  【流离】请选择要弃置的牌（只列出弃置后仍有可转移目标的牌）:" << endl;
for (size_t i = 0; i < optLabel.size(); ++i) cout << "   " << (i + 1) << ". " << optLabel[i] << endl;
cout << "   0. 取消发动" << endl << "  输入: ";
int cc = 0; bool ceof = false;
if (!menuReadChoice(0, (int)optR.size(), cc, ceof) || cc == 0) {
cout << "  " << opponent->name << " 取消发动【流离】（未弃牌）。" << endl;
break;
}
discardOwnCardAt(opponent, optR[cc - 1]);
vector<Player*> tCands = liuliTargetsAfter(-1); // 已弃牌：按当前实际攻击范围计算
if (tCands.empty()) { // 理论不可达（上面已按弃牌后目标过滤），防御性检查
cout << "  【流离】弃牌后没有可转移的目标，【流离】不生效。" << endl;
break;
}
Player* dest = NULL;
if (tCands.size() == 1) {
dest = tCands[0];
cout << "  【流离】只有一名可转移的目标，自动选择 " << dest->name << "。" << endl;
} else {
cout << "  【流离】请选择要转移给的目标:" << endl;
for (size_t i = 0; i < tCands.size(); ++i) {
Player* q = tCands[i];
cout << "   " << (i + 1) << ". " << q->seat << "号位 " << q->name
<< campTag(opponent, q) << " 体力 " << q->hp << "/" << q->maxHp
<< "  手牌 " << q->handCards.size() << " 张" << endl;
}
cout << "   0. 取消发动" << endl << "  输入: ";
int ch = 0; bool eof = false;
// 注意：此时弃牌代价已支付；取消只取消转移？官方不允许“弃牌不转移”，因此不再提供取消：
// 为保持结算一致，若跳转丢弃则视为选择第一个目标（不会出现非法状态）
if (!menuReadChoice(1, (int)tCands.size(), ch, eof)) ch = 1;
dest = tCands[ch - 1];
}
Player* old = opponent;
opponent = dest;
designated.push_back(dest);
if (shaTargets != NULL) shaTargets->push_back(dest);
cout << "  " << old->name << " 发动【流离】，将【杀】转移给 " << opponent->name << "！" << endl;
}
// 【空城】锁定技：没有手牌的角色不能成为【杀】的目标（此【杀】无效，进入弃牌堆）
if (kongchengBlocks(opponent)) {
cout << "  " << opponent->name << " 处于【空城】状态（没有手牌），不能成为【杀】的目标，此【杀】无效。" << endl;
return;
}
int needShan = shaResponseNeed(current); // 【无双】：需两张【闪】才能抵消
bool ignoreArmor = (current->weaponType() == CARD_QINGGANG);
if (ignoreArmor && opponent->hasArmor()) {
cout << "  【青釭剑】无视 " << opponent->name << " 的防具"
<< cardLabel(*opponent->armor) << "！" << endl;
}
IgnoreArmorGuard armorGuard(opponent, ignoreArmor); // RAII：离开 shaStrike 任意路径自动恢复
// 【雌雄双股剑】：指定目标后，目标选择弃一张手牌，或令使用者摸一张牌
if (current->weaponType() == CARD_CIXIONG && !opponent->handCards.empty()) {
bool discarded = false;
if (opponent->isAI) {
int lowIdx = -1, lowVal = 100000;
for (size_t i = 0; i < opponent->handCards.size(); ++i) {
int v = cardKeepValue(opponent, opponent->handCards[i].type);
if (v < lowVal) { lowVal = v; lowIdx = (int)i; }
}
if (lowIdx != -1 && lowVal < 60) {
cout << "  " << opponent->name << " 因【雌雄双股剑】弃置"
<< cardLabel(opponent->handCards[lowIdx]) << "。" << endl;
opponent->takeHandCardAt(lowIdx, true);
discarded = true;
}
} else {
vector<int> all;
for (size_t i = 0; i < opponent->handCards.size(); ++i) all.push_back((int)i);
int idx = playerPickHandCard(opponent, all,
"  【雌雄双股剑】生效：请选择要弃置的一张手牌（输入 0 则令对方摸一张牌）:", true);
if (idx != -1) {
cout << "  " << opponent->name << " 弃置" << cardLabel(opponent->handCards[idx]) << "。" << endl;
opponent->takeHandCardAt(idx, true);
discarded = true;
}
}
if (!discarded) {
cout << "  " << opponent->name << " 不弃牌，" << current->name << " 摸一张牌。" << endl;
current->draw(1);
}
}
// 武将技能（铁骑 / 烈弓）：可能令此【杀】不可被【闪】响应
bool unrespondable = false;
if (current->general != NULL) {
unrespondable = current->general->onShaTargeted(current, opponent, this);
}
// 【规则修复】防具“直接无效”的判定必须在询问【闪】之前：
// 仁王盾（黑杀无效）/ 藤甲（普通杀无效）→ 此【杀】直接无效，对方无需也不能出【闪】，
// 也不触发【贯石斧】/【青龙偃月刀】（官方 FAQ 明确：对仁王盾黑杀发动烈弓仍无效、对方不可出闪）
bool armorBlocks = !ignoreArmor
&& ((opponent->armorType() == CARD_RENWANG_DUN && shaColor == 0)
|| (opponent->armorType() == CARD_TENGJIA && shaAttr == ELEM_NONE));
if (armorBlocks) {
if (opponent->armorType() == CARD_RENWANG_DUN) cout << "  【仁王盾】使黑色的【杀】无效！" << endl;
else cout << "  【藤甲】使普通【杀】无效！（只有火【杀】/雷【杀】能造成伤害）" << endl;
return; // armorGuard 析构时自动恢复 ignoreArmorNow
}
bool dodged = false;
if (unrespondable) {
cout << "  " << opponent->name << " 无法响应此【杀】。" << endl;
} else {
if (needShan > 1) {
cout << "  【无双】" << current->name << " 使用的【杀】需两张【闪】才能抵消！" << endl;
}
dodged = opponent->respondWithCard(CARD_SHAN, needShan);
}
// 【贯石斧】：被【闪】抵消后，弃置两张牌（手牌或装备区里的牌）强制命中
if (dodged && current->weaponType() == CARD_GUANSHI_FU && totalDiscardable(current) >= 2) {
bool use = false;
if (current->isAI) {
// AI 评估：可弃牌 = 手牌里保留价值 < 60 的牌 + 防具区牌（贯石斧本身不能当费用弃掉）
int expendable = 0;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (cardKeepValue(current, current->handCards[i].type) < 60) ++expendable;
}
if (current->hasArmor() && current->armorType() != CARD_BAIYIN_SHI) ++expendable;
if (opponent->hp <= 1) {
use = true;
cout << "AI 决策(贯石斧)：足以斩杀，发动强制命中。" << endl;
} else if (expendable >= 2) {
use = true;
cout << "AI 决策(贯石斧)：有足够可弃的牌，发动强制命中。" << endl;
} else {
use = false;
cout << "AI 决策(贯石斧)：手牌/装备较关键，放弃发动。" << endl;
}
} else {
use = confirm(current, "是否弃置两张牌（手牌或装备区里的牌）发动【贯石斧】强制命中?");
}
if (use) {
bool activated = true;
if (current->isAI) {
vector<pair<int, int> > ranked; // second: >=0 手牌下标；-1 防具；-2 进攻马；-3 防御马
for (size_t i = 0; i < current->handCards.size(); ++i) {
ranked.push_back(make_pair(cardKeepValue(current, current->handCards[i].type), (int)i));
}
if (current->hasArmor()) {
ranked.push_back(make_pair(armorScoreForAI(current, opponent, (CardType)current->armorType()) - 25, -1));
}
if (current->hasOffMount()) ranked.push_back(make_pair(35, -2));
if (current->hasDefMount()) ranked.push_back(make_pair(40, -3));
sort(ranked.begin(), ranked.end());
if (ranked.size() < 2) {
activated = false;
cout << "  AI 没有两张可弃的牌，取消发动。" << endl;
} else {
vector<int> handPicks;
bool armorPicked = false, offPicked = false, defPicked = false;
for (int k = 0; k < 2; ++k) {
int id = ranked[k].second;
if (id >= 0) handPicks.push_back(id);
else if (id == -1) armorPicked = true;
else if (id == -2) offPicked = true;
else if (id == -3) defPicked = true;
}
cout << "  " << current->name << " 发动【贯石斧】，强制命中！" << endl;
sort(handPicks.rbegin(), handPicks.rend());
for (size_t k = 0; k < handPicks.size(); ++k) discardOwnCardAt(current, handPicks[k]);
if (armorPicked) discardOwnCardAt(current, equipZoneIndex(current, 1));
if (offPicked) discardOwnCardAt(current, equipZoneIndex(current, 2));
if (defPicked) discardOwnCardAt(current, equipZoneIndex(current, 3));
dodged = false;
}
} else {
// 玩家自行从“手牌 + 防具区”选择两张要弃置的牌：
// 【修复】先把两张牌都选齐，再统一弃置——中途取消不会有牌被提前扔进弃牌堆
vector<int> handPicks;
bool armorPicked = false;
bool offMountPicked = false;
bool defMountPicked = false;
int chosen = 0;
while (chosen < 2) {
vector<int> avail; // >=0 手牌下标；-3 防具区
for (size_t i = 0; i < current->handCards.size(); ++i) {
bool already = false;
for (size_t q = 0; q < handPicks.size(); ++q) if (handPicks[q] == (int)i) already = true;
if (!already) avail.push_back((int)i);
}
if (current->hasArmor() && !armorPicked) avail.push_back(-3);
if (current->hasOffMount() && !offMountPicked) avail.push_back(-4);
if (current->hasDefMount() && !defMountPicked) avail.push_back(-5);
cout << "【贯石斧】请选择第 " << (chosen + 1) << "/2 张要弃置的牌:" << endl;
for (size_t k = 0; k < avail.size(); ++k) {
int r = avail[k];
if (r >= 0) cout << "   " << (k + 1) << ". 手牌 " << cardLabel(current->handCards[r]) << endl;
else if (r == -3) cout << "   " << (k + 1) << ". 防具区的 " << cardLabel(*current->armor) << endl;
else if (r == -4) cout << "   " << (k + 1) << ". 进攻马 " << cardLabel(*current->offMount) << endl;
else cout << "   " << (k + 1) << ". 防御马 " << cardLabel(*current->defMount) << endl;
}
cout << "   0. 取消发动（不会弃置任何牌）" << endl;
cout << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, (int)avail.size(), c, eof) || c == 0) {
activated = false;
break;
}
int r = avail[c - 1];
if (r == -3) armorPicked = true;
else if (r == -4) offMountPicked = true;
else if (r == -5) defMountPicked = true;
else handPicks.push_back(r);
++chosen;
}
if (activated) {
cout << "  " << current->name << " 发动【贯石斧】，强制命中！" << endl;
sort(handPicks.rbegin(), handPicks.rend()); // 从大到小删除，避免下标偏移
for (size_t k = 0; k < handPicks.size(); ++k) {
Card dc = current->takeHandCardAt(handPicks[k], true);
cout << "  弃置了" << cardLabel(dc) << endl;
}
if (armorPicked) discardOwnCardAt(current, equipZoneIndex(current, 1));
if (offMountPicked) discardOwnCardAt(current, equipZoneIndex(current, 2));
if (defMountPicked) discardOwnCardAt(current, equipZoneIndex(current, 3));
dodged = false;
} else {
cout << "  " << current->name << " 放弃发动【贯石斧】，未弃置任何牌。" << endl;
}
}
}
}
// 【青龙偃月刀】：被【闪】抵消后可立刻再使用一张【杀】追击同一目标
// （官方 FAQ：可以发动武将技能把牌当【杀】，如【武圣】红色牌/装备区红色牌、【龙胆】【闪】当【杀】；
//  追击的【杀】不继承【酒】增伤、不计入本回合【杀】次数；对方有【仁王盾】/【藤甲】时只列出能生效的牌）
if (dodged && current->weaponType() == CARD_QINGLONG_DAO && !kongchengBlocks(opponent)) {
int hsNow = (int)current->handCards.size();
auto qinglongUsable = [&](int r, Card& out, bool& converted) -> bool {
if (!ownCardAt(current, r, out)) return false;
converted = false;
int color = out.red ? 1 : 0;
int attr = out.attr;
if (out.type != CARD_SHA) {
if (current->general == NULL || !current->general->canActAsSha(out)) return false;
if (r >= hsNow && !current->general->canConvertFromEquip()) return false;
converted = true;
attr = ELEM_NONE; // 转化【杀】为普通杀（颜色取原牌）
}
if (opponent->armorType() == CARD_RENWANG_DUN && color == 0) return false;
if (opponent->armorType() == CARD_TENGJIA && attr == ELEM_NONE) return false;
return true;
};
vector<int> qOpts;
for (int r = 0; r < ownCardCount(current); ++r) {
Card qc; bool conv = false;
if (qinglongUsable(r, qc, conv)) qOpts.push_back(r);
}
if (!qOpts.empty()) {
int si = -1;
if (current->isAI) {
int bestVal = 100000;
for (size_t k = 0; k < qOpts.size(); ++k) {
int r = qOpts[k];
Card qc; bool conv = false;
qinglongUsable(r, qc, conv);
// 龙胆：把【闪】当【杀】追击时至少留一张【闪】防御（对手残血可斩杀时例外）
if (conv && qc.type == CARD_SHAN && current->countCard(CARD_SHAN) <= 1 && opponent->hp > 2) continue;
int v = (r < hsNow) ? cardKeepValue(current, qc.type) : 45;
if (v < bestVal) { bestVal = v; si = r; }
}
} else {
bool again = confirm(current, "是否发动【青龙偃月刀】继续出【杀】?");
if (again) {
cout << "  【青龙偃月刀】请选择要继续使用的【杀】:" << endl;
for (size_t k = 0; k < qOpts.size(); ++k) {
Card qc; bool conv = false;
qinglongUsable(qOpts[k], qc, conv);
cout << "   " << (k + 1) << ". " << cardLabel(qc);
if (conv) cout << " ← 【" << current->general->convertTag() << "】转化";
if (qOpts[k] >= hsNow) cout << "（装备区）";
cout << endl;
}
cout << "   0. 不发动" << endl << "  输入: ";
int pick = 0; bool qeof = false;
if (menuReadChoice(0, (int)qOpts.size(), pick, qeof) && pick > 0) si = qOpts[pick - 1];
}
}
if (si != -1) {
Card qc; bool conv = false;
qinglongUsable(si, qc, conv);
if (si < hsNow) current->takeHandCardAt(si, true);
else takeOwnCardAt(current, si, true, false);
cout << current->name << " 发动【青龙偃月刀】";
if (conv) cout << "发动【" << current->general->convertTag() << "】，将" << cardLabel(qc) << " 当【杀】";
cout << "，再次对 " << opponent->name << " 使用了【杀】！" << endl;
shaStrike(current, opponent, qc.red ? 1 : 0, false, conv ? ELEM_NONE : qc.attr, &qc);
return; // armorGuard 析构时自动恢复 ignoreArmorNow
}
cout << "  " << current->name << " 放弃发动【青龙偃月刀】。" << endl;
}
}
if (dodged) {
cout << "  " << opponent->name << " 闪避了【杀】。" << endl;
return;
}
int dmg = 1 + (jiuBonus ? 1 : 0); // 【藤甲】受到火焰伤害+1 已统一移入 Player::takeDamage（覆盖火杀/火攻/铁索传导）
// 【许褚·裸衣】：本回合【杀】造成的伤害+1（与【酒】叠加）
if (current->luoyiActive && current->general != NULL && current->general->isLuoyi()) {
dmg += 1;
cout << "  【裸衣】" << current->name << " 本回合【杀】造成的伤害+1！" << endl;
}
// 【古锭刀】：目标无手牌时伤害+1
if (current->weaponType() == CARD_GUDING_DAO && opponent->handCards.empty()) {
cout << "  【古锭刀】目标没有手牌，伤害+1！" << endl;
dmg += 1;
}
// 【寒冰剑】：防止此伤害，改为依次弃置目标至多两张牌（官方 FAQ：仅限手牌或装备区，不能弃置判定区；不触发受伤技能）
if (current->weaponType() == CARD_HANBING_JIAN && ownCardCount(opponent) >= 1) {
// 应对【白银狮子】：实际伤害会被锁1，斩杀线按1点计算
int realDmg = (!ignoreArmor && opponent->armorType() == CARD_BAIYIN_SHI && dmg > 1) ? 1 : dmg;
bool use = current->isAI ? aiShouldUseHanbing(current, opponent, realDmg)
: confirm(current, "是否发动【寒冰剑】改为弃置对方两张牌?");
if (use) {
cout << "  【寒冰剑】放弃伤害，改为弃置 " << opponent->name << " 两张牌！" << endl;
for (int k = 0; k < 2; ++k) {
if (ownCardCount(opponent) == 0) break;
int pick = -1;
if (current->isAI) {
pick = aiPickTargetZone(opponent, false, current, false);
} else {
pick = playerPickTargetZone(opponent, "  【寒冰剑】请选择要弃置对手的哪一张牌:", false);
}
if (pick == -1 || !takeCardByIndex(opponent, pick, false, NULL)) break;
}
return;
}
}
// 【麒麟弓】：对目标造成伤害时，可以弃置其装备区里的一匹坐骑（2v2 牌堆含坐骑）
if (current->weaponType() == CARD_QILIN) {
if (!opponent->hasOffMount() && !opponent->hasDefMount()) {
cout << "  【麒麟弓】目标没有装备坐骑，无额外效果。" << endl;
} else {
int zone = -1;
if (current->isAI) {
zone = opponent->hasDefMount() ? 3 : 2; // AI 优先弃掉对方的 +1 马
cout << "  AI 发动【麒麟弓】，弃置 " << opponent->name << " 的坐骑。" << endl;
} else {
cout << "  【麒麟弓】请选择要弃置的坐骑: ";
if (opponent->hasOffMount()) cout << "1.进攻马 " << cardLabel(*opponent->offMount) << "  ";
if (opponent->hasDefMount()) cout << "2.防御马 " << cardLabel(*opponent->defMount) << "  ";
cout << "0.不发动" << endl << "  输入: ";
int zc = 0; bool zeof = false;
if (menuReadChoice(0, 2, zc, zeof)) {
if (zc == 1 && opponent->hasOffMount()) zone = 2;
else if (zc == 2 && opponent->hasDefMount()) zone = 3;
}
}
if (zone >= 0) {
int zi = equipZoneIndex(opponent, zone);
if (zi >= 0) takeCardByIndex(opponent, zi, false, NULL);
}
}
}
// 【曹操·奸雄】记录造成本次伤害的实体牌（NULL 表示虚拟杀/无来源牌）；离开作用域自动恢复旧上下文
if (srcCard != NULL) {
DamageContextGuard dcg(this, current, *srcCard);
opponent->takeDamage(dmg, shaAttr);
} else {
DamageContextGuard dcg(this, current);
opponent->takeDamage(dmg, shaAttr);
}
}

 // armorGuard 析构：恢复 ignoreArmorNow
// 【丈八蛇矛】：两张手牌当【杀】，花色由这两张牌决定，并可触发【酒】增伤
void Game::useZhangba(Player* current, Player* opponent) {
if (current->weaponType() != CARD_ZHANGBA_MAO) { cout << "未装备【丈八蛇矛】！" << endl; return; }
if ((int)current->handCards.size() < 2) { cout << "手牌不足两张，无法发动【丈八蛇矛】！" << endl; return; }
if (current->shaUsedCount >= shaLimitFor(current)) { cout << "本回合【杀】次数已用完！" << endl; return; }
if (!inShaRange(current, opponent)) {
cout << "  " << current->name << " 与 " << opponent->name << " 的距离为 "
<< distanceBetween(current, opponent) << "，大于攻击范围 " << attackRange(current)
<< "，无法使用【杀】。" << endl;
return;
}
int i1 = 0, i2 = 1;
if (current->isAI) {
// AI 选保留价值最低的两张牌当【杀】，避免把桃/闪/无懈白白消耗掉
vector<pair<int, int> > ranked;
for (size_t i = 0; i < current->handCards.size(); ++i) {
ranked.push_back(make_pair(cardKeepValue(current, current->handCards[i].type), (int)i));
}
sort(ranked.begin(), ranked.end());
i1 = ranked[0].second;
i2 = ranked[1].second;
// 应对【仁王盾】：若选中的两张都是黑牌，尝试换入一张红牌，保证这张【杀】可视为红色
if (opponent->armorType() == CARD_RENWANG_DUN
&& !current->handCards[i1].red && !current->handCards[i2].red) {
for (size_t k = 2; k < ranked.size(); ++k) {
int cand = ranked[k].second;
if (current->handCards[cand].red) { i2 = cand; break; }
}
}
if (i1 > i2) swap(i1, i2);
} else {
// 玩家自行选择要当【杀】使用的两张手牌，可取消
int f = -1, s2 = -1;
if (!playerPickTwoHandCards(current, "【丈八蛇矛】", f, s2)) {
cout << "  取消发动【丈八蛇矛】。" << endl;
return;
}
i1 = f; i2 = s2;
if (i1 > i2) swap(i1, i2);
}
Card a = current->handCards[i1], b = current->handCards[i2];
// 【规则修复】官方花色规则：两张红牌 = 红色【杀】；两张黑牌 = 黑色【杀】；一红一黑 = 无色【杀】
// （无色【杀】仍属普通【杀】会被【藤甲】挡下，但不受【仁王盾】“黑色【杀】无效”影响）
int shaColor;
const char* colorName;
if (a.red && b.red) { shaColor = 1; colorName = "红色"; }
else if (!a.red && !b.red) { shaColor = 0; colorName = "黑色"; }
else { shaColor = 2; colorName = "无色"; }
if (shaColor == 2) cout << "  两张牌一红一黑，视为无色【杀】（不受【仁王盾】影响）" << endl;
cout << current->name << " 将" << cardLabel(a) << "(" << (a.red ? "红" : "黑") << ")"
<< cardLabel(b) << "(" << (b.red ? "红" : "黑") << ") 当" << colorName
<< "【杀】使用！" << endl;
// 先删下标大的，再删下标小的，避免删除后下标偏移
current->takeHandCardAt(i2, true);
current->takeHandCardAt(i1, true);
current->shaUsedCount++;
// 【酒】只强化本回合打出的下一张【杀】，丈八转化的【杀】同样生效，出杀即消耗
bool jiuBonus = current->isJiuActive;
if (jiuBonus) current->isJiuActive = false;
shaStrike(current, opponent, shaColor, jiuBonus, ELEM_NONE); // 丈八转化的【杀】为普通属性
}

// 收集可以把牌当【杀】使用的牌（r 编号：手牌或装备区；武将技能：武圣 / 龙胆）
vector<int> Game::collectConvertSha(Player* p) {
vector<int> rs;
if (p == NULL || p->general == NULL) return rs;
for (size_t i = 0; i < p->handCards.size(); ++i) {
const Card& c = p->handCards[i];
if (c.type == CARD_SHA) continue;
if (p->general->canActAsSha(c)) rs.push_back((int)i);
}
// 官方 FAQ：关羽【武圣】可以用装备区里的红色牌当【杀】
if (p->general->canConvertFromEquip()) {
int n = ownCardCount(p);
for (int r = (int)p->handCards.size(); r < n; ++r) {
Card c;
if (!ownCardAt(p, r, c)) continue;
if (c.type == CARD_SHA) continue;
if (p->general->canActAsSha(c)) rs.push_back(r);
}
}
return rs;
}

// 以指定自己的牌（r 编号：手牌或装备区；如【武圣】）当【杀】使用（转化杀：颜色取原牌，属性为普通）
void Game::useShaWithCard(Player* current, Player* opponent, int r, const string& skillTag) {
if (current == NULL || opponent == NULL) return;
if (!canUseShaCount(current)) { cout << "本回合【杀】次数已用完！" << endl; return; }
Card shaCard;
if (!ownCardAt(current, r, shaCard)) { cout << "  无效的牌，无法当【杀】使用。" << endl; return; }
if (kongchengBlocks(opponent)) {
cout << "  " << opponent->name << " 处于【空城】状态，不能成为【杀】的目标。" << endl;
return;
}
bool usingWeapon = (current->hasWeapon() && r == (int)current->handCards.size());
int range = attackRangeIfUseOwnCard(current, r);
if (distanceBetween(current, opponent) > range) {
cout << "  " << current->name << " 与 " << opponent->name << " 的距离为 "
<< distanceBetween(current, opponent) << "，大于攻击范围 " << range
<< (usingWeapon ? "（用掉的武器本身不计入攻击范围）" : "") << "，无法使用【杀】。" << endl;
return;
}
bool redSha = shaCard.red;
int shaAttr = ELEM_NONE;
// 用掉的若是武器本身（如【朱雀羽扇】），离场后不再提供武器效果，不能自我转化
if (!usingWeapon && current->weaponType() == CARD_ZHUQUE) {
bool convert = current->isAI ? (opponent->armorType() == CARD_TENGJIA)
: confirm(current, "是否发动【朱雀羽扇】将这张普通【杀】改为火【杀】?");
if (convert) {
shaAttr = ELEM_FIRE;
cout << "  " << current->name << " 发动【朱雀羽扇】，普通【杀】改为火【杀】！" << endl;
}
}
// 【方天画戟】：以最后一张手牌转化【杀】也可额外选择目标（用装备区武器本身转化则已无武器效果）
vector<Player*> shaTargets;
shaTargets.push_back(opponent);
if (current->weaponType() == CARD_FANGTIAN && r < (int)current->handCards.size()
&& (int)current->handCards.size() == 1) {
vector<Player*> extras = pickExtraShaTargets(current, opponent);
for (size_t i = 0; i < extras.size(); ++i) shaTargets.push_back(extras[i]);
}
takeOwnCardAt(current, r, true, false); // 离开手牌/装备区并进入弃牌堆（装备离场触发白银狮子/枭姬）
current->shaUsedCount++;
cout << current->name << " 发动【" << skillTag << "】，将" << cardLabel(shaCard)
<< " 当【杀】对 " << opponent->name << " 使用（" << (redSha ? "红色" : "黑色") << "）！" << endl;
if (shaTargets.size() > 1) {
cout << "  【方天画戟】目标: ";
for (size_t i = 0; i < shaTargets.size(); ++i) { if (i > 0) cout << "、"; cout << shaTargets[i]->name; }
cout << endl;
}
bool jiuBonus = current->isJiuActive;
if (jiuBonus) current->isJiuActive = false;
// 同一张【杀】的全部目标共享已指定集合（流离转移出的新目标会追加到 shaTargets，不重复结算）
size_t shaTargetCount = shaTargets.size();
for (size_t i = 0; i < shaTargetCount; ++i) {
Player* t = shaTargets[i];
if (t == NULL || t->isDead) continue;
shaStrike(current, t, redSha ? 1 : 0, jiuBonus, shaAttr, &shaCard, &shaTargets);
if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) {
cout << "  【身份局】胜负已分，中止此【杀】后续目标结算。" << endl;
break;
}
}
}

// 玩家发动技能把一张牌（手牌或装备区）当【杀】使用
void Game::useConvertSha(Player* current, Player* opponent) {
vector<int> cands = collectConvertSha(current);
if (cands.empty()) { cout << "  没有可以当【杀】使用的牌。" << endl; return; }
int r = playerPickOwnCard(current, cands,
"  【" + current->general->convertTag() + "】请选择要当【杀】使用的牌（手牌或装备区）:", true);
if (r == -1) { cout << "  取消。" << endl; return; }
useShaWithCard(current, opponent, r, current->general->convertTag());
}

// 【方天画戟】：当使用的【杀】是你最后一张手牌时，可额外选择至多 2 名目标
// （AI 只追加敌方目标；玩家从合法目标列表中自行选择，0 表示不再选择）
vector<Player*> Game::pickExtraShaTargets(Player* current, Player* primary) {
vector<Player*> extras;
if (current == NULL || current->weaponType() != CARD_FANGTIAN) return extras;
vector<Player*> cands = legalTargets(current, CARD_SHA);
vector<Player*> valid;
for (size_t i = 0; i < cands.size(); ++i) {
Player* q = cands[i];
if (q == NULL || q == primary || q == current) continue;
bool dup = false;
for (size_t j = 0; j < valid.size(); ++j) if (valid[j] == q) dup = true;
if (!dup) valid.push_back(q);
}
if (valid.empty()) return extras;
if (current->isAI) {
for (int pick = 0; pick < 2 && !valid.empty(); ++pick) {
int best = -1, bestScore = 1000000;
for (size_t i = 0; i < valid.size(); ++i) {
Player* q = valid[i];
if (aiIsAlly(current, q)) continue; // AI 不主动把额外杀目标指向友方
int sc = q->hp * 10 + (q->hp <= 1 ? -5 : 0) + (q->armorType() == CARD_TENGJIA ? 15 : 0) + aiHostility(current, q) / 5;
if (sc < bestScore) { bestScore = sc; best = (int)i; }
}
if (best < 0) break;
extras.push_back(valid[best]);
valid.erase(valid.begin() + best);
}
if (!extras.empty()) {
cout << "  AI 决策(方天画戟)：" << current->name << " 使用的【杀】是最后手牌，额外指定目标: ";
for (size_t i = 0; i < extras.size(); ++i) { if (i > 0) cout << "、"; cout << extras[i]->name; }
cout << "。" << endl;
}
return extras;
}
cout << "  【方天画戟】这张【杀】是你最后的手牌，可额外选择至多 2 名目标:" << endl;
while (extras.size() < 2 && !valid.empty()) {
for (size_t i = 0; i < valid.size(); ++i) {
Player* q = valid[i];
cout << "   " << (i + 1) << ". " << q->seat << "号位 " << q->name << campTag(current, q)
<< " 体力 " << q->hp << "/" << q->maxHp << "  手牌 " << q->handCards.size() << " 张" << endl;
}
cout << "   0. 不再选择" << endl << "  输入: ";
int ch = 0; bool eof = false;
if (!menuReadChoice(0, (int)valid.size(), ch, eof) || ch == 0) break;
extras.push_back(valid[ch - 1]);
valid.erase(valid.begin() + (ch - 1));
}
return extras;
}

// ==================== 具体卡牌使用逻辑 ====================
void Game::useSha(Player* current, Player* opponent) {
if (!inShaRange(current, opponent)) {
cout << "  " << current->name << " 与 " << opponent->name << " 的距离为 "
<< distanceBetween(current, opponent) << "，大于攻击范围 " << attackRange(current)
<< "，无法使用【杀】。" << endl;
return;
}
// 【诸葛连弩】：使用【杀】无次数限制
bool hasCrossbow = (current->weaponType() == CARD_ZHUGE_LIANNU);
if (!hasCrossbow && current->shaUsedCount >= shaLimitFor(current)) {
cout << "本回合【杀】次数已用完！" << endl; return;
}
int idx = -1;
if (current->isAI) {
// AI 按局势挑一张真正能生效的【杀】（仁王盾 / 藤甲 / 青釭剑 / 朱雀羽扇均已考虑）
idx = findEffectiveShaIndex(current, opponent);
} else {
// 玩家自行选择要使用的【杀】，可取消
vector<int> shaIdxs;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (current->handCards[i].type == CARD_SHA) shaIdxs.push_back((int)i);
}
if (shaIdxs.empty()) { cout << "没有【杀】！" << endl; return; }
string tip = "  请选择要使用的【杀】:";
if (opponent->armorType() == CARD_RENWANG_DUN) tip += "（对方装备【仁王盾】，黑色【杀】无效）";
if (opponent->armorType() == CARD_TENGJIA) tip += "（对方装备【藤甲】，普通【杀】无效，火【杀】伤害+1）";
idx = playerPickHandCard(current, shaIdxs, tip, true);
if (idx == -1) { cout << "  取消使用【杀】。" << endl; return; }
}
if (idx == -1) idx = current->findCard(CARD_SHA);
if (idx == -1) { cout << "没有【杀】！" << endl; return; }
Card shaCard = current->handCards[idx];
bool redSha = shaCard.red;
int shaAttr = shaCard.attr;
// 【朱雀羽扇】：可以将普通【杀】改为火【杀】
if (current->weaponType() == CARD_ZHUQUE && shaAttr == ELEM_NONE) {
bool convert = false;
if (current->isAI) {
convert = (opponent->armorType() == CARD_TENGJIA); // 对藤甲必须转火杀
} else {
convert = confirm(current, "是否发动【朱雀羽扇】将这张普通【杀】改为火【杀】?");
}
if (convert) {
shaAttr = ELEM_FIRE;
cout << "  " << current->name << " 发动【朱雀羽扇】，普通【杀】改为火【杀】！" << endl;
}
}
// 【方天画戟】：此【杀】是最后一张手牌 → 额外选择至多 2 名目标（在移出手牌前判定）
vector<Player*> shaTargets;
shaTargets.push_back(opponent);
if (current->weaponType() == CARD_FANGTIAN && (int)current->handCards.size() == 1) {
vector<Player*> extras = pickExtraShaTargets(current, opponent);
for (size_t i = 0; i < extras.size(); ++i) shaTargets.push_back(extras[i]);
}
{ Card usedShaCard = current->takeHandCardAt(idx, true); noteCardUsed(current, usedShaCard, opponent); } // 先移出手牌再触发【集智】等，避免摸牌打乱下标
current->shaUsedCount++;
cout << current->name << " 对 " << opponent->name << " 使用了" << cardLabel(shaCard)
<< "（" << (redSha ? "红色" : "黑色") << "）！" << endl;
if (shaTargets.size() > 1) {
cout << "  【方天画戟】目标: ";
for (size_t i = 0; i < shaTargets.size(); ++i) { if (i > 0) cout << "、"; cout << shaTargets[i]->name; }
cout << endl;
}
// 【杀】是基本牌，不参与【无懈可击】结算
// 【酒】只强化本回合打出的下一张【杀】，出杀时即消耗，被闪避也不会留给后续杀；
// 方天画戟多目标时每个目标都获得同一张【杀】的【酒】增伤
bool jiuBonus = current->isJiuActive;
if (jiuBonus) current->isJiuActive = false;
// 同一张【杀】的全部目标共享已指定集合（流离转移出的新目标会追加到 shaTargets，不重复结算）
size_t shaTargetCount = shaTargets.size();
for (size_t i = 0; i < shaTargetCount; ++i) {
Player* t = shaTargets[i];
if (t == NULL || t->isDead) continue;
shaStrike(current, t, redSha ? 1 : 0, jiuBonus, shaAttr, &shaCard, &shaTargets);
if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) {
cout << "  【身份局】胜负已分，中止此【杀】后续目标结算。" << endl;
break;
}
}
}
