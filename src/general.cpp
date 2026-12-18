#include "general.h"
#include "player.h"
#include "game.h"
#include "console.h"
using namespace std;

// ==================== 武将技能实现（需要 Game 完整定义） ====================
bool General::onShaTargeted(Player* self, Player* target, Game* g) {
(void)self; (void)target; (void)g;
return false;
}
// 马超【铁骑】：使用【杀】指定目标后进行判定，结果为红色则此【杀】不能被【闪】响应
bool GeneralMaChao::onShaTargeted(Player* self, Player* target, Game* g) {
if (g == NULL || self == NULL || target == NULL) return false;
bool use = false;
if (self->isAI) {
int pShan = g->skillEstimateResponse(self, target, CARD_SHAN);
use = (pShan >= 10);
cout << "AI 决策(铁骑)：估算对手有【闪】概率 " << pShan << "%，"
<< (use ? "发动判定。" : "对手大概率没有【闪】，不发动。") << endl;
} else {
use = g->skillConfirm(self, "是否发动【铁骑】进行判定（结果为红色则此【杀】不能被【闪】响应）?");
}
if (!use) return false;
Card jc = g->skillFlipJudge(self, JUDGE_TIEJI);
cout << "  " << self->name << " 的【铁骑】判定牌: " << cardLabel(jc) << endl;
if (jc.red) {
cout << "  判定为红色，此【杀】不能被【闪】响应！" << endl;
return true;
}
cout << "  判定为黑色，【铁骑】失效。" << endl;
return false;
}
// 黄忠【烈弓】（官方）：目标手牌数 ≥ 你的体力值，或目标手牌数 ≤ 你的攻击范围 时，此【杀】不能被【闪】响应
bool GeneralHuangZhong::onShaTargeted(Player* self, Player* target, Game* g) {
if (g == NULL || self == NULL || target == NULL) return false;
int th = (int)target->handCards.size();
int range = g->attackRange(self);
if (!(th >= self->hp || th <= range)) return false;
bool use = false;
if (self->isAI) {
use = true;
cout << "AI 决策(烈弓)：对手手牌 " << th << " 张，自身体力 " << self->hp
<< "，攻击范围 " << range << "（手牌数 ≥ 体力 或 ≤ 攻击范围），发动！" << endl;
} else {
use = g->skillConfirm(self, "是否发动【烈弓】令此【杀】不能被【闪】响应?");
}
if (!use) return false;
cout << "  " << self->name << " 发动【烈弓】，此【杀】不能被【闪】响应！" << endl;
return true;
}

// ==================== 标准版扩展武将：孙权 / 甘宁 / 黄盖 / 甄姬 / 郭嘉 / 曹操 ====================
// 基类默认：没有主动技能
bool General::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)self; (void)opponent; (void)g;
return false;
}

// —— 孙权【制衡】——
bool GeneralSunQuan::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useZhihengSkill(self);
}

// —— 甘宁【奇袭】——
bool GeneralGanNing::useActiveSkill(Player* self, Player* opponent, Game* g) {
if (g == NULL) return false;
return g->useQixiSkill(self, opponent);
}

// —— 黄盖【苦肉】——
bool GeneralHuangGai::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useKurouSkill(self);
}

// —— 甄姬【洛神】：准备阶段（回合开始、判定阶段之前）判定：黑色则获得此牌并可重复，红色则停止 ——
void GeneralZhenJi::onTurnStart(Player* self, Player* opponent) {
(void)opponent;
if (self == NULL || self->game == NULL || self->isDead) return;
Game* g = self->game;
if (self->isAI) {
cout << "AI 技能【洛神】：" << self->name << " 准备阶段进行判定。" << endl;
} else {
if (!g->skillConfirm(self, "准备阶段：是否发动【洛神】进行判定（黑色则获得此牌并可继续）?")) {
cout << "  " << self->name << " 放弃发动【洛神】。" << endl;
return;
}
}
int guard = 0;
while (guard++ < 50) {
// 【洛神】是“判定”（不是普通翻牌）：走统一判定流程，司马懿【鬼才】等改判技能可介入
Card c = g->flipJudgeCardFor(self, JUDGE_LUOSHEN);
cout << "  【洛神】判定牌: " << cardLabel(c) << "（" << (c.red ? "红色" : "黑色") << "）" << endl;
if (c.red) {
// 红色：判定牌留在弃牌堆，洛神结束
cout << "  判定为红色，【洛神】结束。" << endl;
break;
}
// 黑色：获得此判定牌（从弃牌堆取回；flipJudgeCardFor 结束时已将最终判定牌置于弃牌堆顶）
if (!g->discardPile.empty() && samePhysicalCard(g->discardPile.back(), c)) {
g->discardPile.pop_back();
} else {
for (int di = (int)g->discardPile.size() - 1; di >= 0; --di) {
if (samePhysicalCard(g->discardPile[di], c)) { g->discardPile.erase(g->discardPile.begin() + di); break; }
}
}
self->gainCard(c, true); // 黑色：获得此牌（计入摸牌账本）
cout << "  判定为黑色，" << self->name << " 获得此牌。" << endl;
if (!self->isAI && !g->skillConfirm(self, "【洛神】判定为黑色，是否继续判定?")) break;
}
}

// 在玩家手牌中按“牌型+花色+点数”找一张同名牌（遗计交牌用）
static int findHandIndexByIdentity(Player* p, const Card& c) {
if (p == NULL) return -1;
for (int i = (int)p->handCards.size() - 1; i >= 0; --i) {
if (samePhysicalCard(p->handCards[i], c)) return i; // 优先按实体牌 uid 精确匹配，避免同名同花色牌误判
}
return -1;
}

// —— 郭嘉【遗计】：每受到 1 点伤害后，可摸两张牌，然后将其中任意张交给其他角色 ——
void GeneralGuoJia::onDamaged(Player* victim, int damage, int elem) {
(void)elem;
if (victim == NULL || victim->game == NULL || damage <= 0) return;
Game* g = victim->game;
for (int k = 0; k < damage; ++k) {
if (victim->isDead) break;
bool use = false;
if (victim->isAI) {
use = true;
cout << "AI 技能【遗计】：" << victim->name << " 摸两张牌。" << endl;
} else {
use = g->skillConfirm(victim, "是否发动【遗计】摸两张牌?");
}
if (!use) continue; // 每 1 点伤害单独选择是否发动
int before = (int)victim->handCards.size();
victim->draw(2);
vector<Card> drawn;
for (int i = before; i < (int)victim->handCards.size(); ++i) drawn.push_back(victim->handCards[i]);
if (drawn.empty()) continue;
if (victim->isAI) {
// 【AI 加强】2v2：选体力最低的队友，逐张判断留给自己还是交给队友：
// 1) 1v1 没有队友 → 全部自己留着；
// 2) 自己只剩 1 点体力且摸到保命牌（桃/闪/无懈）→ 留给自己保命；
// 3) 队友仅剩 1 点体力而自己 >= 2 点 → 保命牌让给队友；
// 4) 其余（杀/锦囊/装备等进攻牌，以及血线安全时的保命牌）→ 交给队友，增强队友输出与防御。
vector<Player*> mates = g->alliesOf(victim);
if (mates.empty()) continue;
Player* mate = mates[0];
for (size_t m = 1; m < mates.size(); ++m) if (mates[m]->hp < mate->hp) mate = mates[m];
vector<Card> giveList;
int keptSelf = 0;
for (size_t i = 0; i < drawn.size(); ++i) {
const Card& dc = drawn[i];
bool defensive = (dc.type == CARD_TAO || dc.type == CARD_SHAN || dc.type == CARD_WUXIE);
bool keepSelf = false;
if (defensive && victim->hp <= 1) keepSelf = true; // 自己濒危，先保命
else if (defensive && mate->hp <= 1 && victim->hp >= 2) keepSelf = false; // 队友濒危，保命牌让给队友
if (keepSelf) { ++keptSelf; continue; }
giveList.push_back(dc);
}
if (giveList.empty()) {
cout << "AI 技能【遗计】：" << victim->name << " 体力告急，将刚摸到的 " << drawn.size()
<< " 张牌全部留给自己保命。" << endl;
continue;
}
cout << "AI 技能【遗计】：" << victim->name << " 将 " << giveList.size() << " 张牌交给 "
<< mate->name;
if (keptSelf > 0) cout << "，留 " << keptSelf << " 张保命牌给自己";
cout << "。" << endl;
for (size_t i = 0; i < giveList.size(); ++i) {
int idx = findHandIndexByIdentity(victim, giveList[i]);
if (idx == -1) continue;
Card card = victim->takeHandCardAt(idx, false);
mate->gainCard(card, false);
g->recordPublicAction(victim, mate, 5);
}
continue;
}
// 玩家：逐张选择目标交出，最多交完摸到的这两张；随时可以选 0 自己留着
vector<Card> pool = drawn;
while (!pool.empty()) {
vector<Player*> others;
for (size_t i = 0; i < g->seatOrder.size(); ++i) {
Player* q = g->seatOrder[i];
if (q != NULL && !q->isDead && q != victim) others.push_back(q);
}
if (others.empty()) break;
cout << "  【遗计】是否将刚摸到的牌交给其他角色？（还可交出 " << pool.size() << " 张）" << endl;
for (size_t i = 0; i < others.size(); ++i) {
cout << "   " << (i + 1) << ". " << others[i]->seat << "号位 " << others[i]->name
<< g->campTag(victim, others[i]) << endl;
}
cout << "   0. 不再交出，自己留着" << endl << "  选择目标: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, (int)others.size(), c, eof) || c == 0) break;
Player* target = others[c - 1];
Card give;
if (pool.size() == 1) give = pool[0];
else {
cout << "  请选择要交给 " << target->name << " 的牌:" << endl;
for (size_t i = 0; i < pool.size(); ++i) cout << "   " << (i + 1) << ". " << cardLabel(pool[i]) << endl;
cout << "   0. 取消" << endl << "  输入: ";
int pc = 0; bool peof = false;
if (!menuReadChoice(0, (int)pool.size(), pc, peof) || pc == 0) break;
give = pool[pc - 1];
}
int idx = findHandIndexByIdentity(victim, give);
if (idx == -1) break;
Card card = victim->takeHandCardAt(idx, false);
target->gainCard(card, false);
for (size_t i = 0; i < pool.size(); ++i) {
if (samePhysicalCard(pool[i], give)) {
pool.erase(pool.begin() + i); break;
}
}
cout << "  " << victim->name << " 将" << cardLabel(card) << " 交给 " << target->name << "。" << endl;
}
}
}

// —— 曹操【奸雄】：受到伤害后，可获得造成伤害的牌（从弃牌堆取回） ——
void GeneralCaoCao::onDamaged(Player* victim, int damage, int elem) {
(void)elem;
if (victim == NULL || victim->game == NULL || damage <= 0) return;
Game* g = victim->game;
if (!g->hasDamageCard) return; // 闪电等不是由某张牌造成的伤害，不触发
Card src = g->currentDamageCard;
int di = -1;
for (int i = (int)g->discardPile.size() - 1; i >= 0; --i) {
if (samePhysicalCard(g->discardPile[i], src)) { di = i; break; } // 精确到物理实体牌
}
if (di == -1) return; // 这张牌已被拿走（如铁索传导时另一名曹操已先获得）
bool use = false;
if (victim->isAI) {
use = true; // 【AI】奸雄必拿：受伤后多一张牌（还可能拿到对手的【杀】/【决斗】/【南蛮】等）
cout << "AI 技能【奸雄】：" << victim->name << " 发动【奸雄】，获得伤害牌 " << cardLabel(src) << "。" << endl;
} else {
use = g->skillConfirm(victim, "是否发动【奸雄】获得造成伤害的牌 " + cardLabel(src) + "?");
}
if (!use) {
if (!victim->isAI) cout << "  " << victim->name << " 放弃发动【奸雄】。" << endl;
return;
}
g->discardPile.erase(g->discardPile.begin() + di);
victim->gainCard(src, false);
if (!victim->isAI) cout << "  " << victim->name << " 发动【奸雄】，获得造成伤害的牌 " << cardLabel(src) << "。" << endl;
}

// ==================== 标准版扩展武将（第二批）：张辽 / 诸葛亮 / 吕布 ====================
// —— 张辽【突袭】（标准版）：摸牌阶段，你可以改为获得至多两名其他角色的各一张手牌（改为不摸牌） ——
bool GeneralZhangLiao::onDrawPhase(Player* self, Player* opponent) {
(void)opponent;
if (self == NULL || self->game == NULL || self->isDead) return false;
Game* g = self->game;
vector<Player*> cands;
for (size_t i = 0; i < g->seatOrder.size(); ++i) {
Player* q = g->seatOrder[i];
if (q == NULL || q->isDead || q == self) continue;
if (q->handCards.empty()) continue; // 官方：只能获得有手牌的角色的一张手牌
cands.push_back(q);
}
if (cands.empty()) {
cout << "  【突袭】没有其他角色有手牌，无法发动，正常摸牌。" << endl;
return false;
}
vector<Player*> picks;
if (self->isAI) {
// 【AI 适配】只突袭非友方（身份局为已表明的敌人与身份未明者）
vector<Player*> foes;
for (size_t i = 0; i < cands.size(); ++i) if (g->aiIsFoe(self, cands[i])) foes.push_back(cands[i]);
if (foes.empty()) {
cout << "  AI 决策(突袭)：场上没有可突袭的有手牌角色，不发动，正常摸牌。" << endl;
return false;
}
int dc = (g->mode != NULL) ? g->mode->drawCount() : 2;
if ((int)foes.size() >= 2) {
// 2v2（敌方 >= 2）：改为不摸牌，从两名手牌最多的敌人各拿一张（2 换 2 不亏牌，同时削敌人）
for (size_t a = 0; a < foes.size(); ++a) {
for (size_t b = a + 1; b < foes.size(); ++b) {
if (foes[b]->handCards.size() > foes[a]->handCards.size()) swap(foes[a], foes[b]);
}
}
picks.push_back(foes[0]);
picks.push_back(foes[1]);
cout << "AI 决策(突袭)：改为不摸牌，获得 " << picks[0]->name << "、" << picks[1]->name
<< " 的各一张手牌。" << endl;
} else {
// 【1v1 单挑 / 仅剩一名敌人】改为不摸牌只能拿 1 张（“摸 2 换 1 偷 1”），需要权衡后再决定：
// 1) 对手只有 1 张手牌：直接剥掉其最后一张手牌（无法出【闪】/【桃】响应，也无法靠手牌防御）→ 发动；
//    但对手是诸葛亮时偷光会令其进入【空城】（免疫【杀】/【决斗】），绝不发动；
// 2) 对手仅剩 1 点体力且自己手里有可用的进攻牌：估算对手握有【闪】/【桃】的概率，较高时发动，
//    尝试拆掉保命牌确保斩杀；
// 3) 其余情况（对手手牌 >= 2 且血量健康）：摸 2 张更稳，不发动；
// 4) 无限火力（摸 3 张）：换 1 张更亏，只在“对手 1 手牌 + 1 体力 + 自己有进攻牌”能确保斩杀时才发动。
Player* f = foes[0];
int oppHand = (int)f->handCards.size();
bool kongchengBackfire = (f->general != NULL && f->general->hasKongcheng() && oppHand == 1);
bool hasAttack = false;
if (g->inShaRange(self, f) && findEffectiveShaIndex(self, f) != -1) hasAttack = true;
if (self->findCard(CARD_JU_DUEL) != -1 || self->findCard(CARD_NANMANRUQIN) != -1
|| self->findCard(CARD_WANJIANQIFA) != -1) hasAttack = true;
bool useTuxi = false;
if (kongchengBackfire) {
cout << "AI 决策(突袭)：" << f->name << "（诸葛亮）只有 1 张手牌，突袭会令其进入【空城】"
<< "（无法再成为【杀】/【决斗】的目标），不发动，正常摸牌。" << endl;
} else if (dc >= 3) {
// 无限火力：摸 3 张换 1 张太亏
if (oppHand == 1 && f->hp <= 1 && hasAttack) {
useTuxi = true;
cout << "AI 决策(突袭)：" << f->name << " 仅剩 1 点体力且只有 1 张手牌，自己手里有进攻牌，"
<< "突袭剥掉其最后一张手牌可确保斩杀，发动（放弃摸 " << dc << " 张）。" << endl;
} else {
cout << "AI 决策(突袭)：本模式摸 " << dc << " 张，改为不摸牌只拿 1 张太亏，"
<< "当前局面（" << f->name << " 体力 " << f->hp << "、手牌 " << oppHand << " 张）不足以确保收益，不发动。"
<< endl;
}
} else if (oppHand == 1) {
useTuxi = true;
cout << "AI 决策(突袭)：" << f->name << " 只有 1 张手牌，突袭直接剥掉其最后一张手牌"
<< "（无法出【闪】/【桃】响应），发动。" << endl;
} else if (f->hp <= 1 && hasAttack) {
int pShan = g->estimateResponse(self, f, CARD_SHAN);
int pTao = g->estimateResponse(self, f, CARD_TAO);
if (pShan >= 45 || pTao >= 30) {
useTuxi = true;
cout << "AI 决策(突袭)：" << f->name << " 仅剩 1 点体力，估算其有【闪】概率 " << pShan
<< "%、有【桃】概率 " << pTao << "%，突袭尝试拆掉其保命牌，发动。" << endl;
} else {
cout << "AI 决策(突袭)：" << f->name << " 仅剩 1 点体力，但估算其有【闪】概率 " << pShan
<< "%、有【桃】概率 " << pTao << "%（较低），摸 2 张更稳，不发动。" << endl;
}
} else {
cout << "AI 决策(突袭)：1v1 单挑改为不摸牌只能拿 " << f->name << " 的 1 张手牌（当前 " << oppHand
<< " 张、体力 " << f->hp << "），收益不如正常摸 " << dc << " 张，不发动。" << endl;
}
if (!useTuxi) return false;
picks.push_back(f);
}
} else {
if (!g->skillConfirm(self, "摸牌阶段：是否发动【突袭】（改为不摸牌，获得至多两名其他角色的各一张手牌）?")) {
cout << "  " << self->name << " 放弃发动【突袭】，正常摸牌。" << endl;
return false;
}
while (picks.size() < 2) {
vector<Player*> avail;
for (size_t i = 0; i < cands.size(); ++i) {
bool used = false;
for (size_t k = 0; k < picks.size(); ++k) if (picks[k] == cands[i]) used = true;
if (!used) avail.push_back(cands[i]);
}
if (avail.empty()) break;
if (picks.empty() && avail.size() == 1) {
// 【体验优化】只有一名可选目标（1v1 单挑 / 2v2 只剩一名有手牌的敌人）时自动选中，不再多问一次
picks.push_back(avail[0]);
cout << "  【突袭】只有一名可选目标，自动选择 " << avail[0]->name << "。" << endl;
continue;
}
cout << "  【突袭】请选择要获得其一张手牌的角色（还可选择 " << (2 - (int)picks.size()) << " 名）:" << endl;
for (size_t i = 0; i < avail.size(); ++i) {
Player* q = avail[i];
cout << "   " << (i + 1) << ". " << q->seat << "号位 " << q->name
<< g->campTag(self, q) << " 体力 " << q->hp << "/" << q->maxHp
<< "  手牌 " << q->handCards.size() << " 张" << endl;
}
cout << "   0. 不再选择" << endl << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, (int)avail.size(), c, eof) || c == 0) break;
picks.push_back(avail[c - 1]);
}
if (picks.empty()) {
cout << "  未选择目标，放弃发动【突袭】，正常摸牌。" << endl;
return false;
}
}
for (size_t k = 0; k < picks.size(); ++k) {
Player* t = picks[k];
if (t->handCards.empty()) continue;
int idx = g->rng.below((int)t->handCards.size()); // 官方：随机获得其一张手牌
Card c = t->takeHandCardAt(idx, false);      // 不进弃牌堆，直接易手
self->gainCard(c, false);
cout << "  " << self->name << " 发动【突袭】，获得 " << t->name << " 的一张手牌: " << cardLabel(c) << endl;
}
return true; // 技能接管摸牌阶段（改为不摸牌）
}

// —— 诸葛亮【观星】AI 排牌：先照顾自己即将到来的判定，再把烂牌喂给即将摸牌的敌人 ——
static void aiGuanxingArrange(Player* self, const vector<Card>& top, vector<Card>& toTop, vector<Card>& toBottom) {
Game* g = self->game;
toTop.clear();
toBottom.clear();
int X = (int)top.size();
vector<bool> taken(X, false);
// 1) 判定区最后一张最先判定（judgePhase 从后往前），为它安排牌堆顶第一张
if (!self->judgeArea.empty()) {
CardType jt = self->judgeArea.back().type;
int best = -1;
for (int i = 0; i < X; ++i) {
const Card& c = top[i];
bool good = false;
if (jt == CARD_LEBUSISHU) good = (c.suit == 1);                              // 红桃 → 乐不思蜀失效
else if (jt == CARD_BINGLIANGCUNDUAN) good = (c.suit == 2);                 // 梅花 → 兵粮寸断失效
else if (jt == CARD_SHANDIAN) good = !(c.suit == 0 && c.point >= 2 && c.point <= 9); // 避开黑桃 2~9
if (good && best == -1) best = i;
}
if (best >= 0) {
toTop.push_back(top[best]);
taken[best] = true;
cout << "AI 决策(观星)：判定区有" << cardLabel(self->judgeArea.back())
<< "，把" << cardLabel(top[best]) << " 置于牌堆顶以化解判定。" << endl;
} else {
cout << "AI 决策(观星)：判定区有" << cardLabel(self->judgeArea.back())
<< "，但观看到的牌里没有能化解判定的牌。" << endl;
}
}
// 2) 其余牌：把自己下次摸牌前「其他角色预计摸走的张数」都换成对敌方最没用的牌，好牌沉到牌堆底
int others = 0;
for (size_t i = 0; i < g->seatOrder.size(); ++i) {
Player* q = g->seatOrder[i];
if (q != NULL && !q->isDead && q != self) ++others;
}
int enemyDraw = others * 2;
vector<pair<int, int> > ranked; // (对敌方价值, 下标)，价值越低越先被敌人摸走
for (int i = 0; i < X; ++i) {
if (taken[i]) continue;
ranked.push_back(make_pair(handDisruptValue(self, NULL, top[i].type, false), i));
}
sort(ranked.begin(), ranked.end());
int nTop = enemyDraw;
if (nTop > (int)ranked.size()) nTop = (int)ranked.size();
for (int k = 0; k < (int)ranked.size(); ++k) {
if (k < nTop) toTop.push_back(top[ranked[k].second]);
else toBottom.push_back(top[ranked[k].second]);
}
cout << "AI 决策(观星)：预计其他角色在自己摸牌前共摸 " << enemyDraw << " 张，"
<< "把 " << nTop << " 张价值最低的牌置于牌堆顶，其余 " << ((int)ranked.size() - nTop)
<< " 张置于牌堆底。" << endl;
}

// —— 诸葛亮【观星】：准备阶段观看牌堆顶 X 张（X=存活角色数，至多 5），任意数量以任意顺序置于牌堆顶，其余置于牌堆底 ——
void GeneralZhugeLiang::onTurnStart(Player* self, Player* opponent) {
(void)opponent;
if (self == NULL || self->game == NULL || self->isDead) return;
Game* g = self->game;
int alive = g->aliveSeatCount();
int X = (alive < 5) ? alive : 5;
if (X <= 0) return;
if (!self->isAI) {
if (!g->skillConfirm(self, "准备阶段：是否发动【观星】观看牌堆顶的 " + to_string(X) + " 张牌并重新排列?")) {
cout << "  " << self->name << " 放弃发动【观星】。" << endl;
return;
}
}
vector<Card> top; // top[0] = 牌堆顶第一张（drawOneCard 取 drawPile 末尾）
for (int i = 0; i < X; ++i) top.push_back(g->drawOneCard());
cout << "  【观星】" << self->name << " 观看牌堆顶 " << X << " 张牌（按从上到下顺序）:" << endl;
for (int i = 0; i < X; ++i) cout << "   " << (i + 1) << ". " << cardLabel(top[i]) << endl;
vector<Card> toTop, toBottom;
if (self->isAI) {
aiGuanxingArrange(self, top, toTop, toBottom);
} else {
// 玩家：依次输入要置于牌堆顶的牌编号（先输入的牌在最上面），输入 0 结束；其余按原顺序置于牌堆底
vector<bool> used(X, false);
while (true) {
cout << "  【观星】请输入要置于牌堆顶的牌编号（先输入的牌在最上面；输入 0 结束，其余置于牌堆底）: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, X, c, eof) || c == 0) break;
if (used[c - 1]) { cout << "  这张牌已经选过了。" << endl; continue; }
used[c - 1] = true;
toTop.push_back(top[c - 1]);
}
for (int i = 0; i < X; ++i) if (!used[i]) toBottom.push_back(top[i]);
}
// 放回牌堆：牌堆顶 = drawPile 末尾（drawOneCard 取 back），先摸到的牌最后压入
for (int i = (int)toTop.size() - 1; i >= 0; --i) g->drawPile.push_back(toTop[i]);
// 牌堆底 = drawPile 开头
for (int i = (int)toBottom.size() - 1; i >= 0; --i) g->drawPile.insert(g->drawPile.begin(), toBottom[i]);
cout << "  【观星】结果：牌堆顶 " << toTop.size() << " 张，牌堆底 " << toBottom.size() << " 张。" << endl;
}

// ==================== 标准版扩展武将（第三批）：夏侯惇 / 陆逊 / 司马懿 ====================
// —— 夏侯惇【刚烈】：每当你受到伤害后，你可以进行判定：若结果不为红桃，则伤害来源选择
//    弃置两张手牌，或受到你造成的 1 点伤害（一次伤害事件只触发一次，多点伤害不重复触发）——
void GeneralXiahouDun::onDamaged(Player* victim, int damage, int elem) {
(void)elem;
if (victim == NULL || victim->game == NULL || victim->isDead || damage <= 0) return;
Game* g = victim->game;
Player* src = g->currentDamageSource;
if (src == NULL || src->isDead) {
cout << "  【刚烈】没有伤害来源，无法发动。" << endl;
return;
}
if (src == victim) return;
// 【刚烈】造成的 1 点伤害不是由某张牌造成的：临时清空当前伤害牌，避免曹操【奸雄】误拿此前命中夏侯惇的牌
auto dealGanglieDamage = [&](Player* target) {
bool prevHas = g->hasDamageCard;
Card prevCard = g->currentDamageCard;
g->hasDamageCard = false;
{ DamageSourceGuard dsg(g, victim); target->takeDamage(1); }
g->hasDamageCard = prevHas;
g->currentDamageCard = prevCard;
};
bool use = false;
if (victim->isAI) {
use = true;
cout << "AI 技能【刚烈】：" << victim->name << " 受到 " << damage << " 点伤害，发动【刚烈】进行判定。" << endl;
} else {
use = g->skillConfirm(victim, "是否发动【刚烈】进行判定（结果不为红桃时，伤害来源须弃置两张手牌或受到你造成的 1 点伤害）?");
}
if (!use) {
if (!victim->isAI) cout << "  " << victim->name << " 放弃发动【刚烈】。" << endl;
return;
}
Card jc = g->flipJudgeCardFor(victim, JUDGE_GANGLE);
cout << "  【刚烈】判定牌: " << cardLabel(jc) << "（" << suitText(jc.suit) << "）" << endl;
if (jc.suit == 1) {
cout << "  判定为红桃，【刚烈】无效。" << endl;
return;
}
cout << "  判定不为红桃，【刚烈】生效！伤害来源 " << src->name
<< " 须选择：弃置两张手牌，或受到 " << victim->name << " 造成的 1 点伤害。" << endl;
if ((int)src->handCards.size() < 2) {
cout << "  " << src->name << " 手牌不足 2 张，只能受到 1 点伤害。" << endl;
dealGanglieDamage(src);
return;
}
bool discardTwo = false;
int first = -1, second = -1;
if (src->isAI) {
// AI 决策：比较“弃掉两张最低价值手牌”与“承受 1 点伤害”的代价
vector<pair<int, int> > vals;
for (size_t i = 0; i < src->handCards.size(); ++i) {
vals.push_back(make_pair(g->aiKeepValue(src, src->handCards[i].type), (int)i));
}
sort(vals.begin(), vals.end());
first = vals[0].second;
second = vals[1].second;
int cost = vals[0].first + vals[1].first;
int dmgCost = (src->hp <= 2) ? 100000 : ((src->hp == 3) ? 110 : 70); // 1~2 血时挨打可能进濒死，几乎必然弃牌
discardTwo = (cost <= dmgCost);
cout << "AI 决策(刚烈)：弃两张最低价值手牌（" << cardLabel(src->handCards[first]) << " + "
<< cardLabel(src->handCards[second]) << "，代价 " << cost << "）与承受 1 点伤害（当前体力 "
<< src->hp << "，代价 " << dmgCost << "）比较，选择"
<< (discardTwo ? "弃置两张手牌。" : "承受 1 点伤害。") << endl;
} else {
cout << "  【刚烈】请选择：1. 弃置两张手牌   2. 受到 " << victim->name << " 造成的 1 点伤害" << endl;
cout << "  输入: ";
int ch = 0; bool eof = false;
if (!menuReadChoice(1, 2, ch, eof)) ch = 2;
if (ch == 1) {
if (g->playerPickTwoHandCards(src, "  【刚烈】请选择要弃置的两张手牌:", first, second)) discardTwo = true;
else cout << "  未完成选牌，改为受到 1 点伤害。" << endl;
} else discardTwo = false;
}
if (discardTwo) {
if (first < second) swap(first, second); // 先弃下标大的，避免下标错位
Card c1 = src->handCards[first];
Card c2 = src->handCards[second];
cout << "  " << src->name << " 弃置两张手牌: " << cardLabel(c1) << "、" << cardLabel(c2) << endl;
src->takeHandCardAt(first, true);
src->takeHandCardAt(second, true);
return;
}
cout << "  " << src->name << " 受到 " << victim->name << " 造成的 1 点伤害。" << endl;
dealGanglieDamage(src);
}

// —— 陆逊【连营】：当你失去最后的手牌时，你可以摸一张牌 ——
void GeneralLuXun::onLoseLastHandCard(Player* self) {
if (self == NULL || self->game == NULL || self->isDead) return;
Game* g = self->game;
bool use = false;
if (self->isAI) {
use = true;
cout << "AI 技能【连营】：" << self->name << " 失去最后的手牌，摸一张牌。" << endl;
} else {
use = g->skillConfirm(self, "你失去了最后的手牌，是否发动【连营】摸一张牌?");
}
if (!use) {
if (!self->isAI) cout << "  " << self->name << " 放弃发动【连营】。" << endl;
return;
}
self->draw(1);
}

// 司马懿【反馈】：从伤害来源处按编号取走一张牌（手牌随机一张，或指定的装备区牌），加入自己手牌
static bool simayiTakeCardFrom(Game* g, Player* src, Player* who, int r) {
if (g == NULL || src == NULL || who == NULL) return false;
int handSize = (int)src->handCards.size();
if (r < handSize) {
int idx = r;
cout << "  " << who->name << " 发动【反馈】，获得 " << src->name << " 的一张手牌: "
<< cardLabel(src->handCards[idx]) << endl;
Card c = src->takeHandCardAt(idx, false);
who->gainCard(c, false);
return true;
}
int eq = r - handSize;
std::optional<Card>* slots[4] = { &src->weapon, &src->armor, &src->offMount, &src->defMount };
const char* labels[4] = { "武器", "防具", "进攻马", "防御马" };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if (eq == 0) {
Card c = **slots[k];
slots[k]->reset();
cout << "  " << who->name << " 发动【反馈】，获得 " << src->name << " 的" << labels[k]
<< cardLabel(c) << endl;
who->gainCard(c, false);
if (c.type == CARD_BAIYIN_SHI) { // 【白银狮子】离场：原持有者回复 1 点体力
src->hp = min(src->hp + 1, src->maxHp);
cout << "  【白银狮子】离场，" << src->name << " 回复1点体力。当前体力: " << src->hp << endl;
}
g->notifyLoseEquipment(src, c); // 【孙尚香·枭姬】：被【反馈】拿走装备区的牌也会触发
return true;
}
--eq;
}
return false;
}

// —— 司马懿【反馈】：每当你受到伤害后，你可以获得伤害来源的一张牌（手牌或装备区）——
void GeneralSimaYi::onDamaged(Player* victim, int damage, int elem) {
(void)elem;
if (victim == NULL || victim->game == NULL || victim->isDead || damage <= 0) return;
Game* g = victim->game;
Player* src = g->currentDamageSource;
if (src == NULL || src->isDead) {
cout << "  【反馈】没有伤害来源，无法发动。" << endl;
return;
}
if (src == victim) return;
int handSize = (int)src->handCards.size();
int equipCount = (src->hasWeapon() ? 1 : 0) + (src->hasArmor() ? 1 : 0)
+ (src->hasOffMount() ? 1 : 0) + (src->hasDefMount() ? 1 : 0);
if (handSize + equipCount <= 0) {
cout << "  【反馈】伤害来源 " << src->name << " 没有牌可以获得，无法发动。" << endl;
return;
}
bool use = false;
if (victim->isAI) {
use = true;
cout << "AI 技能【反馈】：" << victim->name << " 受到伤害，发动【反馈】获得 " << src->name
<< " 的一张牌。" << endl;
} else {
use = g->skillConfirm(victim, "是否发动【反馈】获得伤害来源 " + src->name + " 的一张牌?");
}
if (!use) {
if (!victim->isAI) cout << "  " << victim->name << " 放弃发动【反馈】。" << endl;
return;
}
int pick = -1;
if (victim->isAI) {
// AI：手牌按未知牌池期望价值估算，装备区逐件按“拿来自己用”的价值评分，取最高
int bestScore = -1, bestKind = -1; // -1 无；0 手牌；1..4 对应 武器/防具/进攻马/防御马
if (handSize > 0) {
int poolTotal = 0;
int ev = g->aiHandExpectedValue(src, true, victim, poolTotal);
cout << "AI 记牌(反馈)：对手手牌 " << handSize << " 张，未知牌池 " << poolTotal
<< " 张，随机一张期望价值 " << ev << "。" << endl;
bestScore = ev;
bestKind = 0;
}
bool hasArr[4] = { src->hasWeapon(), src->hasArmor(), src->hasOffMount(), src->hasDefMount() };
CardType typeArr[4] = { (CardType)src->weaponType(), (CardType)src->armorType(),
(CardType)src->offMountType(), (CardType)src->defMountType() };
const char* nameArr[4] = { "武器", "防具", "进攻马", "防御马" };
for (int k = 0; k < 4; ++k) {
if (!hasArr[k]) continue;
int sc = disruptScoreForAI(victim, src, typeArr[k], true);
cout << "AI 决策(反馈)：装备区" << nameArr[k] << " 价值 " << sc << "。" << endl;
if (sc > bestScore) { bestScore = sc; bestKind = k + 1; }
}
if (bestKind == 0) pick = g->rng.below(handSize);
else if (bestKind >= 1) {
int slotK = bestKind - 1;
int offset = 0;
for (int k = 0; k < slotK; ++k) if (hasArr[k]) ++offset;
pick = handSize + offset;
}
cout << "AI 决策(反馈)：选择获得 " << src->name << " 的"
<< (bestKind == 0 ? string("一张手牌。") : string(nameArr[bestKind - 1]) + "。") << endl;
} else {
// 玩家：列出可获得的区域（手牌随机一张 / 各装备区牌），由玩家自行选择
vector<int> picks;
vector<string> labels;
if (handSize > 0) {
picks.push_back(g->rng.below(handSize));
labels.push_back("手牌（随机一张，共 " + to_string(handSize) + " 张）");
}
int eq = handSize;
if (src->hasWeapon()) { picks.push_back(eq++); labels.push_back("武器 " + cardLabel(*src->weapon)); }
if (src->hasArmor()) { picks.push_back(eq++); labels.push_back("防具 " + cardLabel(*src->armor)); }
if (src->hasOffMount()) { picks.push_back(eq++); labels.push_back("进攻马 " + cardLabel(*src->offMount)); }
if (src->hasDefMount()) { picks.push_back(eq++); labels.push_back("防御马 " + cardLabel(*src->defMount)); }
cout << "  【反馈】请选择要获得 " << src->name << " 的哪一张牌:" << endl;
for (size_t i = 0; i < labels.size(); ++i) cout << "   " << (i + 1) << ". " << labels[i] << endl;
cout << "  输入: ";
int ch = 0; bool eof = false;
if (!menuReadChoice(1, (int)labels.size(), ch, eof)) return;
pick = picks[ch - 1];
}
if (pick < 0) return;
simayiTakeCardFrom(g, src, victim, pick);
}

// ==================== 标准版扩展武将（第四批）：许褚 / 大乔 / 袁术 ====================
// —— 许褚【裸衣】（标准版）：摸牌阶段摸牌时，你可以少摸一张牌；若如此做，本回合【杀】和【决斗】造成的伤害+1 ——
bool GeneralXuChu::onDrawPhase(Player* self, Player* opponent) {
(void)opponent;
if (self == NULL || self->game == NULL || self->isDead) return false;
Game* g = self->game;
int dc = (g->mode != NULL) ? g->mode->drawCount() : 2;
if (dc <= 0) return false;
bool use = false;
if (self->isAI) {
// AI：只有手里确实有可用的进攻牌（射程内的有效【杀】或【决斗】，且对手不在【空城】）才值得少摸一张
bool canAttack = false;
for (size_t i = 0; i < g->seatOrder.size(); ++i) {
Player* q = g->seatOrder[i];
if (q == NULL || q->isDead || q == self || g->aiIsAlly(self, q)) continue;
if (g->kongchengBlocks(q)) continue;
if (g->inShaRange(self, q) && findEffectiveShaIndex(self, q) != -1) canAttack = true;
if (self->findCard(CARD_JU_DUEL) != -1) canAttack = true;
}
use = canAttack;
if (use) {
cout << "AI 决策(裸衣)：手里有可用的【杀】/【决斗】，少摸一张牌换本回合伤害+1，发动。" << endl;
} else {
cout << "AI 决策(裸衣)：手里没有能打到对手的【杀】/【决斗】，少摸一张牌纯亏，暂不发动。" << endl;
}
} else {
use = g->skillConfirm(self, "摸牌阶段：是否发动【裸衣】（少摸一张牌，本回合你的【杀】和【决斗】造成的伤害+1）?");
if (!use) cout << "  " << self->name << " 放弃发动【裸衣】，正常摸牌。" << endl;
}
if (!use) return false;
self->luoyiActive = true;
cout << "  " << self->name << " 发动【裸衣】，本回合少摸一张牌，其【杀】和【决斗】造成的伤害+1！" << endl;
self->draw(dc - 1);
return true; // 技能接管摸牌阶段
}

// —— 大乔【国色】/【流离】 ——
bool GeneralDaQiao::useActiveSkill(Player* self, Player* opponent, Game* g) {
if (g == NULL) return false;
return g->useGuoseSkill(self, opponent);
}


// ==================== 标准版补齐（第五批）：刘备 / 黄月英 / 孙尚香 / 华佗 / 貂蝉 ====================
// —— 刘备【仁德】 ——
bool GeneralLiuBei::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useRendeSkill(self);
}

// —— 黄月英【集智】：非延时类锦囊牌清单 ——
static bool isNonDelayTrickType(CardType t) {
switch (t) {
case CARD_JU_DUEL:
case CARD_WUZHONGSHENGYOU:
case CARD_GUOHECHAIQIAO:
case CARD_NANMANRUQIN:
case CARD_WANJIANQIFA:
case CARD_SHUNSHOU:
case CARD_JIEDAO:
case CARD_HUOGONG:
case CARD_TIESUO:
case CARD_TAOYUAN:
case CARD_WUGU:
case CARD_WUXIE: // 官方 FAQ：回合外使用【无懈可击】同样触发【集智】摸牌
return true;
default:
return false; // 基本牌、装备牌、延时锦囊（乐不思蜀/兵粮寸断/闪电）不触发
}
}

void GeneralHuangYueYing::onCardUsed(Player* user, const Card& card, Player* target) {
(void)target;
if (user == NULL || user->game == NULL || user->isDead) return;
if (user->general == NULL || !user->general->hasJizhi()) return;
if (!isNonDelayTrickType(card.type)) return;
Game* g = user->game;
bool use = false;
if (user->isAI) {
use = true;
cout << "AI 技能【集智】：" << user->name << " 使用锦囊牌，摸一张牌。" << endl;
} else {
use = g->skillConfirm(user, "你使用了非延时类锦囊牌，是否发动【集智】摸一张牌?");
}
if (use) user->draw(1);
else cout << "  " << user->name << " 放弃发动【集智】。" << endl;
}

// —— 孙尚香【结姻】 ——
bool GeneralSunShangXiang::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useJieyinSkill(self);
}

// —— 华佗【青囊】 ——
bool GeneralHuaTuo::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useQingnangSkill(self);
}

// —— 貂蝉【离间】/【闭月】 ——
bool GeneralDiaoChan::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useLijianSkill(self);
}

void GeneralDiaoChan::onEndPhase(Player* self, Player* opponent) {
(void)opponent;
if (self == NULL || self->game == NULL || self->isDead) return;
if (self->general == NULL || !self->general->isBiyue()) return;
Game* g = self->game;
bool use = false;
if (self->isAI) {
use = true;
cout << "AI 技能【闭月】：" << self->name << " 结束阶段开始时摸一张牌。" << endl;
} else {
use = g->skillConfirm(self, "结束阶段开始时：是否发动【闭月】摸一张牌?");
}
if (use) self->draw(1);
else cout << "  " << self->name << " 放弃发动【闭月】。" << endl;
}

// ==================== 周瑜（标准版）：英姿 / 反间 ====================
// —— 周瑜【英姿】：摸牌阶段，你可以额外摸一张牌（AI 必发动；玩家确认） ——
bool GeneralZhouYu::onDrawPhase(Player* self, Player* opponent) {
(void)opponent;
if (self == NULL || self->game == NULL || self->isDead) return false;
Game* g = self->game;
int dc = (g->mode != NULL) ? g->mode->drawCount() : 2;
bool use = false;
if (self->isAI) {
use = true;
cout << "AI 技能【英姿】：" << self->name << " 摸牌阶段额外摸一张牌。" << endl;
} else {
use = g->skillConfirm(self, "摸牌阶段：是否发动【英姿】额外摸一张牌?");
}
if (!use) {
cout << "  " << self->name << " 放弃发动【英姿】。" << endl;
return false;
}
self->draw(dc + 1);
return true;
}

// —— 周瑜【反间】 ——
bool GeneralZhouYu::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useFanjianSkill(self);
}

// ==================== 武将池：随机抽取候选武将 ====================
vector<int> GeneralPoolRegistry::drawFromPool(Rng& rng, GeneralPool* pool, int k) {
vector<int> pick;
if (pool == NULL || k <= 0 || pool->members.empty()) return pick;
vector<int> tmp = pool->members;
for (int i = (int)tmp.size() - 1; i > 0; --i) {
int j = rng.below(i + 1);
if (j != i) swap(tmp[i], tmp[j]);
}
int n = (k < (int)tmp.size()) ? k : (int)tmp.size();
for (int i = 0; i < n; ++i) pick.push_back(tmp[i]);
return pick;
}
