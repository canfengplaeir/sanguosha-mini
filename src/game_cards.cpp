#include "game.h"
#include "console.h"
#include "ai.h"
using namespace std;

// 【杀】命中结算：含全部武器/防具效果
// shaColor：0=黑色 1=红色 2=无色（丈八蛇矛一红一黑为无色杀，不受【仁王盾】影响）
// shaAttr：0普通 1火 2雷（【藤甲】/属性传导判定）
void Game::shaStrike(Player* current, Player* opponent, int shaColor, bool jiuBonus, int shaAttr, const Card* srcCard,
std::vector<Player*>* shaTargets) {
if (current != NULL) current->usedShaThisTurn = true; // 【吕蒙·克己】：使用过【杀】即不能发动克己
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
// 【曹操·奸雄】记录造成本次伤害的实体牌（NULL 表示虚拟杀/无来源牌）
if (srcCard != NULL) { currentDamageCard = *srcCard; hasDamageCard = true; }
else hasDamageCard = false;
DamageSourceGuard dsg(this, current);
opponent->takeDamage(dmg, shaAttr);
hasDamageCard = false;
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

// 【统一出牌入口】选牌（AI 用 findCard / 玩家自己选）→ 回调武将技能 → 移出并消耗手牌 → 输出“使用了”。
// 成功返回 true 并写出实际打出的实体牌 outCard；玩家取消或 AI 没有该牌返回 false。
bool Game::consumeHandCard(Player* user, CardType t, Player* target, Card& outCard, bool announceTarget) {
string cn = cardNameOf(t, ELEM_NONE);
int idx = user->isAI ? user->findCard(t)
: playerPickTypeCard(user, t, "  请选择要使用的" + cardLabel(Card(t)) + ":", true);
if (idx == -1) {
if (user->isAI) cout << "没有" << cn << "！" << endl;
else cout << "  取消使用" << cn << "。" << endl;
return false;
}
outCard = user->handCards[idx];
user->takeHandCardAt(idx, true); // 【修复】先移出手牌再触发 noteCardUsed：黄月英【集智】摸牌不会打乱 idx
noteCardUsed(user, outCard, target);
if (announceTarget && target != NULL)
cout << user->name << " 对 " << target->name << " 使用了" << cardLabel(outCard) << "！" << endl;
else
cout << user->name << " 使用了" << cardLabel(outCard) << "！" << endl;
return true;
}

void Game::useTao(Player* current) {
int idx = current->isAI ? current->findCard(CARD_TAO)
: playerPickTypeCard(current, CARD_TAO, "  请选择要使用的【桃】:", true);
if (idx == -1) { cout << (current->isAI ? "没有【桃】！" : "  取消使用【桃】。") << endl; return; }
if (current->hp >= current->maxHp) { cout << "已满血！" << endl; return; }
{ Card usedTaoCard = current->takeHandCardAt(idx, true); noteCardUsed(current, usedTaoCard, NULL); }
current->heal(1);
}

void Game::useWuzhongshengyou(Player* current) {
Card c;
if (!consumeHandCard(current, CARD_WUZHONGSHENGYOU, NULL, c)) return;
if (!resolveWuxie(current, CARD_WUZHONGSHENGYOU)) {
current->draw(2);
}
}

void Game::duelLoop(Player* current, Player* opponent) {
// 【决斗】公共结算循环：target 方先出【杀】，双方轮流，先打不出【杀】的一方受到对方造成的 1 点伤害
// 【无双】每次需两张【杀】；【许褚·裸衣】来源的决斗伤害 +1
Player* turn = opponent; // 被决斗者先出杀
bool printedWushuang = false;
while (true) {
int needSha = duelResponseNeed(turn, (turn == current) ? opponent : current);
if (needSha > 1 && !printedWushuang) {
cout << "  【无双】与吕布进行【决斗】的角色每次需打出两张【杀】！" << endl;
printedWushuang = true;
}
if (!turn->respondWithCard(CARD_SHA, needSha)) {
// 打不出杀的人自己受伤，伤害来源为对方
Player* duelSrc = (turn == current) ? opponent : current;
int duelDmg = 1;
// 【许褚·裸衣】：决斗中由许褚造成的伤害也+1
if (duelSrc->luoyiActive && duelSrc->general != NULL && duelSrc->general->isLuoyi()) {
duelDmg += 1;
cout << "  【裸衣】" << duelSrc->name << " 本回合【决斗】造成的伤害+1！" << endl;
}
DamageSourceGuard dsg(this, duelSrc);
turn->takeDamage(duelDmg);
break;
}
turn = (turn == current) ? opponent : current;
// [修复3] 决斗中一方死亡，终止循环
if (current->isDead || opponent->isDead) break;
}
}

void Game::useDuel(Player* current, Player* opponent) {
// 【空城】锁定技：没有手牌的角色不能成为【决斗】的目标
if (kongchengBlocks(opponent)) {
cout << "  " << opponent->name << " 处于【空城】状态（没有手牌），不能成为【决斗】的目标。" << endl;
return;
}
Card c;
if (!consumeHandCard(current, CARD_JU_DUEL, opponent, c)) return;
recordPublicAction(current, opponent, -4); // 公开对目标使用【决斗】
if (!resolveWuxie(opponent, CARD_JU_DUEL)) {
currentDamageCard = c; hasDamageCard = true; // 【奸雄】决斗造成的伤害牌是【决斗】
duelLoop(current, opponent);
hasDamageCard = false;
}
}

void Game::useGuohe(Player* current, Player* opponent) {
Card c;
if (!consumeHandCard(current, CARD_GUOHECHAIQIAO, opponent, c)) return;
recordPublicAction(current, opponent, -3);
if (!resolveWuxie(opponent, CARD_GUOHECHAIQIAO)) {
int pick = -1;
if (current->isAI) {
pick = aiPickTargetZone(opponent, false, current);
} else {
pick = playerPickTargetZone(opponent, "  请选择要弃置对手的哪一张牌:");
}
if (pick == -1 || !takeCardByIndex(opponent, pick, false, current)) cout << "  对方没有牌可拆！" << endl;
}
}

// ==================== 【顺手牵羊】：牵走对手一张牌（AI 优先牵关键装备） ====================
void Game::useShunshou(Player* current, Player* opponent) {
if (qianxunBlocks(opponent, CARD_SHUNSHOU)) {
cout << "  【谦逊】" << opponent->name << " 不能成为【顺手牵羊】的目标，此牌无法对其使用。" << endl;
return;
}
if (!trickTargetInRange(current, opponent, CARD_SHUNSHOU)) {
cout << "  与 " << opponent->name << " 的距离为 " << distanceBetween(current, opponent)
<< "，【顺手牵羊】只能对距离 1 以内的角色使用。" << endl;
return;
}
Card c;
if (!consumeHandCard(current, CARD_SHUNSHOU, opponent, c)) return;
recordPublicAction(current, opponent, -3);
if (!resolveWuxie(opponent, CARD_SHUNSHOU)) {
int pick = -1;
if (current->isAI) {
pick = aiPickTargetZone(opponent, true, current);
} else {
pick = playerPickTargetZone(opponent, "  请选择要牵走对手的哪一张牌:");
}
if (pick == -1 || !takeCardByIndex(opponent, pick, true, current)) cout << "  对方没有牌可牵！" << endl;
}
}

void Game::useJiu(Player* current) {
int idx = current->isAI ? current->findCard(CARD_JIU)
: playerPickTypeCard(current, CARD_JIU, "  请选择要使用的【酒】:", true);
if (idx == -1) { cout << (current->isAI ? "没有【酒】！" : "  取消使用【酒】。") << endl; return; }
if (current->hasUsedJiu) { cout << "本回合已用过【酒】！" << endl; return; }
{ Card usedJiuCard = current->takeHandCardAt(idx, true); noteCardUsed(current, usedJiuCard, NULL); }
current->hasUsedJiu = true;
current->isJiuActive = true;
cout << current->name << " 使用了【酒】，下一张【杀】伤害+1！" << endl;
}

void Game::useDelayJudge(Player* current, Player* opponent, CardType type) {
Card nameCard(type);
int idx = current->isAI ? current->findCard(type)
: playerPickTypeCard(current, type, "  请选择要使用的【" + nameCard.name + "】:", true);
if (idx == -1) {
if (current->isAI) cout << "没有【" << nameCard.name << "】！" << endl;
else cout << "  取消使用【" << nameCard.name << "】。" << endl;
return;
}
Player* target = (type == CARD_SHANDIAN) ? current : opponent;
if (type == CARD_LEBUSISHU && qianxunBlocks(target, CARD_LEBUSISHU)) {
cout << "  【谦逊】" << target->name << " 不能成为【乐不思蜀】的目标，此牌无法对其使用。" << endl;
return;
}
if (target->hasJudgeCard(type)) {
cout << "目标判定区已有同名牌！" << endl;
return;
}
if (type == CARD_BINGLIANGCUNDUAN && !trickTargetInRange(current, opponent, type)) {
cout << "  与 " << opponent->name << " 的距离为 " << distanceBetween(current, opponent)
<< "，【兵粮寸断】只能对距离 1 以内的角色使用。" << endl;
return;
}
// 从手牌取出实体牌放入判定区：离开手牌但不进弃牌堆（仍在场上公开区域）
Card c = current->takeHandCardAt(idx, false);
noteCardUsed(current, c, target);
target->judgeArea.push_back(c);
if (target != current) recordPublicAction(current, target, -4); // 公开对目标贴延时锦囊
cout << current->name << " 对 " << target->name << " 使用了【" << c.name << "】！" << endl;
}

void Game::useNanman(Player* current, Player* opponent) {
Card c;
if (!consumeHandCard(current, CARD_NANMANRUQIN, NULL, c, false)) return;
// 【修复】1v1 直选出牌时 opponent 为 NULL 会导致【南蛮入侵】无人可结算，统一补全
if (opponent == NULL) opponent = otherPlayer(current);
vector<Player*> targets;
if (!isMultiPlayerMode()) {
if (opponent != NULL) targets.push_back(opponent);
} else {
vector<Player*> order = alivePlayersInOrder(currentTurnPlayer != NULL ? currentTurnPlayer : current);
for (size_t i = 0; i < order.size(); ++i) if (order[i] != current) targets.push_back(order[i]);
}
for (size_t i = 0; i < targets.size(); ++i) {
Player* t = targets[i];
if (t == NULL || t->isDead) continue;
if (t->armorType() == CARD_TENGJIA) { // 藤甲锁定无效（不进入无懈结算，避免浪费无懈）
cout << "  【藤甲】使【南蛮入侵】对 " << t->name << " 无效！" << endl;
continue;
}
if (resolveWuxie(t, CARD_NANMANRUQIN)) continue;
if (!t->respondWithCard(CARD_SHA)) {
currentDamageCard = c; hasDamageCard = true; // 【奸雄】伤害牌为【南蛮入侵】
DamageSourceGuard dsg(this, current);
t->takeDamage(1);
hasDamageCard = false;
}
// 身份局：主公阵亡后胜负已分，立即中止后续目标结算（官方：主公阵亡游戏立即结束）
if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) {
cout << "  【身份局】胜负已分，中止【南蛮入侵】后续结算。" << endl;
break;
}
}
}

void Game::useWanjian(Player* current, Player* opponent) {
Card c;
if (!consumeHandCard(current, CARD_WANJIANQIFA, NULL, c, false)) return;
// 【修复】1v1 直选出牌时 opponent 为 NULL 会导致【万箭齐发】无人可结算，统一补全
if (opponent == NULL) opponent = otherPlayer(current);
vector<Player*> targets;
if (!isMultiPlayerMode()) {
if (opponent != NULL) targets.push_back(opponent);
} else {
vector<Player*> order = alivePlayersInOrder(currentTurnPlayer != NULL ? currentTurnPlayer : current);
for (size_t i = 0; i < order.size(); ++i) if (order[i] != current) targets.push_back(order[i]);
}
for (size_t i = 0; i < targets.size(); ++i) {
Player* t = targets[i];
if (t == NULL || t->isDead) continue;
if (t->armorType() == CARD_TENGJIA) { // 藤甲锁定无效（不进入无懈结算）
cout << "  【藤甲】使【万箭齐发】对 " << t->name << " 无效！" << endl;
continue;
}
if (resolveWuxie(t, CARD_WANJIANQIFA)) continue;
if (!t->respondWithCard(CARD_SHAN)) {
currentDamageCard = c; hasDamageCard = true; // 【奸雄】伤害牌为【万箭齐发】
DamageSourceGuard dsg(this, current);
t->takeDamage(1);
hasDamageCard = false;
}
// 身份局：主公阵亡后胜负已分，立即中止后续目标结算
if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) {
cout << "  【身份局】胜负已分，中止【万箭齐发】后续结算。" << endl;
break;
}
}
}

// ==================== 军争篇新增锦囊 ====================
void Game::useTaoyuan(Player* current, Player* opponent) {
Card c;
if (!consumeHandCard(current, CARD_TAOYUAN, NULL, c, false)) return;
// 【修复闪退】1v1 分支需要对手指针；调用方传 NULL 时用 otherPlayer 补全
if (opponent == NULL) opponent = otherPlayer(current);
if (!isMultiPlayerMode()) {
// 【规则修复】按目标逐个询问【无懈可击】（使用者与对手各自结算）
if (!resolveWuxie(opponent, CARD_TAOYUAN)) {
if (opponent->hp < opponent->maxHp) opponent->heal(1);
else cout << "  " << opponent->name << " 体力已满，无需回复。" << endl;
} else {
cout << "  " << opponent->name << " 的回复被【无懈可击】抵消。" << endl;
}
if (!resolveWuxie(current, CARD_TAOYUAN)) {
if (current->hp < current->maxHp) current->heal(1);
else cout << "  " << current->name << " 体力已满，无需回复。" << endl;
} else {
cout << "  " << current->name << " 的回复被【无懈可击】抵消。" << endl;
}
return;
}
// 2v2：所有存活角色按行动顺序（从当前回合角色开始）依次结算
vector<Player*> order = alivePlayersInOrder(currentTurnPlayer != NULL ? currentTurnPlayer : current);
for (size_t i = 0; i < order.size(); ++i) {
Player* p = order[i];
if (p->isDead) continue;
if (resolveWuxie(p, CARD_TAOYUAN)) {
cout << "  " << p->name << " 的回复被【无懈可击】抵消。" << endl;
continue;
}
if (p->hp < p->maxHp) p->heal(1);
else cout << "  " << p->name << " 体力已满，无需回复。" << endl;
}
}

// 【五谷丰登】：从牌堆亮出2张牌，按行动顺序（使用者先）逐个选择并各得1张；
// 【规则修复】【无懈可击】按目标逐个结算：被无懈的一方不拿牌，剩余牌进入弃牌堆。
void Game::useWugu(Player* current, Player* opponent) {
Card c;
if (!consumeHandCard(current, CARD_WUGU, NULL, c, false)) return;
// 【修复闪退】1v1 分支需要对手指针；调用方传 NULL 时用 otherPlayer 补全
if (opponent == NULL) opponent = otherPlayer(current);
if (!isMultiPlayerMode()) {
// 【五谷丰登】：从牌堆亮出 2 张牌，按行动顺序（使用者先）逐个选择并各得 1 张；
// 【无懈可击】按目标逐个结算：被无懈的一方不拿牌，剩余牌进入弃牌堆。
bool negSelf = resolveWuxie(current, CARD_WUGU);
bool negOpp = resolveWuxie(opponent, CARD_WUGU);
if (negSelf && negOpp) { cout << "  【五谷丰登】对双方均被抵消。" << endl; return; }
Card a = drawOneCard();
Card b = drawOneCard();
cout << "  亮出两张牌: 1." << cardLabel(a) << "  2." << cardLabel(b) << endl;
int pick = 0;
if (!negSelf) {
if (current->isAI) {
int va = cardKeepValue(current, a.type), vb = cardKeepValue(current, b.type);
pick = (va >= vb) ? 0 : 1;
} else {
cout << "  请选择你拿的牌 (1/2) 输入: ";
int cc = 0; bool eof = false;
if (!menuReadChoice(1, 2, cc, eof)) cc = 1;
pick = cc - 1;
}
} else {
if (opponent->isAI) {
int va = cardKeepValue(opponent, a.type), vb = cardKeepValue(opponent, b.type);
pick = (va >= vb) ? 0 : 1;
} else {
cout << "  请选择对手拿的牌 (1/2) 输入: ";
int cc = 0; bool eof = false;
if (!menuReadChoice(1, 2, cc, eof)) cc = 1;
pick = cc - 1;
}
}
Card picked = (pick == 0) ? a : b;
Card rest = (pick == 0) ? b : a;
if (!negSelf) {
current->gainCard(picked, false);
if (!negOpp) {
opponent->gainCard(rest, false);
// 五谷丰登是明牌：双方都看到对方拿了哪张 → 记入“已知手牌”
noteKnownCard(current, opponent, rest);
noteKnownCard(opponent, current, picked);
cout << "  " << current->name << " 获得" << cardLabel(picked) << "，" << opponent->name
<< " 获得" << cardLabel(rest) << "。" << endl;
} else {
discardPile.push_back(rest);
cout << "  " << current->name << " 获得" << cardLabel(picked) << "；" << opponent->name
<< " 的【五谷丰登】被抵消，另一张" << cardLabel(rest) << "进入弃牌堆。" << endl;
}
} else {
opponent->gainCard(picked, false);
discardPile.push_back(rest);
noteKnownCard(current, opponent, picked); // 公开信息：对手拿到的是明牌
cout << "  " << current->name << " 的【五谷丰登】被抵消；" << opponent->name
<< " 获得" << cardLabel(picked) << "，另一张" << cardLabel(rest) << "进入弃牌堆。" << endl;
}
return;
}
// ===== 2v2：亮出“存活角色数”张牌，按行动顺序逐个挑选 =====
vector<Player*> order = alivePlayersInOrder(currentTurnPlayer != NULL ? currentTurnPlayer : current);
vector<bool> negated(order.size(), false);
bool anyone = false;
for (size_t i = 0; i < order.size(); ++i) {
negated[i] = resolveWuxie(order[i], CARD_WUGU);
if (!negated[i]) anyone = true;
}
if (!anyone) { cout << "  【五谷丰登】对所有角色均被抵消。" << endl; return; }
vector<Card> shown;
for (size_t i = 0; i < order.size(); ++i) shown.push_back(drawOneCard());
cout << "  亮出 " << shown.size() << " 张牌: ";
for (size_t i = 0; i < shown.size(); ++i) cout << (i + 1) << "." << cardLabel(shown[i]) << "  ";
cout << endl;
vector<bool> taken(shown.size(), false);
for (size_t i = 0; i < order.size(); ++i) {
Player* p = order[i];
if (negated[i] || p->isDead) continue;
vector<int> avail;
for (size_t k = 0; k < shown.size(); ++k) if (!taken[k]) avail.push_back((int)k);
if (avail.empty()) break;
int pickIdx = avail[0];
if (p->isAI) {
int bestVal = -1;
for (size_t k = 0; k < avail.size(); ++k) {
int v = cardKeepValue(p, shown[avail[k]].type);
if (v > bestVal) { bestVal = v; pickIdx = avail[k]; }
}
} else {
cout << "  " << p->name << " 请选择要拿的牌:" << endl;
for (size_t k = 0; k < avail.size(); ++k) {
cout << "   " << (k + 1) << ". " << cardLabel(shown[avail[k]]) << endl;
}
cout << "  输入: ";
int cc = 0; bool eof = false;
if (!menuReadChoice(1, (int)avail.size(), cc, eof)) cc = 1;
pickIdx = avail[cc - 1];
}
p->gainCard(shown[pickIdx], false);
taken[pickIdx] = true;
cout << "  " << p->name << " 获得" << cardLabel(shown[pickIdx]) << "。" << endl;
// 明牌：其他所有角色都看到这张牌进了谁的手里
for (size_t s = 0; s < seatOrder.size(); ++s) {
if (seatOrder[s] != NULL && seatOrder[s] != p) noteKnownCard(seatOrder[s], p, shown[pickIdx]);
}
}
for (size_t k = 0; k < shown.size(); ++k) {
if (!taken[k]) discardPile.push_back(shown[k]);
}
}

// 借刀杀人：actor 是否至少有一张能（对 target）使用的【杀】（本体 / 武圣[手牌或装备区] / 龙胆 / 丈八蛇矛）
bool Game::hasShaForJiedao(Player* actor, Player* target) {
if (findEffectiveShaIndex(actor, target) != -1) return true;
if (actor->general != NULL) {
int hs = (int)actor->handCards.size();
auto convertible = [&](const Card& c, bool usingWeapon) -> bool {
if (c.type == CARD_SHA) return false;
if (!actor->general->canActAsSha(c)) return false;
Card v(CARD_SHA, c.suit, c.point, ELEM_NONE);
// 若被转化的是武器本身，则离场后不再提供武器效果（【朱雀羽扇】不能把自己转成火杀）
if (usingWeapon && actor->weaponType() == CARD_ZHUQUE && target->armorType() == CARD_TENGJIA) return false;
return shaCardEffective(actor, target, v);
};
for (int i = 0; i < hs; ++i) {
const Card& c = actor->handCards[i];
if (convertible(c, false)) return true;
}
if (actor->general->canConvertFromEquip()) {
int n = ownCardCount(actor);
for (int r = hs; r < n; ++r) {
Card c;
if (!ownCardAt(actor, r, c)) continue;
if (convertible(c, r == hs)) return true;
}
}
}
if (actor->weaponType() == CARD_ZHANGBA_MAO && (int)actor->handCards.size() >= 2
&& target->armorType() != CARD_TENGJIA) return true; // 丈八只能造普通杀，打不动藤甲
return false;
}

// 【借刀杀人】强制出【杀】：官方规则——此【杀】不计入、也不消耗被借刀者出牌阶段的【杀】次数；
// 支持 本体【杀】/ 武圣 / 龙胆 / 丈八蛇矛两牌当【杀】 / 朱雀羽扇改火杀。返回 true 表示已使用【杀】
bool Game::useShaByJiedao(Player* actor, Player* target) {
// 【空城】：目标没有手牌时不能成为【杀】的目标 → 无法出【杀】，只能交出武器
if (kongchengBlocks(target)) {
cout << "  " << target->name << " 处于【空城】状态，不能成为【杀】的目标，无法出【杀】。" << endl;
return false;
}
vector<int> cands;
vector<string> tags;
int actorHs = (int)actor->handCards.size();
for (int i = 0; i < actorHs; ++i) {
if (actor->handCards[i].type == CARD_SHA) { cands.push_back(i); tags.push_back(""); }
}
if (actor->general != NULL) {
for (int i = 0; i < actorHs; ++i) {
const Card& c = actor->handCards[i];
if (c.type == CARD_SHA) continue;
if (actor->general->canActAsSha(c)) { cands.push_back(i); tags.push_back(actor->general->convertTag()); }
}
if (actor->general->canConvertFromEquip()) {
for (int r = actorHs; r < ownCardCount(actor); ++r) {
Card c;
if (!ownCardAt(actor, r, c)) continue;
if (c.type == CARD_SHA) continue;
if (actor->general->canActAsSha(c)) { cands.push_back(r); tags.push_back(actor->general->convertTag()); }
}
}
}
bool canZhangba = (actor->weaponType() == CARD_ZHANGBA_MAO && (int)actor->handCards.size() >= 2);
int chosen = -1;
int z1 = -1, z2 = -1;
if (actor->isAI) {
// 优先“能生效”的牌里保留价值最低的；都不生效再考虑丈八
int best = -1, bestVal = 100000;
for (size_t k = 0; k < cands.size(); ++k) {
int i = cands[k];
Card c;
if (!ownCardAt(actor, i, c)) continue;
Card v(CARD_SHA, c.suit, c.point, (c.type == CARD_SHA) ? c.attr : ELEM_NONE);
if (!shaCardEffective(actor, target, v)) continue;
if (c.type != CARD_SHA && actor->hasWeapon() && i == actorHs
&& actor->weaponType() == CARD_ZHUQUE && target->armorType() == CARD_TENGJIA) continue;
int val = (i < actorHs) ? cardKeepValue(actor, c.type) : 45; // 装备区牌按中等保留价值折算
if (val < bestVal) { bestVal = val; best = i; }
}
chosen = best;
if (chosen == -1 && canZhangba && target->armorType() != CARD_TENGJIA) {
vector<pair<int, int> > ranked;
for (size_t i = 0; i < actor->handCards.size(); ++i) {
CardType t = actor->handCards[i].type;
int bonus = (t == CARD_TAO || t == CARD_WUXIE || t == CARD_SHAN) ? 200 : 0; // 保命牌尽量不烧
ranked.push_back(make_pair(cardKeepValue(actor, t) + bonus, (int)i));
}
sort(ranked.begin(), ranked.end());
z1 = ranked[0].second; z2 = ranked[1].second;
if (target->armorType() == CARD_RENWANG_DUN
&& !actor->handCards[z1].red && !actor->handCards[z2].red) {
for (size_t k = 2; k < ranked.size(); ++k) {
int cand = ranked[k].second;
if (actor->handCards[cand].red) { z2 = cand; break; }
}
}
if (z1 > z2) swap(z1, z2);
}
} else {
// 玩家：菜单选择用哪张牌 / 丈八蛇矛 / 取消（不出杀 → 将武器交给对方）
cout << "  请选择要用【杀】的方式:" << endl;
for (size_t k = 0; k < cands.size(); ++k) {
Card c;
if (!ownCardAt(actor, cands[k], c)) continue;
cout << "   " << (k + 1) << ". " << cardLabel(c) << (c.red ? "（红）" : "（黑）");
if (cands[k] >= actorHs) cout << "（装备区）";
if (!tags[k].empty()) cout << " ← 技能【" << tags[k] << "】转化";
cout << endl;
}
int totalOpts = (int)cands.size();
int zOpt = -1;
if (canZhangba) { zOpt = ++totalOpts; cout << "   " << zOpt << ". 【丈八蛇矛】两张手牌当【杀】" << endl; }
cout << "   0. 不使用【杀】（将武器交给对方）" << endl;
cout << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, totalOpts, c, eof)) return false;
if (c == 0) return false;
if (canZhangba && c == zOpt) {
cout << "  【丈八蛇矛】：请选择两张手牌当【杀】（输入 0 取消）:" << endl;
int first = -1, second = -1;
for (int k = 0; k < 2; ++k) {
cout << "   选择第 " << (k + 1) << " 张:" << endl;
for (size_t i = 0; i < actor->handCards.size(); ++i) {
if ((int)i == first) continue;
cout << "   " << (i + 1) << ". " << cardLabel(actor->handCards[i]) << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int ch = 0; bool eof2 = false;
if (!menuReadChoice(0, (int)actor->handCards.size(), ch, eof2) || ch == 0 || ch - 1 == first) return false;
if (k == 0) first = ch - 1; else second = ch - 1;
}
if (first > second) swap(first, second);
z1 = first; z2 = second;
} else {
chosen = cands[c - 1];
}
}
if (chosen == -1 && z1 == -1) return false;
if (chosen != -1) {
int k = -1;
for (size_t j = 0; j < cands.size(); ++j) if (cands[j] == chosen) { k = (int)j; break; }
Card c;
if (!ownCardAt(actor, chosen, c)) return false;
bool isConvert = (k >= 0 && !tags[k].empty());
int shaColor = c.red ? 1 : 0;
int shaAttr = isConvert ? ELEM_NONE : c.attr;
bool usingWeapon = (actor->hasWeapon() && chosen == actorHs);
if (shaAttr == ELEM_NONE && !usingWeapon && actor->weaponType() == CARD_ZHUQUE) {
bool convert = actor->isAI ? (target->armorType() == CARD_TENGJIA)
: confirm(actor, "是否发动【朱雀羽扇】将这张普通【杀】改为火【杀】?");
if (convert) { shaAttr = ELEM_FIRE; cout << "  " << actor->name << " 发动【朱雀羽扇】，普通【杀】改为火【杀】！" << endl; }
}
takeOwnCardAt(actor, chosen, true, false);
if (isConvert) {
cout << actor->name << " 发动【" << tags[k] << "】，将" << cardLabel(c)
<< " 当【杀】对 " << target->name << " 使用（" << (c.red ? "红色" : "黑色") << "）！" << endl;
} else {
cout << actor->name << " 对 " << target->name << " 使用了" << cardLabel(c)
<< "（" << (c.red ? "红色" : "黑色") << "）！" << endl;
}
shaStrike(actor, target, shaColor, false, shaAttr, &c); // 不计入/不消耗杀次数，也无【酒】加成
return true;
}
// 丈八蛇矛两牌当【杀】
Card a = actor->handCards[z1], b = actor->handCards[z2];
int shaColor = (a.red && b.red) ? 1 : ((!a.red && !b.red) ? 0 : 2);
const char* cn = (shaColor == 1) ? "红色" : ((shaColor == 0) ? "黑色" : "无色");
cout << actor->name << " 发动【丈八蛇矛】，将" << cardLabel(a) << "(" << (a.red ? "红" : "黑") << ")"
<< cardLabel(b) << "(" << (b.red ? "红" : "黑") << ") 当" << cn << "【杀】对 " << target->name << " 使用！" << endl;
actor->takeHandCardAt(z2, true);
actor->takeHandCardAt(z1, true);
shaStrike(actor, target, shaColor, false, ELEM_NONE);
return true;
}

// 【借刀杀人】：令装备武器的对手对你使用【杀】（不计入其次数），否则将武器交给你
void Game::useJiedao(Player* current, Player* opponent) {
if (!opponent->hasWeapon()) {
int chk = current->isAI ? current->findCard(CARD_JIEDAO) : 0;
if (chk == -1) { cout << "没有【借刀杀人】！" << endl; return; }
cout << "对手没有装备武器，【借刀杀人】无效！" << endl; return;
}
// 被逼出【杀】的对象：1v1 固定为借刀者本人；2v2 在被借刀者攻击范围内任选（AI 优先选敌方）
Player* forced = current;
if (isMultiPlayerMode()) {
vector<Player*> cands;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q != opponent && inShaRange(opponent, q) && !kongchengBlocks(q)) cands.push_back(q);
}
if (cands.empty()) {
cout << "  " << opponent->name << " 的攻击范围内没有合法目标，【借刀杀人】无效！" << endl;
return;
}
if (current->isAI) {
// 【2v2 AI 优化】优先逼被借刀者去打非友方目标，并挑最残血、最缺【闪】的那个
forced = bestJiedaoForcedTarget(current, opponent);
if (forced == NULL) {
for (size_t i = 0; i < cands.size(); ++i) {
if (aiIsFoe(current, cands[i])) { forced = cands[i]; break; }
}
}
if (forced == NULL) forced = cands[0];
cout << "  AI 选择让 " << opponent->name << " 对 " << forced->name << " 出【杀】。" << endl;
} else {
cout << "  请选择让 " << opponent->name << " 对谁使用【杀】（其攻击范围内的角色）:" << endl;
for (size_t k = 0; k < cands.size(); ++k) {
Player* q = cands[k];
cout << "   " << (k + 1) << ". " << q->seat << "号位 " << q->name
<< campTag(current, q) << " 体力 " << q->hp << "/" << q->maxHp
<< "  手牌 " << q->handCards.size() << " 张" << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int jc = 0; bool jeof = false;
if (!menuReadChoice(0, (int)cands.size(), jc, jeof) || jc == 0) { cout << "  已取消。" << endl; return; }
forced = cands[jc - 1];
}
}
if (!inShaRange(opponent, forced)) {
cout << "  " << opponent->name << " 的攻击范围内没有合法目标，【借刀杀人】无效！" << endl;
return;
}
Card usedCard;
if (!consumeHandCard(current, CARD_JIEDAO, opponent, usedCard)) return;
recordPublicAction(current, opponent, -3);
if (resolveWuxie(opponent, CARD_JIEDAO)) return;
bool willSha = false;
if (opponent->isAI) {
// 【AI 修复】不出【杀】= 武器被交走；出【杀】= 消耗一张杀、可能被闪掉，但可能反伤被逼杀的对象。
bool canSha = hasShaForJiedao(opponent, forced);
int pShanVs = estimateResponse(opponent, forced, CARD_SHAN);
int wVal = weaponScoreForAI(opponent, current, (CardType)opponent->weaponType());
bool lethal = (forced->hp <= 1 && pShanVs < 60);
if (!canSha) {
willSha = false;
cout << "  AI 决策(借刀)：没有能生效的【杀】，只能交出武器（价值 " << wVal << "）。" << endl;
} else if (lethal) {
willSha = true;
cout << "  AI 决策(借刀)：" << forced->name << " 仅剩 " << forced->hp << " 点体力，估算其有【闪】概率 "
<< pShanVs << "%，出【杀】可斩杀，出杀！" << endl;
} else {
int tolerance = (wVal <= 55) ? 25 : 55; // 武器越值钱，越愿意出杀保武器
willSha = (pShanVs <= tolerance);
cout << "  AI 决策(借刀)：武器价值 " << wVal << "，估算 " << forced->name << " 有【闪】概率 " << pShanVs
<< "%（容忍阈值 " << tolerance << "%），" << (willSha ? "出【杀】。" : "不出【杀】，交出武器。") << endl;
}
} else {
willSha = confirm(opponent, "是否对 " + forced->name + " 使用【杀】（否则将武器交给对方）?");
}
bool usedSha = false;
if (willSha) usedSha = useShaByJiedao(opponent, forced);
if (usedSha) return;
if (willSha) cout << "  " << opponent->name << " 未使用【杀】，只能将武器交出。" << endl;
// 【规则修复】官方：被借刀者不出【杀】→ 将装备区里的武器交给【借刀杀人】的使用者（不是弃置）
Card wc = *opponent->weapon;
cout << "  " << opponent->name << " 将武器" << cardLabel(wc) << "交给了 " << current->name << "。" << endl;
takeCardByIndex(opponent, equipZoneIndex(opponent, 0), true, current);
}

// 【火攻】：对手展示一张手牌，使用者弃置一张同花色手牌，造成1点火焰伤害
void Game::useHuogong(Player* current, Player* opponent) {
if (current == NULL || opponent == NULL) return;
if (opponent->handCards.empty()) {
int chk = current->isAI ? current->findCard(CARD_HUOGONG) : 0;
if (chk == -1) { cout << "没有【火攻】！" << endl; return; }
cout << "对手没有手牌，【火攻】无效！" << endl; return;
}
Card usedCard;
if (!consumeHandCard(current, CARD_HUOGONG, opponent, usedCard)) return;
if (opponent != current) recordPublicAction(current, opponent, -4); // 公开对目标使用【火攻】
if (resolveWuxie(opponent, CARD_HUOGONG)) return;
// 【边界修复】目标可能刚打出最后一张【无懈可击】（随后被己方反无懈），此时无手牌可展示，
// 不能对空 handCards 取 [0]（越界 UB），按规则【火攻】直接失效。
if (opponent->handCards.empty()) {
cout << "  " << opponent->name << " 已没有手牌，无法展示牌，【火攻】失效。" << endl;
return;
}
// 展示哪张手牌由目标自己决定（玩家自己选；AI 用记牌器挑对手最缺的花色）
int r = 0;
if (opponent->isAI) {
r = aiPickRevealIndex(opponent, current);
cout << "  AI " << opponent->name << " 思考后选择展示一张手牌。" << endl;
} else {
vector<int> all;
for (size_t i = 0; i < opponent->handCards.size(); ++i) all.push_back((int)i);
r = playerPickHandCard(opponent, all, "  【火攻】生效：请你选择要展示的一张手牌:", false);
if (r == -1) { r = 0; cout << "  (输入结束，默认展示第一张手牌)" << endl; }
}
if (r < 0 || r >= (int)opponent->handCards.size()) r = 0; // 防御性边界兜底
Card shown = opponent->handCards[r];
noteKnownCard(current, opponent, shown); // 火攻展示的牌是明牌 → 记住它在对手手里
cout << "  " << opponent->name << " 展示了手牌: " << cardLabel(shown)
<< "（" << suitText(shown.suit) << "）" << endl;
vector<int> cands;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (current->handCards[i].suit == shown.suit) cands.push_back((int)i);
}
if (cands.empty()) {
cout << "  " << current->name << " 没有" << suitText(shown.suit) << "花色的手牌，【火攻】失效。" << endl;
return;
}
int pick = -1;
if (current->isAI) {
int lowVal = 100000;
for (size_t k = 0; k < cands.size(); ++k) {
int v = cardKeepValue(current, current->handCards[cands[k]].type);
if (v < lowVal) { lowVal = v; pick = cands[k]; }
}
} else {
pick = playerPickHandCard(current, cands,
"  请选择要弃置的" + suitText(shown.suit) + "花色手牌:", true);
}
if (pick == -1) { cout << "  取消，【火攻】失效。" << endl; return; }
cout << "  " << current->name << " 弃置" << cardLabel(current->handCards[pick]) << "。" << endl;
current->takeHandCardAt(pick, true);
currentDamageCard = usedCard; hasDamageCard = true; // 【奸雄】伤害牌为【火攻】
{
DamageSourceGuard dsg(this, current);
opponent->takeDamage(1, ELEM_FIRE);
}
hasDamageCard = false;
}

// 【铁索连环】重铸：把这张牌置入弃牌堆并摸一张牌（不进入无懈可击结算）
void Game::useTiesuoRecast(Player* current) {
int idx = current->isAI ? current->findCard(CARD_TIESUO)
: playerPickTypeCard(current, CARD_TIESUO, "  请选择要重铸的【铁索连环】:", true);
if (idx == -1) { cout << (current->isAI ? "没有【铁索连环】！" : "  取消重铸。") << endl; return; }
current->takeHandCardAt(idx, true);
cout << current->name << " 重铸【铁索连环】，摸一张牌。" << endl;
current->draw(1);
}

// 【铁索连环】：横置/重置角色，或重铸（摸一张牌）
// aiMode：1横置对手 2横置自己 3横置双方 4重铸（玩家出牌时由菜单选择，忽略此参数）
// 【规则修复】重铸不视为“使用”：不打印“使用了…”，也不触发 onCardUsed；只有实际横置/重置目标时才宣告使用。
void Game::useTiesuo(Player* current, Player* opponent, int aiMode) {
if (current == NULL || current->isDead) return;
if (aiMode == 4) { useTiesuoRecast(current); return; }
// 【修复闪退】1v1 分支需要对手指针；调用方传 NULL 时用 otherPlayer 补全
if (opponent == NULL) opponent = otherPlayer(current);
if (!isMultiPlayerMode()) {
int idx = -1;
if (current->isAI) {
idx = current->findCard(CARD_TIESUO);
if (idx == -1) { cout << "没有【铁索连环】！" << endl; return; }
} else {
idx = playerPickTypeCard(current, CARD_TIESUO, "  请选择要使用的【铁索连环】:", true);
if (idx == -1) { cout << "  取消使用铁索连环。" << endl; return; }
}
int selMode = aiMode;
if (!current->isAI) {
cout << "  1. 横置/重置 " << opponent->name << endl;
cout << "  2. 横置/重置 " << current->name << endl;
cout << "  3. 横置/重置双方" << endl;
cout << "  4. 重铸（摸一张牌）" << endl;
cout << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(1, 4, c, eof)) { cout << "  输入结束，视为重铸。" << endl; c = 4; }
selMode = c;
}
if (selMode == 4) {
Card c = current->takeHandCardAt(idx, true);
cout << "  " << current->name << " 重铸" << cardLabel(c) << "，摸一张牌。" << endl;
current->draw(1);
return;
}
Card usedCard = current->takeHandCardAt(idx, true);
noteCardUsed(current, usedCard, NULL);
cout << current->name << " 使用了" << cardLabel(usedCard) << "！" << endl;
// 【规则修复】铁索连环可指定一至两名角色，【无懈可击】按目标逐个结算
if (selMode == 1 || selMode == 3) {
if (resolveWuxie(opponent, CARD_TIESUO)) {
cout << "  【铁索连环】对 " << opponent->name << " 的结算被抵消。" << endl;
} else {
opponent->chained = !opponent->chained;
cout << "  " << opponent->name << (opponent->chained ? " 被【铁索连环】横置。" : " 被重置。") << endl;
}
}
if (selMode == 2 || selMode == 3) {
if (resolveWuxie(current, CARD_TIESUO)) {
cout << "  【铁索连环】对 " << current->name << " 的结算被抵消。" << endl;
} else {
current->chained = !current->chained;
cout << "  " << current->name << (current->chained ? " 被【铁索连环】横置。" : " 被彻底重置。") << endl;
}
}
return;
}
// ===== 2v2：指定 1~2 名角色（可含自己）横置/重置，或重铸 =====
if (current->isAI) {
vector<Player*> picks;
if (aiMode != 4) {
Player* t1 = aiPickTarget(current, CARD_TIESUO);
if (t1 != NULL && !t1->chained) picks.push_back(t1);
// 【多人 AI 优化】还有第二张未横置的敌人时一并连上：被传导的敌人越多，属性伤害收益越大
if (isMultiPlayerMode() && aiMode == 1) {
Player* t2 = NULL;
int bestS = -100000;
std::vector<Player*> foes = enemiesOf(current);
for (size_t k = 0; k < foes.size(); ++k) {
Player* q = foes[k];
if (q == t1 || q->chained) continue;
int s = 10 + (q->armorType() == CARD_TENGJIA ? 30 : 0) + (q->hp <= 2 ? 15 : 0);
if (s > bestS) { bestS = s; t2 = q; }
}
if (t2 != NULL) picks.push_back(t2);
}
}
if (picks.empty()) {
useTiesuoRecast(current);
return;
}
int idx = current->findCard(CARD_TIESUO);
if (idx == -1) { cout << "没有【铁索连环】！" << endl; return; }
Card usedCard = current->takeHandCardAt(idx, true);
noteCardUsed(current, usedCard, NULL);
cout << current->name << " 使用了" << cardLabel(usedCard) << "！" << endl;
for (size_t i = 0; i < picks.size(); ++i) {
Player* p = picks[i];
if (p == NULL || p->isDead) continue;
if (resolveWuxie(p, CARD_TIESUO)) {
cout << "  【铁索连环】对 " << p->name << " 的结算被抵消。" << endl;
continue;
}
p->chained = !p->chained;
cout << "  " << p->name << (p->chained ? " 被【铁索连环】横置。" : " 被重置。") << endl;
}
return;
}
int idx = playerPickTypeCard(current, CARD_TIESUO, "  请选择要使用的【铁索连环】:", true);
if (idx == -1) { cout << "  取消使用铁索连环。" << endl; return; }
vector<Player*> picks;
cout << "  【铁索连环】可指定 1~2 名角色（横置/重置），或重铸:" << endl;
vector<Player*> all = alivePlayers();
for (size_t k = 0; k < all.size(); ++k) {
Player* q = all[k];
cout << "   " << (k + 1) << ". " << q->seat << "号位 " << q->name
<< campTag(current, q)
<< (q->chained ? "【已横置】" : "") << endl;
}
cout << "   0. 重铸（摸一张牌）" << endl;
cout << "  输入第 1 名角色: ";
int c1 = 0; bool eof1 = false;
if (!menuReadChoice(0, (int)all.size(), c1, eof1)) c1 = 0;
if (c1 > 0) {
picks.push_back(all[c1 - 1]);
cout << "  输入第 2 名角色（0=只指定 1 名）: ";
int c2 = 0; bool eof2 = false;
if (menuReadChoice(0, (int)all.size(), c2, eof2) && c2 > 0 && all[c2 - 1] != all[c1 - 1]) {
picks.push_back(all[c2 - 1]);
}
}
if (picks.empty()) {
Card c = current->takeHandCardAt(idx, true);
cout << "  " << current->name << " 重铸" << cardLabel(c) << "，摸一张牌。" << endl;
current->draw(1);
return;
}
Card usedCard = current->takeHandCardAt(idx, true);
noteCardUsed(current, usedCard, NULL);
cout << current->name << " 使用了" << cardLabel(usedCard) << "！" << endl;
for (size_t i = 0; i < picks.size(); ++i) {
Player* p = picks[i];
if (p == NULL || p->isDead) continue;
if (resolveWuxie(p, CARD_TIESUO)) {
cout << "  【铁索连环】对 " << p->name << " 的结算被抵消。" << endl;
continue;
}
p->chained = !p->chained;
cout << "  " << p->name << (p->chained ? " 被【铁索连环】横置。" : " 被重置。") << endl;
}
}
