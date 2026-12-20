// ==================== 武将模块 · 魏势力（7 名）：甄姬 / 郭嘉 / 曹操 / 张辽 / 夏侯惇 / 司马懿 / 许褚（v1.2.12 从 general.h/general.cpp 拆出） ====================
// 具体派生类仅在本文件可见；外部通过 general.h 的工厂声明与 GeneralRegistry 访问。
#include "general.h"
#include "player.h"
#include "game.h"
#include "console.h"
using namespace std;

// ==================== 武将类定义 ====================
// 甄姬：倾国（黑色手牌当【闪】）+ 洛神（准备阶段判定，黑色则获得并可重复）
class GeneralZhenJi : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_QINGGUO | SKILL_FEMALE); }
virtual std::string name() const { return "甄姬"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("倾国"); v.push_back("洛神"); return v; }
virtual std::string desc() const { return "倾国：你可以将一张黑色手牌当【闪】打出；洛神：准备阶段，你可以进行判定，若结果为黑色则获得此牌，然后可以重复此流程"; }
virtual bool canActAsShan(const Card& c) const { return !c.red; }
virtual std::string shanTag() const { return "倾国"; }
virtual int aiThreatMod() const { return -4; } // 倾国难杀，集火优先级略降
virtual void onTurnStart(Player* self, Player* opponent);
};

// 郭嘉：天妒（判定牌生效后可获得）+ 遗计（每受 1 点伤害后摸两张牌，可将其中任意张交给他人）
class GeneralGuoJia : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_TIANDU | SKILL_YIJI); }
virtual std::string name() const { return "郭嘉"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("天妒"); v.push_back("遗计"); return v; }
virtual std::string desc() const { return "天妒：你的判定牌生效后，你可以获得之；遗计：你每受到 1 点伤害后，可以摸两张牌，然后将其中任意张交给其他角色"; }
virtual int aiThreatMod() const { return -5; } // 受伤反而摸牌，不宜优先打
virtual void onDamaged(Player* victim, int damage, int elem);
};

// 曹操：奸雄——受到伤害后，可以获得造成伤害的牌
class GeneralCaoCao : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_JIANXIONG | SKILL_HUJIA); }
virtual std::string name() const { return "曹操"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("奸雄"); return v; }
virtual std::string desc() const { return "奸雄：你受到伤害后，你可以获得造成伤害的牌"; }
virtual int aiThreatMod() const { return -4; } // 受伤能拿回伤害牌，不宜优先打
virtual void onDamaged(Player* victim, int damage, int elem);
};

// 张辽：突袭——摸牌阶段，你可以改为获得至多两名其他角色的各一张手牌（标准版：不摸牌，改偷牌）
class GeneralZhangLiao : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_TUXI); }
virtual std::string name() const { return "张辽"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("突袭"); return v; }
virtual std::string desc() const { return "突袭：摸牌阶段，你可以改为获得至多两名其他角色的各一张手牌（标准版：改为不摸牌）"; }
virtual int aiThreatMod() const { return 5; } // 每回合削弱敌方手牌，优先压制
virtual bool onDrawPhase(Player* self, Player* opponent);
};

// 夏侯惇：刚烈——每当你受到伤害后，你可以进行判定：若结果不为红桃，则伤害来源选择弃置两张手牌或受到你造成的 1 点伤害
class GeneralXiahouDun : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_GANGLIE); }
virtual std::string name() const { return "夏侯惇"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("刚烈"); return v; }
virtual std::string desc() const { return "刚烈：每当你受到伤害后，你可以进行判定：若结果不为红桃，则伤害来源选择一项：弃置两张手牌，或受到你造成的 1 点伤害"; }
virtual int aiThreatMod() const { return -3; } // 受伤会反制伤害来源，进攻优先级略降
virtual void onDamaged(Player* victim, int damage, int elem);
};

// 司马懿：反馈（受到伤害后可获得伤害来源的一张牌）+ 鬼才（判定牌生效前可打出一张手牌代替之）
class GeneralSimaYi : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_FANKUI | SKILL_GUICAI); }
virtual std::string name() const { return "司马懿"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("反馈"); v.push_back("鬼才"); return v; }
virtual std::string desc() const { return "反馈：每当你受到伤害后，你可以获得伤害来源的一张牌；鬼才：在任意角色的判定牌生效前，你可以打出一张手牌代替之"; }
virtual int aiThreatMod() const { return -2; } // 被打会反拿一张牌，且能改判
virtual void onDamaged(Player* victim, int damage, int elem);
};

// 许褚：裸衣——摸牌阶段摸牌时，你可以少摸一张牌：若如此做，本回合你使用【杀】和【决斗】造成的伤害+1
class GeneralXuChu : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_LUOYI); }
virtual std::string name() const { return "许褚"; }
virtual int faction() const { return 1; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("裸衣"); return v; }
virtual std::string desc() const { return "裸衣：摸牌阶段摸牌时，你可以少摸一张牌；若如此做，你于此回合内使用【杀】或【决斗】造成的伤害+1"; }
virtual int aiThreatMod() const { return 2; } // 裸衣爆发，伤害+1 威胁大
virtual bool onDrawPhase(Player* self, Player* opponent);
};

// ==================== 技能实现（需要 Game 完整定义） ====================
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
// 【刚烈】造成的 1 点伤害不是由某张牌造成的：走无伤害牌技能伤害入口（内部恢复伤害上下文），
// 避免曹操【奸雄】误拿此前命中夏侯惇的牌
auto dealGanglieDamage = [&](Player* target) {
g->dealSkillDamage(victim, target, 1);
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

// ==================== 工厂函数（GeneralRegistry::Holder 按固定下标调用） ====================
std::unique_ptr<General> createGeneralZhenJi() { return std::unique_ptr<General>(new GeneralZhenJi()); }
std::unique_ptr<General> createGeneralGuoJia() { return std::unique_ptr<General>(new GeneralGuoJia()); }
std::unique_ptr<General> createGeneralCaoCao() { return std::unique_ptr<General>(new GeneralCaoCao()); }
std::unique_ptr<General> createGeneralZhangLiao() { return std::unique_ptr<General>(new GeneralZhangLiao()); }
std::unique_ptr<General> createGeneralXiahouDun() { return std::unique_ptr<General>(new GeneralXiahouDun()); }
std::unique_ptr<General> createGeneralSimaYi() { return std::unique_ptr<General>(new GeneralSimaYi()); }
std::unique_ptr<General> createGeneralXuChu() { return std::unique_ptr<General>(new GeneralXuChu()); }
