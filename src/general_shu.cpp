// ==================== 武将模块 · 蜀势力（8 名）：关羽 / 张飞 / 赵云 / 马超 / 黄忠 / 诸葛亮 / 刘备 / 黄月英（v1.2.12 从 general.h/general.cpp 拆出） ====================
// 具体派生类仅在本文件可见；外部通过 general.h 的工厂声明与 GeneralRegistry 访问。
#include "general.h"
#include "player.h"
#include "game.h"
#include "console.h"
using namespace std;

// ==================== 武将类定义 ====================
class GeneralGuanYu : public StandardGeneral {
public:
virtual std::string name() const { return "关羽"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("武圣"); return v; }
virtual std::string desc() const { return "武圣：你可以将一张红色牌当【杀】使用或打出"; }
virtual bool canActAsSha(const Card& c) const { return c.red; }
virtual bool canConvertFromEquip() const { return true; } // 官方 FAQ：装备区里的红色牌同样可以当【杀】
virtual std::string convertTag() const { return "武圣"; }
};

class GeneralZhangFei : public StandardGeneral {
public:
virtual std::string name() const { return "张飞"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("咆哮"); return v; }
virtual std::string desc() const { return "咆哮（锁定技）：你使用【杀】无次数限制"; }
virtual int shaLimit() const { return 99; }
};

class GeneralZhaoYun : public StandardGeneral {
public:
virtual std::string name() const { return "赵云"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("龙胆"); return v; }
virtual std::string desc() const { return "龙胆：你可以将【闪】当【杀】、【杀】当【闪】使用或打出"; }
virtual bool canActAsSha(const Card& c) const { return c.type == CARD_SHAN; }
virtual bool canActAsShan(const Card& c) const { return c.type == CARD_SHA; }
virtual std::string convertTag() const { return "龙胆"; }
};

class GeneralMaChao : public StandardGeneral {
public:
virtual std::string name() const { return "马超"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("马术"); v.push_back("铁骑"); return v; }
virtual std::string desc() const { return "马术（锁定技）：计算距离-1（距离系统已接入，多人模式生效；1v1 双方相邻故距离恒为 1）；铁骑：使用【杀】指定目标后你可以进行判定，结果为红色则此【杀】不能被【闪】响应"; }
virtual int distMod() const { return -1; } // 马术：计算距离 -1
virtual bool onShaTargeted(Player* self, Player* target, Game* g);
};

class GeneralHuangZhong : public StandardGeneral {
public:
virtual std::string name() const { return "黄忠"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("烈弓"); return v; }
virtual std::string desc() const { return "烈弓：使用【杀】指定目标后，若目标手牌数不小于你的体力值，或不大于你的攻击范围，你可以令此【杀】不能被【闪】响应"; }
virtual bool onShaTargeted(Player* self, Player* target, Game* g);
};

// 诸葛亮：观星（准备阶段观看牌堆顶 X 张并重排）+ 空城（锁定技：无手牌时不能成为【杀】/【决斗】的目标）
class GeneralZhugeLiang : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_GUANXING | SKILL_KONGCHENG); }
virtual std::string name() const { return "诸葛亮"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("观星"); v.push_back("空城"); return v; }
virtual std::string desc() const { return "观星：准备阶段，你可以观看牌堆顶的 X 张牌（X 为存活角色数且至多为 5），然后将其中任意数量的牌以任意顺序置于牌堆顶，其余置于牌堆底；空城（锁定技）：若你没有手牌，你不能成为【杀】或【决斗】的目标"; }
virtual int aiThreatMod() const { return -3; } // 空城时免疫杀/决斗，集火优先级略降
virtual void onTurnStart(Player* self, Player* opponent);
};

// 刘备：仁德（出牌阶段可将任意张手牌交给其他角色，本阶段首次给出达到两张时回复1点体力）+ 激将（主公技）
class GeneralLiuBei : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_RENDE | SKILL_JIJIANG); }
virtual std::string name() const { return "刘备"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("仁德"); v.push_back("激将"); return v; }
virtual std::string desc() const { return "仁德：出牌阶段，你可以将任意张手牌交给其他角色；当你于此阶段内给出的牌首次达到两张时，你回复1点体力（快捷键 r）；激将（主公技）：当你需要使用或打出一张【杀】时，你可以令其他蜀势力角色选择是否打出一张【杀】（视为由你使用或打出，出牌阶段按 j 发动）"; }
virtual int aiThreatMod() const { return 2; } // 可给队友补牌/回血
virtual std::string activeSkillKey() const { return "r"; }
virtual std::string activeSkillName() const { return "仁德"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};

// 黄月英：集智（使用非延时锦囊时摸一张牌）+ 奇才（锁定技：使用锦囊牌无距离限制）
class GeneralHuangYueYing : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_JIZHI | SKILL_QICAI | SKILL_FEMALE); }
virtual std::string name() const { return "黄月英"; }
virtual int faction() const { return 2; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("集智"); v.push_back("奇才"); return v; }
virtual std::string desc() const { return "集智：当你使用一张非延时类锦囊牌时，你可以摸一张牌；奇才（锁定技）：你使用锦囊牌无距离限制（【顺手牵羊】【兵粮寸断】不受距离 1 限制）"; }
virtual int aiThreatMod() const { return 4; } // 锦囊过牌，威胁高
virtual void onCardUsed(Player* user, const Card& card, Player* target);
};

// ==================== 技能实现（需要 Game 完整定义） ====================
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
// 若牌堆与弃牌堆总牌数不足 X，按可用张数钳制（避免 drawOneCard 触发空牌堆重建导致重复物理牌）
int availCards = (int)(g->drawPile.size() + g->discardPile.size());
if (X > availCards) X = availCards;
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

// ==================== 工厂函数（GeneralRegistry::Holder 按固定下标调用） ====================
std::unique_ptr<General> createGeneralGuanYu() { return std::unique_ptr<General>(new GeneralGuanYu()); }
std::unique_ptr<General> createGeneralZhangFei() { return std::unique_ptr<General>(new GeneralZhangFei()); }
std::unique_ptr<General> createGeneralZhaoYun() { return std::unique_ptr<General>(new GeneralZhaoYun()); }
std::unique_ptr<General> createGeneralMaChao() { return std::unique_ptr<General>(new GeneralMaChao()); }
std::unique_ptr<General> createGeneralHuangZhong() { return std::unique_ptr<General>(new GeneralHuangZhong()); }
std::unique_ptr<General> createGeneralZhugeLiang() { return std::unique_ptr<General>(new GeneralZhugeLiang()); }
std::unique_ptr<General> createGeneralLiuBei() { return std::unique_ptr<General>(new GeneralLiuBei()); }
std::unique_ptr<General> createGeneralHuangYueYing() { return std::unique_ptr<General>(new GeneralHuangYueYing()); }
