#include "game.h"
#include "console.h"
#include "ai.h"
#include "ai_view.h"
using namespace std;

// ==================== 标准版扩展武将：主动技能实现 ====================
// 孙权【制衡】：出牌阶段限一次，弃置任意张手牌，然后摸等量的牌（AI 自动挑低价值手牌）
bool Game::useZhihengSkill(Player* current) {
if (current == NULL || current->isDead) return false;
if (current->zhihengUsed) {
if (!current->isAI) cout << "  【制衡】本回合已经发动过了（每回合限一次）。" << endl;
return false;
}
// r 编号统一：手牌 0..hs-1；装备区按现有顺序紧接其后（与 takeOwnCardAt/discardOwnCardAt 一致）
const char* eqName[4] = { "武器", "防具", "进攻马", "防御马" };
std::optional<Card>* eqSlots[4] = { &current->weapon, &current->armor, &current->offMount, &current->defMount };
auto labelOfR = [&](int r) -> string {
int hs = (int)current->handCards.size();
if (r >= 0 && r < hs) return cardLabel(current->handCards[r]);
int eq = r - hs;
for (int k = 0; k < 4; ++k) {
if (!eqSlots[k]->has_value()) continue;
if (eq == 0) return string(eqName[k]) + " " + cardLabel(**eqSlots[k]);
--eq;
}
return string("?");
};
vector<int> picks;
if (current->isAI) {
Player* foe = isMultiPlayerMode() ? aiPickPrimaryEnemy(current) : otherPlayer(current);
picks = aiPickZhihengCards(current, foe);
if (picks.empty()) return false;
cout << "AI 决策(制衡)：弃置 " << picks.size() << " 张牌（";
for (size_t k = 0; k < picks.size(); ++k) {
if (k > 0) cout << "、";
cout << labelOfR(picks[k]);
}
cout << "），摸等量的牌。" << endl;
} else {
cout << "\n  【制衡】出牌阶段限一次：弃置任意张牌（手牌或装备区的牌），然后摸等量的牌。" << endl;
while (true) {
vector<int> rest;
int hs = (int)current->handCards.size();
for (int i = 0; i < hs; ++i) rest.push_back(i);
for (int k = 0; k < 4; ++k) if (eqSlots[k]->has_value()) rest.push_back(equipZoneIndex(current, k));
vector<int> avail;
for (size_t k = 0; k < rest.size(); ++k) {
bool picked = false;
for (size_t j = 0; j < picks.size(); ++j) if (picks[j] == rest[k]) picked = true;
if (!picked) avail.push_back(rest[k]);
}
cout << "  已选 " << picks.size() << " 张要弃置；剩余可选的牌:" << endl;
for (size_t k = 0; k < avail.size(); ++k) {
cout << "   " << (k + 1) << ". " << labelOfR(avail[k]) << endl;
}
cout << "   0. 确认弃置 " << picks.size() << " 张并摸等量的牌（未选牌时取消发动）" << endl;
cout << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, (int)avail.size(), c, eof)) break; // 输入流结束等同确认
if (c == 0) break;
picks.push_back(avail[c - 1]);
}
if (picks.empty()) { cout << "  未选择任何牌，取消发动【制衡】。" << endl; return false; }
}
sort(picks.rbegin(), picks.rend()); // 倒序移除：先装备（r 较大）后手牌，避免编号偏移
for (size_t k = 0; k < picks.size(); ++k) {
Card dc = takeOwnCardAt(current, picks[k], true);
cout << "  弃置了" << cardLabel(dc) << endl;
}
current->draw((int)picks.size());
current->zhihengUsed = true;
return true;
}

// 黄盖【苦肉】：出牌阶段，失去 1 点体力，然后摸两张牌（可多次）
bool Game::useKurouSkill(Player* current) {
if (current == NULL || current->isDead) return false;
if (!current->isAI) {
if (!confirm(current, "是否发动【苦肉】（失去 1 点体力，然后摸两张牌）?")) return false;
}
cout << current->name << " 发动【苦肉】，失去 1 点体力。" << endl;
current->hp -= 1;
cout << "  当前体力: " << current->hp << "/" << current->maxHp << endl;
if (current->hp <= 0) {
resolveDyingState(current); // 体力归零进入濒死；被救回后继续摸牌
if (current->isDead) return true;
}
current->draw(2);
return true;
}

// 玩家从自己的手牌或装备区选择一张满足条件的牌；返回统一 r 编号（接 takeOwnCardAt），取消/无牌返回 -1
template <typename Pred>
static int playerPickOwnCardIf(Player* p, const string& title, Pred pred) {
if (p == NULL) return -1;
const char* eqName[4] = { "武器", "防具", "进攻马", "防御马" };
std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
vector<int> rs;
vector<string> labels;
for (size_t i = 0; i < p->handCards.size(); ++i) {
if (!pred(p->handCards[i])) continue;
rs.push_back((int)i);
labels.push_back(cardLabel(p->handCards[i]));
}
int r = (int)p->handCards.size();
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if (pred(**slots[k])) {
rs.push_back(r);
labels.push_back(string(eqName[k]) + " " + cardLabel(**slots[k]));
}
++r;
}
if (rs.empty()) return -1;
cout << title << endl;
for (size_t k = 0; k < labels.size(); ++k) cout << "   " << (k + 1) << ". " << labels[k] << endl;
cout << "   0. 取消" << endl << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, (int)rs.size(), c, eof) || c == 0) return -1;
return rs[c - 1];
}

// 甘宁【奇袭】（玩家交互）：选一张黑色手牌当【过河拆桥】使用
bool Game::useQixiSkill(Player* current, Player* opponent) {
(void)opponent;
if (current == NULL || current->isDead) return false;
// 官方：奇袭可用“一张黑色牌”（手牌或装备区）当【过河拆桥】
int r = playerPickOwnCardIf(current, "  【奇袭】请选择一张黑色牌（手牌或装备区）当【过河拆桥】使用:",
[](const Card& c) { return !c.red; });
if (r == -1) { cout << "  取消发动【奇袭】（或没有黑色牌）。" << endl; return false; }
Player* tg = playerPickTarget(current, CARD_GUOHECHAIQIAO);
if (tg == NULL) return false;
useQixiAsGuohe(current, tg, r);
return true;
}

// 用一张黑色牌（r：手牌或装备区）当【过河拆桥】对 target 结算（甘宁【奇袭】）
void Game::useQixiAsGuohe(Player* current, Player* target, int idx) {
if (current == NULL || target == NULL) return;
Card src = takeOwnCardAt(current, idx, true, false); // 离开手牌/装备区并进入弃牌堆（装备离开触发白银狮子/枭姬）
if (src.uid == 0) return;
recordPublicAction(current, target, -3);
cout << current->name << " 发动【奇袭】，将" << cardLabel(src) << " 当【过河拆桥】对 " << target->name << " 使用！" << endl;
if (resolveWuxie(target, CARD_GUOHECHAIQIAO)) return;
int pick = -1;
if (current->isAI) {
pick = aiPickTargetZone(target, false, current);
} else {
pick = playerPickTargetZone(target, "  请选择要弃置对手的哪一张牌:");
}
if (pick == -1 || !takeCardByIndex(target, pick, false, current)) cout << "  对方没有牌可拆！" << endl;
}

// ==================== 大乔【国色】：方块手牌当【乐不思蜀】使用 ====================
// AI 挑一张适合当【乐不思蜀】的方块牌（r 编号：手牌或装备区）：
// 优先手牌（跳过【桃】【闪】【无懈可击】等保命牌，取保留价值最低者）；
// 没有合适手牌时才考虑装备区里的方块牌（按装备槽位价值评估，避免把关键装备当掉）。
int Game::aiPickGuoseCard(Player* current, Player* opponent, bool targetingAllyJudge) {
(void)opponent; (void)targetingAllyJudge;
if (current == NULL) return -1;
int best = -1, bestVal = 100000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
const Card& c = current->handCards[i];
if (c.suit != SUIT_DIAMOND) continue;
if (c.type == CARD_TAO || c.type == CARD_SHAN || c.type == CARD_WUXIE) continue;
int v = aiKeepValue(current, c.type);
if (v < bestVal) { bestVal = v; best = (int)i; }
}
if (best != -1) return best;
const std::optional<Card>* slots[4] = { &current->weapon, &current->armor, &current->offMount, &current->defMount };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
const Card& c = **slots[k];
if (c.suit != SUIT_DIAMOND) continue;
int v = aiEquippedCardKeepValue(current, k, c) + 10; // 装备优先保留，仅在没有可用手牌时考虑
if (v < bestVal) { bestVal = v; best = equipZoneIndex(current, k); }
}
return best;
}
// 大乔【国色】（玩家交互）：选一张方块手牌当【乐不思蜀】使用
bool Game::useGuoseSkill(Player* current, Player* opponent) {
(void)opponent;
if (current == NULL || current->isDead) return false;
// 官方 FAQ：国色可以用装备区里的方块牌当【乐不思蜀】
int r = playerPickOwnCardIf(current, "  【国色】请选择一张方块牌（手牌或装备区）当【乐不思蜀】使用:",
[](const Card& c) { return c.suit == SUIT_DIAMOND; });
if (r == -1) { cout << "  取消发动【国色】（或没有方块牌）。" << endl; return false; }
Player* tg = playerPickTarget(current, CARD_LEBUSISHU);
if (tg == NULL) return false;
useGuoseAsLebu(current, tg, r);
return true;
}
// 用一张方块牌（r：手牌或装备区）当【乐不思蜀】对 target 结算（大乔【国色】）
void Game::useGuoseAsLebu(Player* current, Player* target, int idx) {
if (current == NULL || target == NULL) return;
int hs = (int)current->handCards.size();
int equipCount = (current->hasWeapon() ? 1 : 0) + (current->hasArmor() ? 1 : 0)
+ (current->hasOffMount() ? 1 : 0) + (current->hasDefMount() ? 1 : 0);
if (idx < 0 || idx >= hs + equipCount) return; // 【边界检查】非法 r
if (qianxunBlocks(target, CARD_LEBUSISHU)) {
cout << "  【谦逊】" << target->name << " 不能成为【乐不思蜀】的目标，此牌无法对其使用。" << endl;
return;
}
if (target->hasJudgeCard(CARD_LEBUSISHU)) {
cout << "  目标判定区已有【乐不思蜀】！" << endl;
return;
}
Card src = takeOwnCardAt(current, idx, false, false); // 离开手牌/装备区但不进弃牌堆
if (src.uid == 0) return;
cout << current->name << " 发动【国色】，将" << cardLabel(src) << " 当【乐不思蜀】对 " << target->name << " 使用！" << endl;
Card lebu = src;
lebu.physType = (int)src.type; // 记录实体牌型：离场时还原，避免牌堆里永久多出一张“虚拟乐不思蜀”
lebu.type = CARD_LEBUSISHU; // 判定区内按【乐不思蜀】结算（花色点数保留原方块牌）
lebu.name = cardNameOf(CARD_LEBUSISHU, lebu.attr); // 牌名随虚拟牌型更新（原 name 仍是方块牌名）
noteCardUsed(current, lebu, target);
// 官方 FAQ：延时锦囊置入目标判定区时不能被【无懈可击】响应，仅在目标判定阶段生效前询问【无懈可击】（与 useDelayJudge 一致）
target->judgeArea.push_back(lebu);
if (target != current) recordPublicAction(current, target, -4); // 公开对目标贴延时锦囊
}

// ==================== 袁术【庸肆】：场上存活角色所属势力数（X 至少为 1） ====================
int Game::aliveFactionCount() const {
bool seen[4] = { false, false, false, false };
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* p = seatOrder[i];
if (p == NULL || p->isDead || p->general == NULL) continue;
int f = p->general->faction();
if (f >= 0 && f < 4) seen[f] = true;
}
int n = 0;
for (int i = 0; i < 4; ++i) if (seen[i]) ++n;
return (n > 0) ? n : 1;
}

// —— 供武将技能（General 子类）调用的公开接口 ——
int Game::skillEstimateResponse(Player* self, Player* opponent, CardType need) {
return estimateResponse(self, opponent, need);
}

bool Game::skillConfirm(Player* p, const string& q) { return confirm(p, q); }

Card Game::skillFlipJudge(Player* who, int judgeKind) { return flipJudgeCardFor(who, judgeKind); }


// ============================================================================
//                身份局铺路：主公 / 主公技 / 拼点
// ============================================================================
void Game::setLord(Player* p) {
if (p == NULL) return;
if (lordPlayer != NULL && lordPlayer != p && lordPlayer->isLord) {
lordPlayer->isLord = false;
if (lordPlayer->identity == ID_LORD) lordPlayer->identity = ID_NONE;
if (lordPlayer->maxHp > 1) { lordPlayer->maxHp -= 1; if (lordPlayer->hp > lordPlayer->maxHp) lordPlayer->hp = lordPlayer->maxHp; }
}
lordPlayer = p;
if (!p->isLord) {
p->isLord = true;
p->maxHp += 1; // 官方：主公的体力上限 +1，并回复1点体力
p->hp += 1;
}
p->identity = ID_LORD;
invalidateRoleBeliefCache();
cout << "  【主公】" << p->name << "（" << p->generalName() << "）成为主公，体力上限 +1（" << p->hp << "/" << p->maxHp << "）。" << endl;
}

// 为身份局铺路：按人数分配身份。4 人：1主1忠1反1内；5 人：1主1忠2反1内；8 人：1主2忠4反1内；
// 其他人数按通用规则补齐。本次只分配身份字段与主公位，不改变现有 1v1 / 2v2 的胜负判定。
void Game::assignIdentities(int playerCount, int lordSeat) {
int n = (int)seatOrder.size();
if (playerCount > 0 && playerCount < n) n = playerCount;
if (n <= 0) return;
int nLoyal = 1, nRebel = 1, nRene = 0;
if (n == 2) { nLoyal = 0; nRebel = 1; nRene = 0; }
else if (n == 3) { nLoyal = 1; nRebel = 1; nRene = 0; }
else if (n == 4) { nLoyal = 1; nRebel = 1; nRene = 1; }
else if (n == 5) { nLoyal = 1; nRebel = 2; nRene = 1; }
else if (n == 8) { nLoyal = 2; nRebel = 4; nRene = 1; }
else {
nRene = (n >= 4) ? 1 : 0;
nLoyal = 1;
nRebel = n - 1 - nLoyal - nRene;
if (nRebel < 1) { nRebel = 1; nLoyal = n - 2 - nRene; if (nLoyal < 0) nLoyal = 0; }
}
if (lordSeat < 1 || lordSeat > n) lordSeat = 1;
// 清理旧主公与旧身份
for (int i = 0; i < (int)seatOrder.size(); ++i) {
Player* p = seatOrder[i];
if (p == NULL) continue;
if (p->isLord) {
p->isLord = false;
if (p->maxHp > 1) { p->maxHp -= 1; if (p->hp > p->maxHp) p->hp = p->maxHp; }
}
p->identity = ID_NONE;
p->lordStance = 0;
}
lordPlayer = NULL;
vector<Identity> rest;
for (int i = 0; i < nLoyal; ++i) rest.push_back(ID_LOYALIST);
for (int i = 0; i < nRebel; ++i) rest.push_back(ID_REBEL);
for (int i = 0; i < nRene; ++i) rest.push_back(ID_RENEGADE);
for (int i = (int)rest.size() - 1; i > 0; --i) {
int j = rng.below(i + 1);
if (j != i) swap(rest[i], rest[j]);
}
int k = 0;
for (int i = 0; i < n; ++i) {
Player* p = seatOrder[i];
if (p == NULL) continue;
if (i == lordSeat - 1) { setLord(p); continue; }
p->identity = (k < (int)rest.size()) ? rest[k++] : ID_NONE;
}
// 主公身份公开；其余身份只在结算面板揭示（玩家界面保持隐藏）
cout << "  【身份局】" << n << " 人身份分配完成：";
for (int i = 0; i < n; ++i) {
Player* p = seatOrder[i];
if (p == NULL) continue;
if (i > 0) cout << "，";
cout << (i + 1) << "号位 " << p->name << "=" << (p->isLord ? "主公" : "身份未知");
}
invalidateRoleBeliefCache(); // 身份重新分配：清空缓存并按新身份/主公重算
cout << "（其余身份隐藏，结算时揭示）。" << endl;
}

// 身份局胜负归属：
// 主公存活且所有反贼、内奸阵亡 → 主公+忠臣胜；主公阵亡且场上只剩内奸一人 → 内奸胜；主公阵亡其他情况 → 反贼胜
int Game::identityWinner() const {
bool anyIdentity = false;
Player* lord = NULL;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* p = seatOrder[i];
if (p == NULL) continue;
if (p->identity != ID_NONE) anyIdentity = true;
if (p->isLord) lord = p;
}
if (lord == NULL) lord = lordPlayer;
if (!anyIdentity || lord == NULL) return IDW_NONE;
if (!lord->isDead) {
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* p = seatOrder[i];
if (p == NULL || p->isDead) continue;
if (p->identity == ID_REBEL || p->identity == ID_RENEGADE) return IDW_NONE;
}
return IDW_LORD_SIDE;
}
int aliveN = 0; bool onlyRene = true;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* p = seatOrder[i];
if (p == NULL || p->isDead) continue;
++aliveN;
if (p->identity != ID_RENEGADE) onlyRene = false;
}
if (aliveN == 0) return IDW_NONE; // 同归于尽：平局
if (aliveN == 1 && onlyRene) return IDW_RENEGADE;
return IDW_REBELS;
}

// 主公技判定：主公且武将拥有该主公技；或袁术【伪帝】视为拥有当前主公的主公技
static Player* scanLord(const Game* g) {
if (g == NULL) return NULL;
if (g->lordPlayer != NULL) return g->lordPlayer;
for (size_t i = 0; i < g->seatOrder.size(); ++i) {
Player* p = g->seatOrder[i];
if (p != NULL && p->isLord) return p;
}
return NULL;
}

bool Game::hasJijiangActive(Player* p) const {
if (p == NULL || p->general == NULL) return false;
if (p->isLord) return p->general->hasJijiang();
if (p->general->hasWeidi()) {
Player* l = scanLord(this);
return l != NULL && l != p && l->general != NULL && l->general->hasJijiang();
}
return false;
}

bool Game::hasHujiaActive(Player* p) const {
if (p == NULL || p->general == NULL) return false;
if (p->isLord) return p->general->hasHujia();
if (p->general->hasWeidi()) {
Player* l = scanLord(this);
return l != NULL && l != p && l->general != NULL && l->general->hasHujia();
}
return false;
}

bool Game::hasJiuyuanActive(Player* p) const {
if (p == NULL || p->general == NULL) return false;
if (p->isLord) return p->general->hasJiuyuan();
if (p->general->hasWeidi()) {
Player* l = scanLord(this);
return l != NULL && l != p && l->general != NULL && l->general->hasJiuyuan();
}
return false;
}

// 主公技通用实现：按座次询问拥有指定势力的其他存活角色，是否替主公打出一张本体牌（【杀】/【闪】）
static bool askFactionCard(Game* g, Player* lord, CardType need, int wantFaction, const string& skillName, Card* outCard) {
if (g == NULL || lord == NULL || lord->isDead) return false;
vector<Player*> order = g->alivePlayersInOrder(lord);
string cardName = (need == CARD_SHA) ? "杀" : "闪";
for (size_t i = 0; i < order.size(); ++i) {
Player* h = order[i];
if (h == NULL || h->isDead || h == lord || h->general == NULL) continue;
if (h->general->faction() != wantFaction) continue; // 只有同势力角色（蜀=2 / 魏=1 / 吴=3）能响应
vector<int> idxs;
for (size_t k = 0; k < h->handCards.size(); ++k) if (h->handCards[k].type == need) idxs.push_back((int)k);
if (idxs.empty()) continue;
bool provide = false;
if (h->isAI) {
provide = g->aiIsAlly(h, lord);
cout << "AI 决策(" << skillName << ")：" << h->name << (provide ? "响应" : "不响应")
<< " " << lord->name << " 的主公技【" << skillName << "】。" << endl;
} else {
h->showHandCards();
provide = g->confirm(h, "主公技【" + skillName + "】：是否替 " + lord->name + " 打出一张【" + cardName + "】?");
}
if (!provide) continue;
int pickIdx = idxs[0];
if (!h->isAI && idxs.size() > 1) {
int got = g->playerPickHandCard(h, idxs, "  请选择要替主公打出的【" + cardName + "】:", true);
if (got == -1) continue;
pickIdx = got;
}
if (pickIdx < 0 || pickIdx >= (int)h->handCards.size()) continue;
Card c = h->takeHandCardAt(pickIdx, true);
if (outCard != NULL) *outCard = c;
g->recordPublicAction(h, lord, 5); // 公开替主公响应主公技 → 站边偏向主公
cout << "  " << h->name << " 响应主公技【" << skillName << "】，替 " << lord->name << " 打出了" << cardLabel(c) << "！" << endl;
return true;
}
return false;
}

bool Game::askHujia(Player* lord) {
if (lord == NULL || !hasHujiaActive(lord)) return false;
bool ok = askFactionCard(this, lord, CARD_SHAN, 1, "护驾", NULL);
if (!ok) cout << "  没有其他魏势力角色响应【护驾】。" << endl;
return ok;
}

bool Game::askJijiang(Player* lord, int* outShaColor, int* outShaAttr) {
if (lord == NULL || !hasJijiangActive(lord)) return false;
Card c;
bool ok = askFactionCard(this, lord, CARD_SHA, 2, "激将", &c);
if (!ok) { cout << "  没有其他蜀势力角色响应【激将】。" << endl; return false; }
if (outShaColor != NULL) *outShaColor = c.red ? 1 : 0;
if (outShaAttr != NULL) *outShaAttr = c.attr;
return true;
}

// 出牌阶段主动发动【激将】：视为由主公对指定目标使用一张【杀】（不计入手牌消耗，由响应的蜀势力角色打出）
bool Game::useJijiang(Player* lord, Player* opponent) {
if (lord == NULL || lord->isDead || !hasJijiangActive(lord)) return false;
lord->jijiangTried = true;
if (lord->shaUsedCount >= shaLimitFor(lord)) {
if (!lord->isAI) cout << "  本回合【杀】次数已用完，无法发动【激将】。" << endl;
return false;
}
Player* target = opponent;
if (target == NULL || target->isDead) return false;
if (!inShaRange(lord, target)) {
if (!lord->isAI) cout << "  " << target->name << " 不在攻击范围内，无法对其发动【激将】。" << endl;
return false;
}
if (kongchengBlocks(target)) {
if (!lord->isAI) cout << "  " << target->name << " 处于【空城】状态，不能成为【杀】的目标。" << endl;
return false;
}
int color = 1, attr = ELEM_NONE;
if (!askJijiang(lord, &color, &attr)) return false;
lord->shaUsedCount++;
if (isInOwnPlayPhase(lord)) lord->usedShaThisTurn = true;
bool jiuBonus = lord->isJiuActive;
if (jiuBonus) lord->isJiuActive = false;
cout << "  " << lord->name << " 发动主公技【激将】，视为对 " << target->name << " 使用了【杀】！" << endl;
shaStrike(lord, target, color, jiuBonus, attr, NULL);
return true;
}

// ==================== 拼点 ====================
// 官方规则：发起者与目标各以手牌中的一张牌拼点（不能拒绝；没有手牌不能成为拼点目标），
// 同时亮出，点数大者赢；点数相同则发起拼点者输；拼点牌进入弃牌堆。
// 返回：1 发起者赢，0 发起者输，-1 无法拼点。
int Game::pindian(Player* initiator, Player* target) {
if (initiator == NULL || target == NULL || initiator == target
|| initiator->isDead || target->isDead) {
cout << "  【拼点】目标不合法，无法拼点。" << endl;
return -1;
}
if (initiator->handCards.empty() || target->handCards.empty()) {
cout << "  【拼点】" << initiator->name << " 或 " << target->name << " 没有手牌，无法拼点。" << endl;
return -1;
}
int iIdx = -1, tIdx = -1;
if (initiator->isAI) {
iIdx = aiPickPindianCard(initiator, target, true);
} else {
initiator->showHandCards();
vector<int> all;
for (size_t i = 0; i < initiator->handCards.size(); ++i) all.push_back((int)i);
iIdx = playerPickHandCard(initiator, all, "  【拼点】请选择一张手牌作为拼点牌（不能取消）:", false);
if (iIdx == -1) iIdx = 0;
}
if (target->isAI) {
tIdx = aiPickPindianCard(target, initiator, false);
} else {
target->showHandCards();
vector<int> all;
for (size_t i = 0; i < target->handCards.size(); ++i) all.push_back((int)i);
tIdx = playerPickHandCard(target, all, "  【拼点】请选择一张手牌作为拼点牌（不能取消）:", false);
if (tIdx == -1) tIdx = 0;
}
if (iIdx < 0 || iIdx >= (int)initiator->handCards.size()) iIdx = 0;
if (tIdx < 0 || tIdx >= (int)target->handCards.size()) tIdx = 0;
Card ci = initiator->handCards[iIdx];
Card ct = target->handCards[tIdx];
initiator->takeHandCardAt(iIdx, true); // 拼点牌进入弃牌堆
target->takeHandCardAt(tIdx, true);
int pi = (ci.point >= 1 && ci.point <= 13) ? ci.point : 0;
int pt = (ct.point >= 1 && ct.point <= 13) ? ct.point : 0;
cout << "  【拼点】" << initiator->name << " 亮出" << cardLabel(ci) << "（点数 " << pointText(pi)
<< "），" << target->name << " 亮出" << cardLabel(ct) << "（点数 " << pointText(pt) << "）。" << endl;
bool initWin = false;
if (pi > pt) {
initWin = true;
cout << "  【拼点】" << initiator->name << " 点数更大，赢得拼点！" << endl;
} else if (pi < pt) {
initWin = false;
cout << "  【拼点】" << target->name << " 点数更大，赢得拼点！" << endl;
} else {
initWin = false;
cout << "  【拼点】双方点数相同，发起拼点的 " << initiator->name << " 输掉拼点！" << endl;
}
cout << "  拼点牌进入弃牌堆。" << endl;
return initWin ? 1 : 0;
}

// AI 选择拼点牌：优先用“非保命牌”里点数最大的牌争胜；手里全是保命牌时选点数最大的牌
int Game::aiPickPindianCard(Player* p, Player* opp, bool initiator) {
(void)opp; (void)initiator;
if (p == NULL || p->handCards.empty()) return -1;
for (int pass = 0; pass < 2; ++pass) {
int bestIdx = -1, bestPoint = -1, bestVal = 1000;
for (size_t i = 0; i < p->handCards.size(); ++i) {
const Card& c = p->handCards[i];
int v = aiKeepValue(p, c.type);
if (pass == 0 && v >= 75) continue; // 第一轮跳过桃/闪/无懈等保命牌
int pt = (c.point >= 1 && c.point <= 13) ? c.point : 7;
if (pt > bestPoint || (pt == bestPoint && v < bestVal)) { bestPoint = pt; bestVal = v; bestIdx = (int)i; }
}
if (bestIdx >= 0) return bestIdx;
}
return 0;
}

// ==================== 孙尚香【枭姬】：失去装备区里的牌后可以摸两张 ====================
void Game::notifyLoseEquipment(Player* p, const Card& c) {
(void)c;
if (p == NULL || p->isDead || p->general == NULL || !p->general->hasXiaoji()) return;
bool use = false;
if (p->isAI) {
use = true;
cout << "AI 技能【枭姬】：" << p->name << " 失去装备区的牌，摸两张牌。" << endl;
} else {
use = confirm(p, "你失去了一张装备区的牌，是否发动【枭姬】摸两张牌?");
}
if (use) p->draw(2);
else cout << "  " << p->name << " 放弃发动【枭姬】。" << endl;
}

// ==================== 自选一张自己的牌（手牌或装备区）：返回可用于 discardOwnCardAt 的编号 ====================
int Game::pickOwnCardMenu(Player* p, const string& title, bool allowCancel) {
if (p == NULL) return -1;
vector<int> ids;
vector<string> labels;
for (size_t i = 0; i < p->handCards.size(); ++i) {
ids.push_back((int)i);
labels.push_back(cardLabel(p->handCards[i]));
}
const char* eqn[4] = { "武器", "防具", "进攻马", "防御马" };
std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
ids.push_back(equipZoneIndex(p, k));
labels.push_back(string(eqn[k]) + " " + cardLabel(**slots[k]));
}
if (ids.empty()) return -1;
cout << title << endl;
for (size_t k = 0; k < labels.size(); ++k) cout << "   " << (k + 1) << ". " << labels[k] << endl;
if (allowCancel) cout << "   0. 取消" << endl;
cout << "  输入: ";
int choice = 0; bool eof = false;
if (!menuReadChoice(allowCancel ? 0 : 1, (int)ids.size(), choice, eof)) return -1;
if (allowCancel && choice == 0) return -1;
return ids[choice - 1];
}

// ==================== 刘备【仁德】 ====================
bool Game::useRendeSkill(Player* current) {
if (current == NULL || current->isDead || current->general == NULL || !current->general->isRende()) return false;
vector<Player*> cands;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q != current) cands.push_back(q);
}
if (cands.empty() || current->handCards.empty()) {
if (!current->isAI) cout << "  【仁德】没有可交给牌的其他角色或没有手牌，无法发动。" << endl;
return false;
}
if (current->isAI) {
// AI：只把牌交给友方角色（1v1 无友方则不发动；身份局按公开信息判断，不把牌交给身份未明者）；
// 自己或友方受伤时给 2 张回血，手牌超上限时把多余牌交给友方
Player* bestAlly = NULL; int bestNeed = -1;
for (size_t i = 0; i < cands.size(); ++i) {
Player* q = cands[i];
if (!aiIsAlly(current, q)) continue;
int need = (q->maxHp - q->hp) * 20 + (5 - min(5, (int)q->handCards.size())) * 5;
if (need > bestNeed) { bestNeed = need; bestAlly = q; }
}
if (bestAlly == NULL) {
cout << "AI 决策(仁德)：没有合适的交付对象，暂不发动。" << endl;
return false;
}
int limit = max(1, current->hp) + (mode != NULL ? mode->handLimitBonus() : 0);
bool needHeal = (current->hp < current->maxHp || bestAlly->hp < bestAlly->maxHp) && !current->rendenHealed;
int overflow = (int)current->handCards.size() - limit;
int give = 0;
if (needHeal) give = max(give, max(0, 2 - current->rendenGiven));
if (overflow > 0) give = max(give, overflow);
if (give <= 0) {
cout << "AI 决策(仁德)：体力都充足、手牌也没有溢出，暂不发动。" << endl;
return false;
}
if (give > (int)current->handCards.size()) give = (int)current->handCards.size();
vector<pair<int, int> > ranked;
for (size_t i = 0; i < current->handCards.size(); ++i) {
ranked.push_back(make_pair(aiKeepValue(current, current->handCards[i].type), (int)i));
}
sort(ranked.begin(), ranked.end());
vector<int> picked;
for (int k = 0; k < (int)ranked.size() && (int)picked.size() < give; ++k) picked.push_back(ranked[k].second);
sort(picked.begin(), picked.end(), greater<int>());
cout << "AI 决策(仁德)：将 " << picked.size() << " 张手牌交给 " << bestAlly->name;
if (needHeal && current->rendenGiven + (int)picked.size() >= 2) cout << "（凑满两张触发回复）";
cout << "。" << endl;
for (size_t i = 0; i < picked.size(); ++i) {
Card c = current->takeHandCardAt(picked[i], false);
cout << "  交出" << cardLabel(c) << " → " << bestAlly->name << endl;
bestAlly->gainCard(c, false);
current->rendenGiven++;
if (!current->rendenHealed && current->rendenGiven >= 2) {
current->rendenHealed = true;
if (current->hp < current->maxHp) {
current->hp += 1;
cout << "  【仁德】" << current->name << " 本阶段给出的牌首次达到两张，回复1点体力（" << current->hp << "/" << current->maxHp << "）。" << endl;
} else {
cout << "  【仁德】已给出两张牌，但体力已满，未回复体力。" << endl;
}
}
}
recordPublicAction(current, bestAlly, 5 * (int)picked.size()); // 公开给出牌 → 站边偏向受赠者
return true;
}
// 玩家：先选要交给谁，再逐张从手牌中挑选交出的牌（0 取消/结束）
cout << "  【仁德】请选择要交给手牌的角色:" << endl;
for (size_t i = 0; i < cands.size(); ++i) {
cout << "   " << (i + 1) << ". " << cands[i]->name << "（" << teamName(cands[i]->team) << "，手牌 "
<< cands[i]->handCards.size() << " 张，体力 " << cands[i]->hp << "/" << cands[i]->maxHp << "）" << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int tc = 0; bool eof = false;
if (!menuReadChoice(0, (int)cands.size(), tc, eof) || tc == 0) {
cout << "  取消发动【仁德】。" << endl;
return false;
}
Player* target = cands[tc - 1];
int given = 0;
while (!current->handCards.empty()) {
vector<int> all;
for (size_t i = 0; i < current->handCards.size(); ++i) all.push_back((int)i);
string prompt = "  【仁德】请选择要交给 " + target->name + " 的一张手牌（本阶段已给 " + to_string(current->rendenGiven) + " 张；0 结束）:";
int idx = playerPickHandCard(current, all, prompt, true);
if (idx == -1) break;
Card c = current->takeHandCardAt(idx, false);
target->gainCard(c, false);
current->rendenGiven++;
++given;
cout << "  你将" << cardLabel(c) << "交给了 " << target->name << "。" << endl;
if (!current->rendenHealed && current->rendenGiven >= 2) {
current->rendenHealed = true;
if (current->hp < current->maxHp) {
current->hp += 1;
cout << "  【仁德】你本阶段给出的牌首次达到两张，回复1点体力（" << current->hp << "/" << current->maxHp << "）。" << endl;
} else {
cout << "  【仁德】本阶段给出的牌首次达到两张，但你的体力已满，未回复体力。" << endl;
}
}
}
if (given == 0) {
cout << "  没有交出任何手牌，【仁德】未生效。" << endl;
return false;
}
recordPublicAction(current, target, 5 * given);
cout << "  " << current->name << " 共交给 " << target->name << " " << given << " 张手牌。" << endl;
return true;
}

// ==================== 孙尚香【结姻】 ====================
bool Game::useJieyinSkill(Player* current) {
if (current == NULL || current->isDead || current->general == NULL || !current->general->isJieyin()) return false;
if (current->jieyinUsed) {
if (!current->isAI) cout << "  【结姻】本回合已发动过。" << endl;
return false;
}
if (current->handCards.size() < 2) {
if (!current->isAI) cout << "  【结姻】需要弃置两张手牌，手牌不足。" << endl;
return false;
}
vector<Player*> cands; // 已受伤的男性角色（其他角色）
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == NULL || q->isDead || q == current || q->general == NULL) continue;
if (q->general->isFemale()) continue;
if (q->hp >= q->maxHp) continue;
cands.push_back(q);
}
if (cands.empty()) {
if (!current->isAI) cout << "  【结姻】场上没有已受伤的男性角色，无法发动。" << endl;
return false;
}
if (current->isAI) {
// AI：只考虑友方男性（治疗自己与友方；身份局按公开信息判断，不把牌弃给身份未明者）；
// 选体力缺口最大者，弃置保留价值最低的两张手牌
Player* best = NULL; int bestGap = -1;
for (size_t i = 0; i < cands.size(); ++i) {
if (!aiIsAlly(current, cands[i])) continue;
int gap = cands[i]->maxHp - cands[i]->hp;
if (gap > bestGap) { bestGap = gap; best = cands[i]; }
}
if (best == NULL) {
cout << "AI 决策(结姻)：没有合适的已受伤男性角色，暂不发动。" << endl;
return false;
}
vector<pair<int, int> > ranked;
for (size_t i = 0; i < current->handCards.size(); ++i) {
ranked.push_back(make_pair(aiKeepValue(current, current->handCards[i].type), (int)i));
}
sort(ranked.begin(), ranked.end());
int a = ranked[0].second, b = ranked[1].second;
int cost = ranked[0].first + ranked[1].first;
bool desperate = (current->hp <= 1) || (best->hp <= 1);
if (cost > 150 && !desperate) {
cout << "AI 决策(结姻)：需要弃掉的两张牌代价过高（" << cost << " 分），暂不发动。" << endl;
return false;
}
if (a > b) swap(a, b);
Card c2 = current->takeHandCardAt(b, true);
Card c1 = current->takeHandCardAt(a, true);
cout << "AI 决策(结姻)：弃置" << cardLabel(c1) << "、" << cardLabel(c2) << "，自己与 "
<< best->name << " 各回复1点体力。" << endl;
current->jieyinUsed = true;
if (current->hp < current->maxHp) current->hp += 1;
if (best->hp < best->maxHp) { best->hp += 1; recordPublicAction(current, best, 5); }
cout << "  " << current->name << " 体力 " << current->hp << "/" << current->maxHp << "，"
<< best->name << " 体力 " << best->hp << "/" << best->maxHp << "。" << endl;
return true;
}
// 玩家：先选目标，再自选两张手牌弃置
cout << "  【结姻】请选择已受伤的男性角色:" << endl;
for (size_t i = 0; i < cands.size(); ++i) {
cout << "   " << (i + 1) << ". " << cands[i]->name << "（" << cands[i]->generalName() << "，体力 "
<< cands[i]->hp << "/" << cands[i]->maxHp << "）" << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int tc = 0; bool eof = false;
if (!menuReadChoice(0, (int)cands.size(), tc, eof) || tc == 0) {
cout << "  取消发动【结姻】。" << endl;
return false;
}
Player* target = cands[tc - 1];
int first = -1, second = -1;
if (!playerPickTwoHandCards(current, "  【结姻】请弃置两张手牌", first, second)) {
cout << "  取消发动【结姻】。" << endl;
return false;
}
if (first > second) swap(first, second);
Card c2 = current->takeHandCardAt(second, true);
Card c1 = current->takeHandCardAt(first, true);
cout << "  " << current->name << " 发动【结姻】，弃置" << cardLabel(c1) << "、" << cardLabel(c2)
<< "，自己与 " << target->name << " 各回复1点体力。" << endl;
current->jieyinUsed = true;
if (current->hp < current->maxHp) current->hp += 1;
if (target->hp < target->maxHp) { target->hp += 1; recordPublicAction(current, target, 5); }
cout << "  " << current->name << " 体力 " << current->hp << "/" << current->maxHp << "，"
<< target->name << " 体力 " << target->hp << "/" << target->maxHp << "。" << endl;
return true;
}

// ==================== 华佗【青囊】 ====================
bool Game::useQingnangSkill(Player* current) {
if (current == NULL || current->isDead || current->general == NULL || !current->general->isQingnang()) return false;
if (current->qingnangUsed) {
if (!current->isAI) cout << "  【青囊】本回合已发动过。" << endl;
return false;
}
if (current->handCards.empty()) {
if (!current->isAI) cout << "  【青囊】没有手牌可弃置，无法发动。" << endl;
return false;
}
vector<Player*> cands; // 已受伤的角色（含自己）
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == NULL || q->isDead || q->hp >= q->maxHp) continue;
cands.push_back(q);
}
if (cands.empty()) {
if (!current->isAI) cout << "  【青囊】场上没有已受伤的角色，无法发动。" << endl;
return false;
}
if (current->isAI) {
Player* best = NULL; int bestScore = -1;
for (size_t i = 0; i < cands.size(); ++i) {
Player* q = cands[i];
if (q != current && !aiIsAlly(current, q)) continue; // 只治疗自己或友方（身份局按公开信息判断）
int sc = (q->maxHp - q->hp) * 10 + ((q == current) ? 5 : 0);
if (sc > bestScore) { bestScore = sc; best = q; }
}
if (best == NULL) {
cout << "AI 决策(青囊)：没有可治疗的已受伤角色，暂不发动。" << endl;
return false;
}
int idx = -1, bestVal = 1000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
int v = aiKeepValue(current, current->handCards[i].type);
if (v < bestVal) { bestVal = v; idx = (int)i; }
}
if (idx < 0) return false;
bool desperate = (best->hp <= 1);
if (bestVal >= 75 && !desperate) {
cout << "AI 决策(青囊)：手里只剩保命牌，代价过高，暂不发动。" << endl;
return false;
}
Card c = current->takeHandCardAt(idx, true);
current->qingnangUsed = true;
if (best->hp < best->maxHp) best->hp += 1;
if (best != current) recordPublicAction(current, best, 5);
cout << "AI 决策(青囊)：弃置" << cardLabel(c) << "，令 " << best->name << " 回复1点体力（"
<< best->hp << "/" << best->maxHp << "）。" << endl;
return true;
}
// 玩家：选目标 → 自选一张手牌弃置
cout << "  【青囊】请选择要回复体力的已受伤角色:" << endl;
for (size_t i = 0; i < cands.size(); ++i) {
cout << "   " << (i + 1) << ". " << cands[i]->name << "（" << cands[i]->generalName() << "，体力 "
<< cands[i]->hp << "/" << cands[i]->maxHp << "）" << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int tc = 0; bool eof = false;
if (!menuReadChoice(0, (int)cands.size(), tc, eof) || tc == 0) {
cout << "  取消发动【青囊】。" << endl;
return false;
}
Player* target = cands[tc - 1];
vector<int> all;
for (size_t i = 0; i < current->handCards.size(); ++i) all.push_back((int)i);
int idx = playerPickHandCard(current, all, "  【青囊】请选择要弃置的一张手牌:", true);
if (idx == -1) {
cout << "  取消发动【青囊】。" << endl;
return false;
}
Card c = current->takeHandCardAt(idx, true);
current->qingnangUsed = true;
if (target->hp < target->maxHp) target->hp += 1;
if (target != current) recordPublicAction(current, target, 5);
cout << "  " << current->name << " 发动【青囊】，弃置" << cardLabel(c) << "，令 " << target->name
<< " 回复1点体力（" << target->hp << "/" << target->maxHp << "）。" << endl;
return true;
}

// ==================== 貂蝉【离间】 ====================
bool Game::useLijianSkill(Player* current) {
if (current == NULL || current->isDead || current->general == NULL || !current->general->isLijian()) return false;
if (current->lijianUsed) {
if (!current->isAI) cout << "  【离间】本回合已发动过。" << endl;
return false;
}
bool hasAnyCard = !current->handCards.empty() || current->hasWeapon() || current->hasArmor()
|| current->hasOffMount() || current->hasDefMount();
if (!hasAnyCard) {
if (!current->isAI) cout << "  【离间】没有牌可以弃置，无法发动。" << endl;
return false;
}
vector<Player*> males; // 其他男性角色
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == NULL || q->isDead || q == current || q->general == NULL) continue;
if (q->general->isFemale()) continue;
males.push_back(q);
}
if (males.size() < 2) {
cout << "  【离间】场上不足两名其他男性角色，无法发动。" << endl;
return false;
}
if (current->isAI) {
// AI：只在有两名可攻击男性（非友方）时发动（让两人互相决斗）；
// 目标选其中手牌最少（最可能缺【杀】）者，另一方作为决斗的使用者
vector<Player*> enemies;
for (size_t i = 0; i < males.size(); ++i) if (aiIsFoe(current, males[i])) enemies.push_back(males[i]);
if (enemies.size() < 2) {
cout << "AI 决策(离间)：没有两名可挑拨的男性角色，暂不发动。" << endl;
return false;
}
// 【规则修复·空城】没有手牌的角色不能成为【决斗】的目标：目标（dst）须从非空城角色中选择
vector<Player*> dstCands;
for (size_t i = 0; i < enemies.size(); ++i) if (!kongchengBlocks(enemies[i])) dstCands.push_back(enemies[i]);
if (dstCands.empty()) {
cout << "AI 决策(离间)：可成为【决斗】目标的男性角色均处于【空城】，暂不发动。" << endl;
return false;
}
Player* dst = dstCands[0];
for (size_t i = 1; i < dstCands.size(); ++i) {
if (dstCands[i]->handCards.size() < dst->handCards.size()) dst = dstCands[i];
}
Player* src = NULL;
for (size_t i = 0; i < enemies.size(); ++i) if (enemies[i] != dst) { src = enemies[i]; break; }
if (src == NULL) return false;
// 挑代价最低的弃牌：手牌按 aiKeepValue；装备区估值 武器 50 / 防具 65 / 进攻马 35 / 防御马 40
int bestR = -1, bestCost = 100000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
int v = aiKeepValue(current, current->handCards[i].type);
if (v < bestCost) { bestCost = v; bestR = (int)i; }
}
if (current->hasWeapon() && 50 < bestCost) { bestCost = 50; bestR = equipZoneIndex(current, 0); }
if (current->hasArmor() && 65 < bestCost) { bestCost = 65; bestR = equipZoneIndex(current, 1); }
if (current->hasOffMount() && 35 < bestCost) { bestCost = 35; bestR = equipZoneIndex(current, 2); }
if (current->hasDefMount() && 40 < bestCost) { bestCost = 40; bestR = equipZoneIndex(current, 3); }
if (bestR < 0) return false;
if (bestCost > 70 && !(dst->hp <= 1 || src->hp <= 1)) {
cout << "AI 决策(离间)：弃牌代价过高（" << bestCost << " 分），暂不发动。" << endl;
return false;
}
discardOwnCardAt(current, bestR);
current->lijianUsed = true;
recordPublicAction(current, dst, -4); // 公开挑拨决斗 → 对目标视为攻击行为
cout << "AI 决策(离间)：弃置一张牌，令 " << src->name << " 视为对 " << dst->name << " 使用【决斗】。" << endl;
duelLoop(src, dst); // 离间决斗无实体伤害牌（默认 dmgCard=NULL）
return true;
}
// 玩家：先选弃置的牌（手牌或装备），再选决斗的使用者与目标
int r = pickOwnCardMenu(current, "  【离间】请选择要弃置的一张牌（手牌或装备）:", true);
if (r == -1) {
cout << "  取消发动【离间】。" << endl;
return false;
}
cout << "  【离间】请选择视为使用【决斗】的角色（甲）:" << endl;
for (size_t i = 0; i < males.size(); ++i) {
cout << "   " << (i + 1) << ". " << males[i]->name << "（" << males[i]->generalName() << "，体力 "
<< males[i]->hp << "/" << males[i]->maxHp << "，手牌 " << males[i]->handCards.size() << " 张）" << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int a = 0; bool eofA = false;
if (!menuReadChoice(0, (int)males.size(), a, eofA) || a == 0) {
cout << "  取消发动【离间】。" << endl;
return false;
}
Player* src = males[a - 1];
vector<Player*> dstCands;
for (size_t i = 0; i < males.size(); ++i) {
if (males[i] == src) continue;
if (kongchengBlocks(males[i])) continue; // 空城角色不能成为【决斗】目标
dstCands.push_back(males[i]);
}
if (dstCands.empty()) {
cout << "  【离间】没有可成为【决斗】目标的其他男性角色（其余男性处于【空城】）。" << endl;
return false;
}
cout << "  【离间】请选择【决斗】的目标（乙，须受 " << src->name << " 的【决斗】）:" << endl;
for (size_t i = 0; i < dstCands.size(); ++i) {
cout << "   " << (i + 1) << ". " << dstCands[i]->name << "（" << dstCands[i]->generalName() << "，体力 "
<< dstCands[i]->hp << "/" << dstCands[i]->maxHp << "，手牌 " << dstCands[i]->handCards.size() << " 张）" << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int b = 0; bool eofB = false;
if (!menuReadChoice(0, (int)dstCands.size(), b, eofB) || b == 0) {
cout << "  取消发动【离间】。" << endl;
return false;
}
Player* dst = dstCands[b - 1];
discardOwnCardAt(current, r);
current->lijianUsed = true;
recordPublicAction(current, dst, -4);
cout << "  " << current->name << " 发动【离间】，弃置一张牌，令 " << src->name << " 视为对 " << dst->name
<< " 使用【决斗】（此【决斗】不能被【无懈可击】响应）。" << endl;
duelLoop(src, dst); // 离间决斗无实体伤害牌（默认 dmgCard=NULL）
return true;
}

// ==================== 周瑜【反间】 ====================
// 官方：出牌阶段限一次，你可以令一名其他角色选择一种花色，然后该角色获得你的一张手牌并展示之，
// 若此牌与所选花色不吻合，则你对其造成 1 点伤害。
//   · 目标先选花色（AI 只能依据公开信息估算周瑜手牌花色分布：明牌记忆 + 未知牌池超几何期望；玩家菜单四选一）；
//   · 周瑜再选择交出的手牌（AI 优先给出与所选花色不同且保留价值最低的牌，确保造成伤害）；
//   · 牌经 takeHandCardAt(idx, false) 离开手牌 → 目标 gainCard(c, false)；展示公开，其他角色记入明牌记忆；
//   · 花色不吻合时由周瑜造成 1 点无伤害牌的技能伤害（经 dealSkillDamage 以无牌上下文守卫，避免【奸雄】误拿此前牌）。
// 【v1.2.8 反间非透视】目标 AI 选花色只读公开信息（observer 自己的手牌/明牌记忆/场上明牌/牌堆花色分布），
// 严禁读取 source->handCards 任何元素的牌面/花色（仅允许使用公开的手牌张数 source->handCards.size()）。
// 期望张数公式：expected[s] = knownSuit[s] + unknownH * remSuit[s] / remTotal
//   knownSuit[s]  = observer 明牌记忆中确知在 source 手里的花色 s 张数
//   otherKnownSuit[s] = observer 明牌记忆中确知在其他角色手里的花色 s 张数（同样已不在未知池）
//   remSuit[s]    = max(0, suitPool[s] - knownSuit[s] - otherKnownSuit[s])（suitPool 来自 buildUnknownPoolBySuitAll）
//   unknownH      = max(0, source 手牌张数 - knownTotal)；remTotal = Σ remSuit
//   unknownH <= 0 或 remTotal <= 0 时退化为 expected[s] = knownSuit[s]；取严格最大值（并列取最小花色下标，确定性）。
int Game::aiPickFanjianSuit(Player* observer, Player* source) {
// 全程通过 PublicGameView 只读公开信息（自己手牌/明牌记忆/公开牌区/牌堆分布 + source 的公开手牌张数），
// 编译期保证无法访问 source 的隐藏手牌牌面。
PublicGameView view(this, observer);
int sourceSeat = (source != NULL) ? view.seatOfPlayer(source) : -1;
int knownSuit[4] = { 0, 0, 0, 0 };
int otherKnownSuit[4] = { 0, 0, 0, 0 };
int knownTotal = 0;
if (observer != NULL) {
const std::vector<Card>& kh = view.knownOppHand();
for (size_t i = 0; i < kh.size(); ++i) {
const Card& c = kh[i];
if (c.suit < 0 || c.suit > 3) continue;
int ownerSeat = view.knownOppOwnerSeat(i);
if (source != NULL && sourceSeat >= 0 && ownerSeat == sourceSeat) { knownSuit[c.suit]++; knownTotal++; }
else if (ownerSeat >= 0 && ownerSeat != sourceSeat) otherKnownSuit[c.suit]++;
}
}
int suitPool[4] = { 0, 0, 0, 0 };
int poolTotal = 0;
if (observer != NULL) view.buildUnknownSuitPool(suitPool, poolTotal);
int remSuit[4] = { 0, 0, 0, 0 };
int remTotal = 0;
for (int s = 0; s < 4; ++s) {
int rem = suitPool[s] - knownSuit[s] - otherKnownSuit[s];
if (rem < 0) rem = 0;
remSuit[s] = rem;
remTotal += rem;
}
int handSize = (source != NULL && sourceSeat >= 0) ? view.playerBySeat(sourceSeat).handCount : 0; // 仅使用公开的手牌张数
int unknownH = handSize - knownTotal;
if (unknownH < 0) unknownH = 0;
double expected[4];
for (int s = 0; s < 4; ++s) {
expected[s] = (double)knownSuit[s];
if (unknownH > 0 && remTotal > 0) expected[s] += (double)unknownH * (double)remSuit[s] / (double)remTotal;
}
int best = 0;
for (int s = 1; s < 4; ++s) if (expected[s] > expected[best]) best = s;
return best;
}

bool Game::useFanjianSkill(Player* current) {
if (current == NULL || current->isDead || current->general == NULL || !current->general->isFanjian()) return false;
if (current->fanjianUsed) {
if (!current->isAI) cout << "  【反间】本回合已发动过。" << endl;
return false;
}
if (current->handCards.empty()) {
if (!current->isAI) cout << "  【反间】没有手牌可以交给目标，无法发动。" << endl;
return false;
}
vector<Player*> cands; // 其他存活角色
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q != current) cands.push_back(q);
}
if (cands.empty()) {
if (!current->isAI) cout << "  【反间】没有其他存活角色，无法发动。" << endl;
return false;
}
Player* target = NULL;
int chosenSuit = 0;
int giveIdx = -1;
if (current->isAI) {
// 没有可攻击目标（非友方）时不把牌送给友方
Player* best = NULL;
for (size_t i = 0; i < cands.size(); ++i) {
Player* q = cands[i];
if (aiIsAlly(current, q)) continue;
if (best == NULL || q->hp < best->hp
|| (q->hp == best->hp && q->handCards.size() < best->handCards.size())) best = q;
}
if (best == NULL) {
cout << "AI 决策(反间)：没有合适的反间目标，暂不发动。" << endl;
return false;
}
// 手牌只有一种花色时，对方选择同花色即可避免伤害，AI 不白送手牌
bool hasTwoSuits = false;
int firstSuit = current->handCards[0].suit;
for (size_t i = 1; i < current->handCards.size(); ++i) {
if (current->handCards[i].suit != firstSuit) { hasTwoSuits = true; break; }
}
if (!hasTwoSuits) {
cout << "AI 决策(反间)：手牌只有一种花色，对方选择同花色即可避免伤害，暂不发动。" << endl;
return false;
}
target = best;
if (target->isAI) {
chosenSuit = aiPickFanjianSuit(target, current); // 目标 AI 视角：只按公开信息估算周瑜手牌花色分布
} else {
cout << "  【反间】请选择一种花色:" << endl;
for (int s = 0; s < 4; ++s) cout << "   " << (s + 1) << ". " << suitText(s) << endl;
cout << "  输入: ";
int sc = 1; bool seof = false;
if (!menuReadChoice(1, 4, sc, seof)) { sc = 1; cout << "  (输入结束，默认选择黑桃)" << endl; }
chosenSuit = sc - 1;
}
// 周瑜 AI 给出与所选花色不同、保留价值最低的一张手牌（确保造成伤害）
int bestVal = 100000;
for (size_t i = 0; i < current->handCards.size(); ++i) {
if (current->handCards[i].suit == chosenSuit) continue;
int v = aiKeepValue(current, current->handCards[i].type);
if (v < bestVal) { bestVal = v; giveIdx = (int)i; }
}
if (giveIdx < 0) giveIdx = 0;
if (target->isAI) {
cout << "AI 决策(反间)：预计 " << target->name << " 会选择花色（" << suitText(chosenSuit)
<< "），将" << cardLabel(current->handCards[giveIdx]) << "交给其并展示。" << endl;
} else {
cout << "AI 决策(反间)：" << target->name << " 选择了花色（" << suitText(chosenSuit)
<< "），将" << cardLabel(current->handCards[giveIdx]) << "交给其并展示。" << endl;
}
} else {
cout << "  【反间】请选择目标角色:" << endl;
for (size_t i = 0; i < cands.size(); ++i) {
cout << "   " << (i + 1) << ". " << cands[i]->seat << "号位 " << cands[i]->name
<< "（" << cands[i]->generalName() << campTag(current, cands[i]) << "，体力 "
<< cands[i]->hp << "/" << cands[i]->maxHp << "，手牌 " << cands[i]->handCards.size() << " 张）" << endl;
}
cout << "   0. 取消" << endl << "  输入: ";
int tc = 0; bool eof = false;
if (!menuReadChoice(0, (int)cands.size(), tc, eof) || tc == 0) {
cout << "  取消发动【反间】。" << endl;
return false;
}
target = cands[tc - 1];
if (target->isAI) {
chosenSuit = aiPickFanjianSuit(target, current); // 目标 AI 视角：仅公开信息估算
cout << "  AI " << target->name << " 选择花色: " << suitText(chosenSuit) << endl;
} else {
cout << "  【反间】请选择一种花色:" << endl;
for (int s = 0; s < 4; ++s) cout << "   " << (s + 1) << ". " << suitText(s) << endl;
cout << "  输入: ";
int sc = 1; bool seof = false;
if (!menuReadChoice(1, 4, sc, seof)) { sc = 1; cout << "  (输入结束，默认选择黑桃)" << endl; }
chosenSuit = sc - 1;
}
vector<int> all;
for (size_t i = 0; i < current->handCards.size(); ++i) all.push_back((int)i);
giveIdx = playerPickHandCard(current, all,
"  【反间】请选择要交给 " + target->name + " 并展示的一张手牌:", false);
if (giveIdx < 0) {
cout << "  (未选择有效手牌，默认交出第一张手牌)" << endl;
giveIdx = 0;
}
}
Card given = current->takeHandCardAt(giveIdx, false); // 离开手牌但不进弃牌堆
current->fanjianUsed = true;
target->gainCard(given, false); // 目标获得此牌（gainedCount 账本）
// 展示：除目标本人外，所有角色都知道这张牌现在在目标手中
for (size_t s = 0; s < seatOrder.size(); ++s) {
Player* obs = seatOrder[s];
if (obs != NULL && obs != target) noteKnownCard(obs, target, given);
}
cout << "  " << current->name << " 发动【反间】，" << target->name << " 选择了" << suitText(chosenSuit)
<< "，获得并展示你的一张手牌: " << cardLabel(given) << "。" << endl;
if (given.suit != chosenSuit) {
cout << "  花色不吻合，【反间】对 " << target->name << " 造成 1 点伤害！" << endl;
dealSkillDamage(current, target, 1); // 无伤害牌技能伤害（无牌上下文守卫），避免【奸雄】误拿此前结算的牌
} else {
cout << "  花色吻合，【反间】不造成伤害。" << endl;
}
return true;
}
