#include "player.h"
#include "game.h"
#include "general.h"
#include "ai.h"
#include "console.h"
using namespace std;

 // 武将接口（预留）：默认绑定无技能武将
Player::Player(string n, int health, bool ai, Game* g)
: name(n), hp(health), maxHp(health), hasUsedJiu(false),
isJiuActive(false), luoyiActive(false), identity(ID_NONE), isLord(false), lordStance(0),
usedShaThisTurn(false), rendenGiven(0), rendenHealed(false), jieyinUsed(false),
qingnangUsed(false), lijianUsed(false), fanjianUsed(false), jijiangTried(false), aiTriedMask(0), aiDifficulty(AI_TACTICAL),
isAI(ai), shaUsedCount(0), zhihengUsed(false),
totalDrawn(0), totalUsed(0), gainedCount(0),
chained(false), ignoreArmorNow(false), isDead(false), handFresh(false), shownCount(-1),
seat(0), team(0), distMod(0), defDistMod(0), game(g),
general(GeneralRegistry::get(0)) {
for (int i = 0; i < CARD_TYPE_COUNT; ++i) {
leftByType[i] = 0;
consumedByType[i] = 0;
}
}

// 统一的“获得一张牌”入口：摸牌(fromDraw=true) 计入 totalDrawn；顺手等非摸牌获得计入 gainedCount；
// 同步维护 handFresh，避免各处直接 push_back 漏掉账本或 UI 状态
void Player::gainCard(const Card& c, bool fromDraw) {
handCards.push_back(c);
if (fromDraw) totalDrawn++; else gainedCount++;
handFresh = false;
}

// 绑定武将（预留接口）：体力上限随武将调整
void Player::setGeneral(General* g) {
if (g == NULL) return;
general = g;
maxHp = g->maxHp() + (isLord ? 1 : 0); // 主公体力上限 +1（身份局）
if (hp > maxHp) hp = maxHp;
}

string Player::generalName() const { return (general != NULL) ? general->name() : string("无名武将"); }

                // 【八卦阵】判定（判定牌取自真牌堆）
// 装备槽状态查询（取代原先散装的 weapon/armor int 字段）
bool Player::hasWeapon() const { return weapon.has_value(); }

bool Player::hasArmor() const { return armor.has_value(); }

int Player::weaponType() const { return weapon ? (int)weapon->type : -1; }

int Player::armorType() const { return armor ? (int)armor->type : -1; }

bool Player::hasOffMount() const { return offMount.has_value(); }

bool Player::hasDefMount() const { return defMount.has_value(); }

int Player::offMountType() const { return offMount ? (int)offMount->type : -1; }

int Player::defMountType() const { return defMount ? (int)defMount->type : -1; }

void Player::heal(int amount) {
hp = min(hp + amount, maxHp);
cout << name << " 回复了 " << amount << " 点体力。当前体力: " << hp << endl;
}

// 玩家自己选择要打出的一张响应牌（0 表示不打出；输入流结束返回 -1）
// 玩家自己选择要打出的一张响应牌：返回候选序号（0 表示不打出；输入流结束返回 -1）
int Player::pickResponseCard(const vector<int>& cands, const string& prompt,
const vector<string>* tags) {
cout << prompt << endl;
for (size_t k = 0; k < cands.size(); ++k) {
if (cands[k] < 0) {
// 伪选项（如【丈八蛇矛】两牌当杀），没有对应手牌下标，不能去索引 handCards
string tag = (tags != NULL && k < tags->size()) ? (*tags)[k] : string("转化");
cout << "   " << (k + 1) << ". 【" << tag << "】两张手牌当【杀】打出" << endl;
continue;
}
int ownN = (game != NULL) ? game->ownCardCount(this) : (int)handCards.size();
if (cands[k] >= ownN) { // 【边界检查】候选编号必须仍在自己的牌（手牌/装备区）范围内
cout << "   " << (k + 1) << ". （无效选项：牌编号越界）" << endl;
continue;
}
Card c;
bool got = false;
if (game != NULL) got = game->ownCardAt(this, cands[k], c);
else if (cands[k] < (int)handCards.size()) { c = handCards[cands[k]]; got = true; }
if (!got) {
cout << "   " << (k + 1) << ". （无效选项：找不到对应牌）" << endl;
continue;
}
cout << "   " << (k + 1) << "." << cardLabel(c) << "(" << (c.red ? "红色" : "黑色") << ")"
<< (cands[k] >= (int)handCards.size() ? "（装备区）" : "");
if (tags != NULL && k < tags->size() && !(*tags)[k].empty()) {
cout << "  ← 技能【" << (*tags)[k] << "】转化";
}
cout << endl;
}
cout << "   0. 不打出" << endl;
cout << "  输入: ";
int choice = 0; bool eof = false;
if (!menuReadChoice(0, (int)cands.size(), choice, eof)) return -1;
if (choice == 0) return -1;
return choice - 1;
}

// 响应【杀】/【闪】：玩家自己选打哪张、是否发动【八卦阵】、或不出；AI 自动决策
// 武将技能（武圣 / 龙胆）可以把其他牌当【杀】/【闪】打出；【丈八蛇矛】两张手牌当【杀】也可用于响应
// 官方：【八卦阵】判定为黑色（失败）后，仍可继续从手牌打出【闪】
// 【无双】适配：需要连续打出 need 张同名牌才能完成响应（官方 FAQ：八卦阵可判定两次，
// 但第一次判定为黑色时必须先打出一张【闪】才能再发动第二次；只打出 1 张仍会受伤）
// 单次响应（含主公技）：先按常规方式响应（手牌 / 转化 / 八卦阵 / 丈八蛇矛），
// 常规方式响应失败后，若该角色拥有主公技【护驾】（需【闪】）或【激将】（需【杀】），
// 则向同势力其他角色求助（视为由主公使用或打出）。出【杀】响应会记录到【克己】判定标记。
static bool respondOnceWithLordSkill(Player* p, CardType requiredType) {
bool ok = p->respondOnce(requiredType);
if (ok) {
if (requiredType == CARD_SHA && p->game != NULL && p->game->isInOwnPlayPhase(p)) p->usedShaThisTurn = true;
return true;
}
if (p->game == NULL) return false;
if (requiredType == CARD_SHAN && p->game->hasHujiaActive(p)) {
return p->game->askHujia(p);
}
if (requiredType == CARD_SHA && p->game->hasJijiangActive(p)) {
if (p->game->askJijiang(p, NULL, NULL)) {
if (p->game->isInOwnPlayPhase(p)) p->usedShaThisTurn = true;
return true;
}
}
return false;
}

bool Player::respondWithCard(CardType requiredType, int need) {
if (need <= 1) return respondOnceWithLordSkill(this, requiredType);
string reqName = (requiredType == CARD_SHAN) ? "闪" : "杀";
int ok = 0;
for (int k = 0; k < need; ++k) {
if (!respondOnceWithLordSkill(this, requiredType)) break;
++ok;
}
if (ok < need) {
cout << "  " << name << " 只打出 " << ok << " 张【" << reqName << "】，不足 " << need
<< " 张，响应失败！" << endl;
return false;
}
return true;
}

bool Player::respondOnce(CardType requiredType) {
string reqName = (requiredType == CARD_SHAN) ? "闪" : "杀";
vector<int> cands;
vector<string> tags;
for (size_t i = 0; i < handCards.size(); ++i) {
if (handCards[i].type == requiredType) { cands.push_back((int)i); tags.push_back(""); }
}
if (general != NULL) {
for (size_t i = 0; i < handCards.size(); ++i) {
if (handCards[i].type == requiredType) continue;
bool ok = (requiredType == CARD_SHA) ? general->canActAsSha(handCards[i])
: general->canActAsShan(handCards[i]);
if (ok) { cands.push_back((int)i); tags.push_back(requiredType == CARD_SHA ? general->convertTag() : general->shanTag()); }
}
// 官方 FAQ：关羽【武圣】可用装备区里的红色牌当【杀】打出（响应南蛮/决斗/借刀等）
if (requiredType == CARD_SHA && general->canConvertFromEquip() && game != NULL) {
int hs = (int)handCards.size();
int n = game->ownCardCount(this);
for (int r = hs; r < n; ++r) {
Card c;
if (!game->ownCardAt(this, r, c)) continue;
if (c.type == CARD_SHA) continue;
if (general->canActAsSha(c)) { cands.push_back(r); tags.push_back(general->convertTag()); }
}
}
}
bool canBagua = (requiredType == CARD_SHAN && armorType() == CARD_BAGUA_ZHEN && !ignoreArmorNow);
bool canZhangba = (requiredType == CARD_SHA && weaponType() == CARD_ZHANGBA_MAO && (int)handCards.size() >= 2);
if (cands.empty() && !canBagua && !canZhangba) {
cout << name << " 手中没有【" << reqName << "】，无法响应！" << endl;
return false;
}
int idx = -1;
int pickK = -1;
bool useBagua = false;
bool useZhangbaAI = false;
// AI 挑响应牌：优先打出本体牌；只有转化牌时挑保留价值最低的那张
// （如甄姬【倾国】优先用黑闪电/黑铁索/黑装备当【闪】，不烧黑杀/黑酒；关羽【武圣】同理）
auto pickAICandidate = [&]() -> int {
if (cands.empty()) return -1;
int realK = -1;
for (size_t k = 0; k < cands.size(); ++k) {
if (tags[k].empty()) { realK = (int)k; break; }
}
if (realK >= 0) return realK;
int best = 0, bestV = 100000;
for (size_t k = 0; k < cands.size(); ++k) {
CardType ct = CARD_SHA;
Card tmp;
if (game != NULL && game->ownCardAt(this, cands[k], tmp)) ct = tmp.type;
else if (cands[k] >= 0 && cands[k] < (int)handCards.size()) ct = handCards[cands[k]].type;
int v = cardKeepValue(this, ct);
if (v < bestV) { bestV = v; best = (int)k; }
}
return best;
};
if (isAI) {
if (canBagua) {
// 【AI 加强】装备【八卦阵】时先免费判定（红色直接视为打出【闪】）；判定失败后再自动打出手牌
useBagua = true;
} else if (!cands.empty()) {
pickK = pickAICandidate();
idx = cands[pickK];
} else if (canZhangba) {
useZhangbaAI = true;
} else {
useBagua = true;
}
} else {
if (canBagua) {
cout << "  需要响应【" << reqName << "】（你装备了【八卦阵】）:" << endl;
cout << "   1. 打出手中的牌" << (cands.empty() ? "（当前没有）" : "") << endl;
cout << "   2. 发动【八卦阵】判定（红色视为打出【闪】；判定失败后仍可继续出【闪】）" << endl;
cout << "   0. 不响应" << endl;
cout << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, 2, c, eof)) return false;
if (c == 0) { cout << "  " << name << " 选择不响应。" << endl; return false; }
if (c == 2) {
useBagua = true;
} else if (cands.empty()) {
cout << "  你手中没有【" << reqName << "】，无法打出。" << endl;
return false;
} else {
pickK = pickResponseCard(cands, "  请选择要打出的【" + reqName + "】:", &tags);
if (pickK >= 0) idx = cands[pickK];
}
} else {
if (canZhangba) { cands.push_back(-2); tags.push_back("丈八蛇矛"); } // 伪选项：两牌当【杀】
pickK = pickResponseCard(cands, "  需要打出一张【" + reqName + "】响应:", &tags);
if (pickK >= 0) idx = cands[pickK];
}
}
if (useBagua) {
if (baguaJudge()) return true;
if (cands.empty()) {
cout << "  【八卦阵】判定失败，" << name << " 手中没有【" << reqName << "】，无法继续响应。" << endl;
return false;
}
if (isAI) {
pickK = pickAICandidate();
idx = cands[pickK];
} else {
cout << "  【八卦阵】判定失败，仍可从手牌打出【" << reqName << "】:" << endl;
pickK = pickResponseCard(cands, "  请选择要打出的【" + reqName + "】:", &tags);
if (pickK < 0) { cout << "  " << name << " 选择不打出【" << reqName + "】。" << endl; return false; }
idx = cands[pickK];
}
}
if (idx == -1) {
cout << "  " << name << " 选择不打出【" << reqName << "】。" << endl;
return false;
}
if (idx == -2) {
// 玩家发动【丈八蛇矛】响应：两张手牌当【杀】打出
cout << "  【丈八蛇矛】：请选择两张手牌当【杀】打出（输入 0 取消）:" << endl;
int first = -1, second = -1;
for (int k = 0; k < 2; ++k) {
cout << "   选择第 " << (k + 1) << " 张:" << endl;
for (size_t i = 0; i < handCards.size(); ++i) {
if ((int)i == first) continue;
cout << "   " << (i + 1) << ". " << cardLabel(handCards[i]) << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int ch = 0; bool eof2 = false;
if (!menuReadChoice(0, (int)handCards.size(), ch, eof2) || ch == 0 || ch - 1 == first) {
cout << "  " << name << " 放弃发动【丈八蛇矛】。" << endl;
return false;
}
if (k == 0) first = ch - 1; else second = ch - 1;
}
if (first > second) swap(first, second);
cout << "  " << name << " 发动【丈八蛇矛】，将" << cardLabel(handCards[first]) << "、"
<< cardLabel(handCards[second]) << " 当【杀】打出！" << endl;
takeHandCardAt(second, true);
takeHandCardAt(first, true);
return true;
}
if (useZhangbaAI) {
// AI：两牌当【杀】响应，尽量烧掉最不值钱的牌（桃/闪/无懈/酒留作保命）
int i1 = -1, i2 = -1;
for (int k = 0; k < 2; ++k) {
int best = -1, bestW = 1000;
for (size_t i = 0; i < handCards.size(); ++i) {
if ((int)i == i1 || (int)i == i2) continue;
CardType t = handCards[i].type;
int w = 40;
if (t == CARD_TAO || t == CARD_WUXIE) w = 95;
else if (t == CARD_SHAN || t == CARD_JIU) w = 80;
else if (t == CARD_SHA) w = 55;
if (w < bestW) { bestW = w; best = (int)i; }
}
if (k == 0) i1 = best; else i2 = best;
}
if (i1 < 0 || i2 < 0) return false;
if (i1 > i2) swap(i1, i2);
cout << "  AI " << name << " 发动【丈八蛇矛】，将" << cardLabel(handCards[i1]) << "、"
<< cardLabel(handCards[i2]) << " 当【杀】打出！" << endl;
takeHandCardAt(i2, true);
takeHandCardAt(i1, true);
return true;
}
Card playedCard;
bool gotPlayed = false;
if (game != NULL) gotPlayed = game->ownCardAt(this, idx, playedCard);
else if (idx >= 0 && idx < (int)handCards.size()) { playedCard = handCards[idx]; gotPlayed = true; }
if (!gotPlayed) {
cout << "  " << name << " 选择的牌无效，响应失败。" << endl;
return false;
}
bool fromEquip = (idx >= (int)handCards.size());
if (pickK >= 0 && !tags[pickK].empty()) {
cout << "  " << name << " 发动【" << tags[pickK] << "】，将" << cardLabel(playedCard)
<< " 当【" << reqName << "】打出。" << endl;
} else {
cout << name << " 打出了" << (fromEquip ? "装备区的" : "手牌: ") << cardLabel(playedCard) << endl;
}
if (fromEquip) game->takeOwnCardAt(this, idx, true, false);
else takeHandCardAt(idx, true);
return true;
}

int Player::findCard(CardType type) {
for (size_t i = 0; i < handCards.size(); ++i) {
if (handCards[i].type == type) return (int)i;
}
return -1;
}

// 统计手中某类牌的数量（供 AI 决策用）
int Player::countCard(CardType type) {
int n = 0;
for (size_t i = 0; i < handCards.size(); ++i) {
if (handCards[i].type == type) ++n;
}
return n;
}

// 手牌 + 装备区 + 判定区的总牌数（官方：拆/牵/寒冰剑可处理“区域内的一张牌”，判定区也算区域）
int Player::totalCards() {
return (int)handCards.size() + ((hasWeapon()) ? 1 : 0) + ((hasArmor()) ? 1 : 0)
+ ((hasOffMount()) ? 1 : 0) + ((hasDefMount()) ? 1 : 0) + (int)judgeArea.size();
}

// 从手牌区取走一张牌并记录全局账本
// consumed=true 表示进入弃牌堆/已结算消耗；false 表示只是转移到其他区域（如装备区/被牵走）
Card Player::takeHandCardAt(int idx, bool consumed) {
// 【边界检查】所有移除手牌的路径都汇聚到这里：越界不再 UB，而是报错并拒绝操作
if (idx < 0 || idx >= (int)handCards.size()) {
std::cerr << "[边界检查] " << name << " takeHandCardAt 越界: idx=" << idx
<< " 手牌数=" << handCards.size() << std::endl;
return Card();
}
Card c = handCards[idx];
pruneKnownAfterLeave(this, c); // 牌离开手牌 → 对手的“明牌记忆”同步移除
totalUsed++;
leftByType[(int)c.type]++;
if (consumed) {
consumedByType[(int)c.type]++;
putToDiscard(c); // 进入弃牌堆，等待牌堆抽空后循环洗回
}
handCards.erase(handCards.begin() + idx);
handFresh = false;
// 【陆逊·连营】失去最后的手牌时（使用/打出/弃置/被顺走被拆/置入装备区等均走本函数）；阵亡清牌时不触发
if (handCards.empty() && !isDead && general != NULL) general->onLoseLastHandCard(this);
return c;
}

// 使用/打出一张手牌（计入消耗）
void Player::removeCard(CardType type) {
int idx = findCard(type);
if (idx != -1) takeHandCardAt(idx, true);
}

bool Player::hasJudgeCard(CardType type) {
for (size_t i = 0; i < judgeArea.size(); ++i) {
if (judgeArea[i].type == type) return true;
}
return false;
}

// 手牌展示顺序：基本牌 → 锦囊牌 → 装备牌 → 响应牌；同组保持原有手牌下标顺序
vector<int> handDisplayOrder(const Player* p) {
vector<int> order;
if (p == NULL) return order;
vector<int> groups[4];
for (size_t i = 0; i < p->handCards.size(); ++i) {
CardType t = p->handCards[i].type;
int g;
if (isResponseCardType(t)) g = 3;
else if (isEquipCard(t)) g = 2;
else if (isBasicCardType(t)) g = 0;
else g = 1;
groups[g].push_back((int)i);
}
for (int g = 0; g < 4; ++g)
for (size_t k = 0; k < groups[g].size(); ++k) order.push_back(groups[g][k]);
return order;
}

void Player::showHandCards() {
cout << "\n┌─ 【" << name << " 的手牌】 共 " << handCards.size() << " 张" << endl;
if (handCards.empty()) {
cout << "│   （无手牌）" << endl;
} else {
const char* groupNames[4] = { "基本牌", "锦囊牌", "装备牌", "响应牌（闪 / 无懈可击）" };
vector<int> order = handDisplayOrder(this);
int no = 0;
int lastGroup = -1;
for (size_t k = 0; k < order.size(); ++k) {
const Card& c = handCards[order[k]];
int g;
if (isResponseCardType(c.type)) g = 3;
else if (isEquipCard(c.type)) g = 2;
else if (isBasicCardType(c.type)) g = 0;
else g = 1;
if (g != lastGroup) { cout << "│ [" << groupNames[g] << "]" << endl; lastGroup = g; }
++no;
cout << "│   " << no << ". " << cardLabel(c) << "  " << (c.red ? "红" : "黑");
if (c.type == CARD_SHA) {
// 手牌面板明确标注【杀】的属性：普通 / 火 / 雷
if (c.attr == ELEM_FIRE) cout << "·火属性杀（火焰伤害，藤甲+1）";
else if (c.attr == ELEM_THUNDER) cout << "·雷属性杀（雷电伤害）";
else cout << "·普通杀";
}
if (c.type == CARD_SHAN || c.type == CARD_WUXIE) cout << " ·响应牌（不可主动打出）";
cout << endl;
}
}
cout << "├─ 装备区: ";
if (!hasWeapon() && !hasArmor() && !hasOffMount() && !hasDefMount()) cout << "无";
else {
if (hasWeapon()) cout << "武器 " << cardLabel(*weapon) << "（攻击范围 " << weaponRangeOf(weapon->type) << "）  ";
if (hasArmor()) cout << "防具 " << cardLabel(*armor) << "  ";
if (hasOffMount()) cout << "进攻马 " << cardLabel(*offMount) << "（距离-1）  ";
if (hasDefMount()) cout << "防御马 " << cardLabel(*defMount) << "（距离+1）";
}
cout << endl;
cout << "├─ 体力: " << hp << "/" << maxHp << " " << hpBar(hp, maxHp);
if (chained) cout << "  【横置】";
cout << endl;
cout << "└─ 判定区: ";
if (judgeArea.empty()) cout << "无";
else { for (size_t i = 0; i < judgeArea.size(); ++i) cout << cardLabel(judgeArea[i]) << " "; }
cout << endl;
handFresh = true;
shownCount = (int)handCards.size();
}

// 牌离开手牌时，移除对手对本角色的“已知手牌”记录（按 类型+花色+点数 精确匹配）
void pruneKnownAfterLeave(Player* owner, const Card& c) {
if (owner == NULL || owner->game == NULL) return;
// 多人模式：所有其他座位上的角色都可能记录了这张“已知手牌”，逐一清理。
// 【修复】按物理实体 uid 精确匹配（牌堆里有两张牌面完全相同的【杀】），
// 并删除全部匹配项（倒序删除避免下标偏移/遗留重复记忆）。
vector<Player*>& seats = owner->game->seatOrder;
for (size_t s = 0; s < seats.size(); ++s) {
Player* other = seats[s];
if (other == NULL || other == owner) continue;
for (size_t i = other->knownOppHand.size(); i-- > 0; ) {
if (samePhysicalCard(other->knownOppHand[i], c)) {
other->knownOppHand.erase(other->knownOppHand.begin() + i);
if (i < other->knownOppOwner.size()) other->knownOppOwner.erase(other->knownOppOwner.begin() + i);
}
}
}
}

// ==================== Player 与真牌堆交互 ====================
bool Player::baguaJudge() {
if (armorType() != CARD_BAGUA_ZHEN || ignoreArmorNow) return false;
Card jc = game->flipJudgeCardFor(this, JUDGE_BAGUA); // 含司马懿【鬼才】改判、郭嘉【天妒】获得此判定牌
cout << "  " << name << " 的【八卦阵】判定牌: " << cardLabel(jc) << endl;
if (jc.red) {
cout << "  判定为红色，【八卦阵】视为打出一张【闪】！" << endl;
return true;
}
cout << "  判定为黑色，【八卦阵】失效。" << endl;
return false;
}
void Player::putToDiscard(const Card& c) {
game->discardPile.push_back(c);
}
void Player::draw(int count) {
for (int i = 0; i < count; ++i) {
Card c = game->drawOneCard(); // 从真牌堆无放回抽取，抽空自动循环弃牌堆
gainCard(c, true);
}
handFresh = false;
cout << name << " 摸了 " << count << " 张牌。" << endl;
if (!isAI) showHandCards();
}
// ==================== 伤害结算 ====================
void Player::takeDamage(int damage, int elem) {
// 【藤甲】锁定技：每次受到火焰伤害+1（覆盖火杀/火攻/铁索传导；【青釭剑】无视防具时不生效）
if (armorType() == CARD_TENGJIA && elem == ELEM_FIRE && !ignoreArmorNow) {
cout << name << " 的【藤甲】被火焰克制，火焰伤害+1！" << endl;
damage += 1;
}
// 【白银狮子】锁定技：伤害大于1时改为1（【青釭剑】可无视防具）
if (armorType() == CARD_BAIYIN_SHI && damage > 1 && !ignoreArmorNow) {
cout << name << " 的【白银狮子】将 " << damage << " 点伤害减免为 1 点。" << endl;
damage = 1;
}
hp -= damage;
cout << name << " 受到 " << damage << " 点"
<< (elem == ELEM_FIRE ? "火焰" : (elem == ELEM_THUNDER ? "雷电" : ""))
<< "伤害！当前体力: " << hp << endl;
// 公开行为信念：伤害来源对受伤者的攻击行为（身份局由 Game::recordPublicAction 折算到 lordStance）
if (game != NULL) game->recordPublicAction(game->currentDamageSource, this, -10 * damage);
// 【规则修复】官方结算顺序：受到伤害 → 体力扣减 → 若处于连环状态受属性伤害先解除自身连环状态 →
// 若体力 ≤ 0 先进行濒死结算（求桃）；存活后才触发“受到伤害后”技能（郭嘉【遗计】 / 曹操【奸雄】）；阵亡则不再发动。
bool triggerChain = (game != NULL && elem != ELEM_NONE && chained && !game->chainLock);
if (triggerChain) chained = false; // 官方规则：处于连环状态的角色受到属性伤害时，先解除该角色连环状态
if (hp <= 0) {
game->resolveDyingState(this);
}
if (!isDead && general != NULL) general->onDamaged(this, damage, elem);
// 【铁索连环】：横置角色受到属性伤害时，传导给其他横置角色，随后所有受传导影响的角色均重置（解除横置）
// 【规则修复·官方规则集 3.0】结算完毕后触发连环：从当前回合角色开始按行动顺序依次检测全场角色，
// 仅对“检测时仍处于连环状态”的角色结算传导伤害；即使最初受伤的角色阵亡，连环仍会继续触发。
if (triggerChain) {
int baseDamage = damage; // 传导伤害值固定为起点角色实际受到的伤害值；各人藤甲/白银狮子只修正自己，不改变后续数值
Player* start = game->currentTurnPlayer != NULL ? game->currentTurnPlayer : this;
vector<Player*> order = game->alivePlayersInOrder(start);
for (size_t i = 0; i < order.size(); ++i) {
Player* other = order[i];
if (other == NULL || other == this || other->isDead || !other->chained) continue; // 实时检测连环状态
// 身份局：主公阵亡后胜负已分，立即中止后续连环传导结算
if (game->isIdentityMode() && game->mode != NULL && game->mode->isGameOver(game)) {
cout << "  【铁索连环】身份局胜负已分，中止后续传导。" << endl;
break;
}
cout << "  【铁索连环】传导：" << other->name << " 同样受到 " << baseDamage << " 点"
<< (elem == ELEM_FIRE ? "火焰" : "雷电") << "伤害！" << endl;
other->chained = false; // 被传导者先解除横置，连环伤害不再二次传导
game->chainLock = true;
other->takeDamage(baseDamage, elem);
game->chainLock = false;
}
cout << "  【铁索连环】结算完毕，" << name << (isDead ? " 已阵亡" : " 解除横置") << "。" << endl;
}
}
