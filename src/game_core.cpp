#include "game.h"
#include "console.h"
#include "ai.h"
#include <cstdlib>
#include <cmath>
#include <set>
using namespace std;

Game::Game() : Game(timeBasedSeed()) {}

Game::Game(std::uint64_t seed)
: p1Owner(new Player("玩家1", GeneralRegistry::get(0)->maxHp(), false, this)),
p2Owner(new Player("电脑", GeneralRegistry::get(0)->maxHp(), true, this)),
p1(p1Owner.get()), p2(p2Owner.get()) {
rng.seed(seed);
currentTurnPlayer = nullptr;
skipDrawPhase = false;
skipPlayPhase = false;
chainLock = false;
turnNo = 0;
mode = ModeRegistry::get(0);
addSeat(p1);
addSeat(p2);
p1->aiDifficulty = defaultAiDifficulty;
p2->aiDifficulty = defaultAiDifficulty;
initDeck();
}

// 快照加载专用轻量构造（v1.2.12）：不创建默认 Player、不调用 initDeck() 构建与洗牌牌堆；
// 仅把无类内默认值的指针/标量/计数初始化为安全零值，随后由 Game::loadSnapshot() 填充完整状态并校验。
Game::Game(SnapshotStagingTag)
: p1(NULL), p2(NULL), currentTurnPlayer(NULL) {
skipDrawPhase = false;
skipPlayPhase = false;
chainLock = false;
turnNo = 0;
mode = ModeRegistry::get(0);
currentDamageSource = NULL;
lordPlayer = NULL;
cardNumTotal = 0;
for (int i = 0; i < CARD_TYPE_COUNT; ++i) cardNum[i] = 0;
}

bool Game::isIdentityMode() const { return mode != NULL && mode->identityMode(); }
bool Game::isMultiPlayerMode() const { return teamMode || isIdentityMode(); }
bool Game::isInOwnPlayPhase(const Player* p) const {
if (p == NULL) return false;
if (currentPhase != PHASE_NONE) return currentPhase == PHASE_PLAY && currentTurnPlayer == p;
return currentTurnPlayer == NULL || currentTurnPlayer == p;
}

// 菜单中的阵营标签：1v1/2v2 显示“我方/敌方”；身份局隐藏身份，不显示阵营标签
string Game::campTag(Player* viewer, Player* q) const {
if (isIdentityMode()) return "";
return sameTeam(viewer, q) ? "（我方）" : "（敌方）";
}

Player* Game::otherPlayer(Player* p) {
if (p == NULL) return NULL;
if (isMultiPlayerMode()) {
Player* e = firstAliveEnemy(p);
if (e != NULL) return e;
}
return (p == p1) ? p2 : p1;
}

// ==================== 队伍 / 座位工具（2v2） ====================
bool Game::sameTeam(const Player* a, const Player* b) const {
if (a == NULL || b == NULL) return false;
if (a == b) return true;
// 身份局：按真实身份判定同/敌方（主公+忠臣同阵营；反贼彼此同阵营；内奸独自为营）
if (isIdentityMode() && a->identity != ID_NONE && b->identity != ID_NONE) {
bool aLordSide = (a->identity == ID_LORD || a->identity == ID_LOYALIST);
bool bLordSide = (b->identity == ID_LORD || b->identity == ID_LOYALIST);
if (aLordSide && bLordSide) return true;
if (a->identity == ID_REBEL && b->identity == ID_REBEL) return true;
return false; // 内奸与任何人（含主公方/反贼）都不是同阵营
}
return a->team == b->team;
}

// ==================== 身份局公开信息 AI：关系判定与站边信念 ====================
// 记录一次“公开可见”的援助/攻击行为对 actor 站边信念的影响：
//   delta > 0 表示援助/保护（桃/急救/仁德/结姻/青囊/无懈保护/护驾激将响应等），delta < 0 表示攻击/妨碍。
// 只有身份局生效；actor 对 target 的行为按 target 的公开身份/立场折算到 actor->lordStance（[-100,100]）：
//   · target 是主公（公开）：delta 直接累加（攻击主公 → 负；救/助主公 → 正）
//   · target 是已公开的反贼（已阵亡揭示，或 lordStance <= -10 已跳反）：攻击 target → actor 加分，援助 target → actor 减分
//   · target 是已公开的主公方（已阵亡忠臣，或 lordStance >= 10 已表忠）：攻击 → actor 减分，援助 → actor 加分
//   · 其他未明身份目标或对自身的行为：不改变 lordStance
void Game::recordPublicAction(Player* actor, Player* target, int delta) {
if (!isIdentityMode() || actor == NULL || target == NULL || actor == target || delta == 0) return;
if (actor->isDead) return;
int weight = 0;
if (target->isLord) weight = 1;
else if (target->isDead) {
if (target->identity == ID_REBEL) weight = -1;
else if (target->identity == ID_LOYALIST) weight = 1;
} else if (target->lordStance <= -10) weight = -1;
else if (target->lordStance >= 10) weight = 1;
if (weight == 0) return;
int change = (weight > 0) ? delta : -delta;
int v = actor->lordStance + change;
if (v > 100) v = 100;
if (v < -100) v = -100;
if (v != actor->lordStance) {
actor->lordStance = v;
invalidateRoleBeliefCache(); // 公开立场变化：所有基于 lordStance 的贝叶斯后验失效
}
}

// 身份局公开信息 AI 的敌意分（v1.3.0 接入精确贝叶斯 3 维身份信念 computeRoleBeliefs）：
// <0 友方（不攻击/愿意给牌与救援），0 身份未明（可攻击但优先级低、不给关键牌），
// >0 敌方（优先攻击、不救援）。非身份局或 omniscientAI=true 时退化为真实阵营（sameTeam → -100 / +100），
// 保证 1v1 / 无限火力 / 2v2（以及显式开启全知的身份局）行为严格不变。
int Game::aiHostility(const Player* self, const Player* other) const {
    if (self == NULL || other == NULL) return 0;
    if (self == other) return -100;
    if (!isIdentityMode() || omniscientAI) return sameTeam(self, other) ? -100 : 100;
    if (other->isDead) return sameTeam(self, other) ? -100 : 100; // 阵亡角色身份公开
    Identity me = self->identity;
    if (self->aiDifficulty == AI_CASUAL) {
        // 休闲 AI：不启用精确贝叶斯槽位消元，只按“主公/自己”粗判，且保证任何存活局面都至少有一名可攻击目标
        // （避免粗规则把全场都当友方导致回合提前终止、互相僵持囤牌的退化）。
        bool otherLord = other->isLord || other == lordPlayer;
        if (otherLord) {
            if (me == ID_REBEL) return 100;
            if (me == ID_RENEGADE) return (aliveSeatCount() >= 3) ? -100 : 100;
            return -100;
        }
        if (me == ID_LORD || me == ID_LOYALIST) return 60; // 主公方休闲 AI：只认主公为友，其余均按敌方处理
        if (me == ID_REBEL) return (other->lordStance <= -10) ? -50 : 100;
        return 100; // 内奸：除保主阶段的主公外均视为可攻击对象
    }
    if (me == ID_NONE) return sameTeam(self, other) ? -100 : 100;
    bool otherLord = other->isLord || other == lordPlayer;
    if (me == ID_LORD || me == ID_LOYALIST) {
        if (otherLord) return -100;
    } else if (me == ID_REBEL) {
        if (otherLord) return 100;
    }
    int otherIdx = -1;
    for (size_t i = 0; i < seatOrder.size(); ++i) {
        if (seatOrder[i] == other) { otherIdx = (int)i; break; }
    }
    if (otherIdx < 0) return 0;
    std::vector<RoleBelief> beliefs = computeRoleBeliefs(self);
    const RoleBelief& b = beliefs[(size_t)otherIdx];
    // 统计剩余存活未知非主公的平均先验与最高敌对概率（防止全员表忠时把唯一剩余反/内也当成友方）
    double sumL = 0.0, sumR = 0.0, sumThreat = 0.0, maxThreat = 0.0;
    int unkCount = 0;
    for (size_t i = 0; i < seatOrder.size(); ++i) {
        const Player* q = seatOrder[i];
        if (q == NULL || q->isDead || q == self || q->isLord || q == lordPlayer) continue;
        sumL += beliefs[i].loyal;
        sumR += beliefs[i].rebel;
        double thr = beliefs[i].rebel + beliefs[i].renegade;
        sumThreat += thr;
        if (thr > maxThreat) maxThreat = thr;
        ++unkCount;
    }
    int stance = other->lordStance;
    if (me == ID_LORD || me == ID_LOYALIST) {
        // 槽位消元证明目标绝不可能是忠臣（如全部忠臣已阵亡，或观察者自己就是唯一忠臣）
        if (b.loyal < 1e-9) {
            if (stance <= -10 || b.rebel >= 0.70) return 100;
            int h = (int)std::lround((b.rebel + 0.55 * b.renegade) * 100.0);
            if (h < 35) h = 35;
            if (h > 100) h = 100;
            return h;
        }
        // 槽位消元证明目标必为忠臣
        if (b.rebel < 1e-9 && b.renegade < 1e-9) return -100;
        double myThreat = b.rebel + b.renegade;
        bool topSuspect = (sumThreat >= 0.5 && myThreat >= maxThreat - 1e-6);
        // 全部反贼已阵亡（仅剩忠臣与内奸）：内奸必在存活非主公中，绝不把最高嫌疑者当友方导致僵局
        if (b.rebel < 1e-9) {
            if (topSuspect) {
                int h = (int)std::lround(b.renegade * 100.0);
                if (h < 40) h = 40;
                if (h > 100) h = 100;
                return h;
            }
            if (stance >= 10 || b.loyal >= 0.60) return -80;
            if (b.renegade > b.loyal + 0.15) {
                int h = (int)std::lround((b.renegade - b.loyal) * 120.0);
                return (h > 100) ? 100 : (h < 20 ? 20 : h);
            }
            return 0;
        }
        if (stance <= -10 || (b.rebel >= 0.65 && b.rebel > b.loyal + 0.35)) return 100;
        if (!topSuspect && (b.loyal >= 0.55 || (stance >= 10 && b.loyal > b.rebel)
            || (b.loyal > b.rebel + 0.15 && stance > 0))) {
            int h = (int)std::lround((b.loyal - b.rebel) * 150.0 + 30.0);
            if (h < 30) h = 30;
            if (h > 100) h = 100;
            return -h;
        }
        double priorDiff = (unkCount > 0) ? (sumR - sumL) / (double)unkCount : 0.0;
        double shift = (b.rebel - b.loyal) - priorDiff;
        if (std::fabs(shift) < 0.04 && stance == 0) return 0;
        if (shift > 0.0) {
            int h = (int)std::lround(shift * 180.0);
            if (h < 10) h = 10;
            if (h > 100) h = 100;
            return h;
        }
        return 0;
    }
    if (me == ID_REBEL) {
        // 槽位消元证明目标绝不可能是反贼（其余反贼均已阵亡）
        if (b.rebel < 1e-9) return 100;
        if (b.loyal < 1e-9 && b.renegade < 1e-9) return -100;
        if (stance <= -10 && b.rebel > b.loyal) {
            int h = (int)std::lround((b.rebel - b.loyal) * 140.0 + 35.0);
            if (h < 50) h = 50;
            if (h > 100) h = 100;
            return -h;
        }
        if (stance >= 10 && b.loyal > b.rebel) return 100;
        if (b.rebel >= 0.62 && b.rebel > b.loyal + 0.25) {
            int h = (int)std::lround((b.rebel - b.loyal) * 120.0);
            if (h < 30) h = 30;
            if (h > 100) h = 100;
            return -h;
        }
        double priorDiff = (unkCount > 0) ? (sumL - sumR) / (double)unkCount : 0.0;
        double shift = (b.loyal - b.rebel) - priorDiff;
        if (std::fabs(shift) < 0.04 && stance == 0) return 0;
        if (shift > 0.0) {
            int h = (int)std::lround(shift * 180.0);
            if (h < 10) h = 10;
            if (h > 100) h = 100;
            return h;
        }
        return 0;
    }
    if (me == ID_RENEGADE) {
        // 内奸贝叶斯控场：观察者已知自身是唯一内奸，故其余存活非主公满足 pRenegade == 0、pLoyal + pRebel == 1！
        // 用精确后验期望统计剩余忠/反期望人数与血量，结合主公血量决定保主 / 压反 / 压忠 / 单挑转攻。
        bool lordAlive = false;
        int aliveOthers = 0;
        int lordHp = 0;
        double expRebels = 0.0, expLoyals = 0.0;
        double expRebelHp = 0.0, expLoyalHp = 0.0;
        for (size_t i = 0; i < seatOrder.size(); ++i) {
            const Player* q = seatOrder[i];
            if (q == NULL || q->isDead || q == self) continue;
            ++aliveOthers;
            if (q->isLord || q == lordPlayer) { lordAlive = true; lordHp = q->hp; continue; }
            expRebels += beliefs[i].rebel;
            expLoyals += beliefs[i].loyal;
            expRebelHp += beliefs[i].rebel * (double)q->hp;
            expLoyalHp += beliefs[i].loyal * (double)q->hp;
        }
        if (otherLord) {
            if (!lordAlive) return 100;
            if (aliveOthers >= 2) return -100; // 尚有第三方：保主（主公濒死出桃相救）
            return 100;                        // 仅剩主公与内奸：全力单挑集火主公
        }
        bool rebelsWiped = (expRebels < 1e-6);
        bool lordSideDominant = rebelsWiped
            || (expRebels < 0.45 && (expLoyals >= 1.5 || (expLoyals >= 0.7 && (double)lordHp + expLoyalHp >= 6.0)));
        bool rebelsStrong = !rebelsWiped
            && ((expRebels > expLoyals + 0.35)
                || (expRebels >= 0.8 && expRebelHp > expLoyalHp + (lordHp <= 2 ? 0.0 : 2.0))
                || (lordHp <= 2 && expRebels >= 0.8 && expRebels >= expLoyals));
        if (b.rebel >= 0.60) return 100; // 高概率反贼：果断压制，防反贼速推主公
        if (b.loyal >= 0.60) {
            if (lordSideDominant) return 100; // 反贼已清或主忠大优：转压忠臣
            return rebelsStrong ? 20 : 100;   // 反贼势大时暂缓打忠臣，留待两败俱伤
        }
        if (lordSideDominant && lordHp > 0) return 20;
        if (rebelsStrong && b.rebel > b.loyal + 0.05) {
            int h = (int)std::lround((b.rebel - b.loyal) * 80.0);
            if (h < 10) h = 10;
            if (h > 60) h = 60;
            return h;
        }
        return 0;
    }
    return sameTeam(self, other) ? -100 : 100;
}

bool Game::aiIsAlly(const Player* self, const Player* other) const {
if (self == NULL || other == NULL) return false;
if (self == other) return true;
return aiHostility(self, other) < 0;
}

bool Game::aiIsFoe(const Player* self, const Player* other) const {
if (self == NULL || other == NULL) return false;
if (self == other) return false;
return !aiIsAlly(self, other);
}

std::vector<Player*> Game::alivePlayers() const {
std::vector<Player*> r;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead) r.push_back(q);
}
return r;
}

// 从 start 开始按座次顺序返回所有存活角色（含 start 自己）
std::vector<Player*> Game::alivePlayersInOrder(Player* start) const {
std::vector<Player*> r;
int n = (int)seatOrder.size();
if (n == 0) return r;
int s = 0;
for (int i = 0; i < n; ++i) if (seatOrder[i] == start) { s = i; break; }
for (int k = 0; k < n; ++k) {
Player* q = seatOrder[(s + k) % n];
if (q != NULL && !q->isDead) r.push_back(q);
}
return r;
}

std::vector<Player*> Game::enemiesOf(Player* p) const {
std::vector<Player*> r;
if (p == NULL) return r;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q != p && aiIsFoe(p, q)) r.push_back(q);
}
return r;
}

std::vector<Player*> Game::alliesOf(Player* p) const {
std::vector<Player*> r;
if (p == NULL) return r;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q != p && aiIsAlly(p, q)) r.push_back(q);
}
return r;
}

Player* Game::firstAliveEnemy(Player* p) const {
std::vector<Player*> e = enemiesOf(p);
return e.empty() ? NULL : e[0];
}

// 顺时针下一位存活角色（【闪电】传递、下家判定用）
Player* Game::nextSeatPlayer(Player* p) const {
int n = (int)seatOrder.size();
if (n == 0 || p == NULL) return NULL;
int idx = 0;
for (int i = 0; i < n; ++i) if (seatOrder[i] == p) { idx = i; break; }
for (int k = 1; k <= n; ++k) {
Player* q = seatOrder[(idx + k) % n];
if (q != NULL && !q->isDead && q != p) return q;
}
return NULL;
}

int Game::aliveTeamCount() const {
bool alive[2] = {false, false};
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q->team >= 0 && q->team < 2) alive[q->team] = true;
}
return (alive[0] ? 1 : 0) + (alive[1] ? 1 : 0);
}

bool Game::teamWiped(int team) const {
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q->team == team) return false;
}
return true;
}

std::string Game::teamName(int team) const { return team == 0 ? "蓝队" : "红队"; }

// 位置显示：座位环 + 以某角色为基准的距离与可杀标记
std::string Game::seatMapText(Player* perspective) const {
std::ostringstream os;
os << "║ 座位环: ";
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (i > 0) os << " → ";
os << "[" << (i + 1) << "号位 " << q->name;
if (teamMode) os << "·" << teamName(q->team);
else if (q->isLord) os << "·主公";
if (q->isDead) os << "(阵亡)";
os << "]";
}
if (!seatOrder.empty()) os << " → 回到 1 号位";
os << endl;
if (perspective != NULL) {
os << "║ 以 " << perspective->name << "（攻击范围 " << attackRange(perspective) << "）为基准: ";
bool first = true;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == perspective || q->isDead) continue;
if (!first) os << "；";
first = false;
int d = distanceBetween(perspective, q);
os << q->seat << "号位 " << q->name << " 距离 " << d
<< (inShaRange(perspective, q) ? "(可杀)" : "(不可及)");
}
os << endl;
}
return os.str();
}

// 阵亡：弃置所有牌（手牌 / 装备区 / 判定区）进入弃牌堆
void Game::handleDeath(Player* dead) {
if (dead == NULL || dead->isDead) return;
dead->isDead = true;
invalidateRoleBeliefCache(); // 阵亡揭示身份：身份槽位与后验概率需重算
cout << "【阵亡】" << dead->name << " 阵亡！其所有牌置入弃牌堆。" << endl;
while (!dead->handCards.empty()) dead->takeHandCardAt(0, true);
std::optional<Card>* slots[4] = { &dead->weapon, &dead->armor, &dead->offMount, &dead->defMount };
const char* labels[4] = { "武器", "防具", "进攻马", "防御马" };
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
Card c = **slots[k];
slots[k]->reset();
dead->consumedByType[(int)c.type]++;
discardPile.push_back(c);
cout << "  " << dead->name << " 的" << labels[k] << cardLabel(c) << "进入弃牌堆。" << endl;
}
while (!dead->judgeArea.empty()) {
Card c = physicalCard(dead->judgeArea.back()); // 国色等虚拟牌离场时还原为实体牌
dead->judgeArea.pop_back();
discardPile.push_back(c);
cout << "  " << dead->name << " 判定区的" << cardLabel(c) << "进入弃牌堆。" << endl;
}
if (teamMode) {
// 【修复】只列阵亡者所属队伍中仍存活的角色（此前误把双方全部存活角色都列出来）
cout << "  " << teamName(dead->team) << " 剩余存活: ";
bool any = false;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q->team == dead->team) {
if (any) cout << "、";
cout << q->name;
any = true;
}
}
if (!any) cout << "无（全队阵亡）";
cout << endl;
}
}

// 记录“某人确定知道某张牌在某人手里”（明牌记忆，带牌主，适配多人）
void Game::noteKnownCard(Player* observer, Player* owner, const Card& c) {
if (observer == NULL || owner == NULL || observer == owner) return;
// 同一张实体牌被多次看到（如五谷丰登后又火攻展示）只记录一次，避免明牌记忆重复计数
for (size_t i = 0; i < observer->knownOppHand.size(); ++i) {
Player* prevOwner = (i < observer->knownOppOwner.size()) ? observer->knownOppOwner[i] : NULL;
if (prevOwner == owner && samePhysicalCard(observer->knownOppHand[i], c)) return;
}
observer->knownOppHand.push_back(c);
observer->knownOppOwner.push_back(owner);
}

// ==================== 状态不变量自检 ====================
// 借鉴 Lean 等强类型/形式化方法的“不变量 + 快速失败”思路：
// 把隐含约束集中写成可执行断言，每次回合结束做一次 O(牌数) 的检查，一旦破坏立即报错终止。
bool Game::validateInvariants(std::string* error) const {
std::string err;
auto fail = [&](const std::string& msg) { if (err.empty()) err = msg; };
// 1) 座位 / 队伍 / 主公唯一性
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* p = seatOrder[i];
if (p == NULL) { fail("seatOrder contains NULL"); continue; }
for (size_t j = 0; j < i; ++j) if (seatOrder[j] == p) fail("duplicate player pointer in seatOrder");
if (p->seat != (int)i + 1) fail("seat number mismatch for " + p->name);
if (!isIdentityMode()) { // 身份局不按固定座位分队（阵营由 identity 决定）
int expectedTeam = (p->seat == 1 || p->seat == 4) ? 0 : 1;
if (p->team != expectedTeam) fail("team mismatch for " + p->name);
}
if ((int)p->identity < (int)ID_NONE || (int)p->identity > (int)ID_RENEGADE)
fail("invalid identity value for " + p->name);
if (p->lordStance < -100 || p->lordStance > 100)
fail("lordStance out of range for " + p->name);
}
if (seatOrder.size() >= 1 && seatOrder[0] != p1) fail("p1 is not seat 1");
if (seatOrder.size() >= 2 && seatOrder[1] != p2) fail("p2 is not seat 2");
int lordCount = 0;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* p = seatOrder[i];
if (p != NULL && p->isLord) ++lordCount;
}
if (lordCount > 1) fail("more than one lord");
if (lordPlayer != NULL && !lordPlayer->isLord) fail("lordPlayer is not marked isLord");
// 2) 物理牌守恒 + 唯一性 + 各区域牌都带合法 uid
int counts[CARD_TYPE_COUNT] = { 0 };
int total = 0;
std::set<int> seenUids;
auto addCard = [&](const Card& c, const std::string& where) {
if (c.uid <= 0) fail("card without uid in " + where);
else if (!seenUids.insert(c.uid).second) fail("duplicate card uid=" + std::to_string(c.uid) + " in " + where);
counts[(int)physicalTypeOf(c)]++;
++total;
};
for (size_t i = 0; i < drawPile.size(); ++i) addCard(drawPile[i], "drawPile");
for (size_t i = 0; i < discardPile.size(); ++i) addCard(discardPile[i], "discardPile");
for (size_t s = 0; s < seatOrder.size(); ++s) {
Player* p = seatOrder[s];
if (p == NULL) continue;
if (p->maxHp < 1) fail("invalid maxHp for " + p->name);
if (!p->isDead && (p->hp < 1 || p->hp > p->maxHp)) {
fail("alive player hp out of range: " + p->name + " " + std::to_string(p->hp) + "/" + std::to_string(p->maxHp));
}
if (p->isDead && p->hp > 0) fail("dead player has positive hp: " + p->name);
// 2b) 手牌账本守恒：gainCard / takeHandCardAt 是唯一入口，故必有
//     totalDrawn + gainedCount - totalUsed == handCards.size()
if (p->totalDrawn < 0 || p->gainedCount < 0 || p->totalUsed < 0)
fail("negative ledger counter for " + p->name);
{
int sumLeft = 0;
for (int t = 0; t < CARD_TYPE_COUNT; ++t) {
if (p->leftByType[t] < 0) fail("negative leftByType for " + p->name);
if (p->consumedByType[t] < 0) fail("negative consumedByType for " + p->name);
sumLeft += p->leftByType[t];
}
// leftByType 按“本角色手牌离手”计数，与 totalUsed 一一对应；
// consumedByType 统计本角色区域内被消耗的牌（可能来自他角色转交，如【国色】放入判定区），
// 只要求非负，不要求小于等于本角色 leftByType。
if (sumLeft != p->totalUsed) fail("ledger: leftByType sum mismatch for " + p->name + ": " + std::to_string(sumLeft)
+ " vs totalUsed " + std::to_string(p->totalUsed));
int expectedHand = p->totalDrawn + p->gainedCount - p->totalUsed;
if (expectedHand != (int)p->handCards.size())
fail("ledger: hand mismatch for " + p->name + ": drawn+gained-used=" + std::to_string(expectedHand)
+ " hand=" + std::to_string(p->handCards.size()));
}
for (size_t i = 0; i < p->handCards.size(); ++i) addCard(p->handCards[i], p->name + ".hand");
if (p->weapon) addCard(*p->weapon, p->name + ".weapon");
if (p->armor) addCard(*p->armor, p->name + ".armor");
if (p->offMount) addCard(*p->offMount, p->name + ".offMount");
if (p->defMount) addCard(*p->defMount, p->name + ".defMount");
for (size_t i = 0; i < p->judgeArea.size(); ++i) addCard(p->judgeArea[i], p->name + ".judgeArea");
}
for (int i = 0; i < CARD_TYPE_COUNT; ++i) {
if (counts[i] != cardNum[i]) {
fail("card count mismatch for type " + std::to_string(i) + ": actual " + std::to_string(counts[i])
+ " expected " + std::to_string(cardNum[i]));
break;
}
}
if (total != cardNumTotal) fail("total physical cards mismatch: actual " + std::to_string(total)
+ " expected " + std::to_string(cardNumTotal));
// 3) 明牌记忆（knownOppHand / knownOppOwner）必须与真实手牌一致：无重复、无过期记录
for (size_t s = 0; s < seatOrder.size(); ++s) {
Player* obs = seatOrder[s];
if (obs == NULL) continue;
if (obs->knownOppHand.size() != obs->knownOppOwner.size()) {
fail("known memory size mismatch for " + obs->name);
continue;
}
for (size_t i = 0; i < obs->knownOppHand.size(); ++i) {
const Card& kc = obs->knownOppHand[i];
Player* owner = obs->knownOppOwner[i];
if (owner == NULL || owner == obs) { fail("invalid known-memory owner for " + obs->name); continue; }
bool inSeats = false;
for (size_t k = 0; k < seatOrder.size(); ++k) if (seatOrder[k] == owner) { inSeats = true; break; }
if (!inSeats) { fail("known-memory owner not in seatOrder for " + obs->name); continue; }
if (owner->isDead) fail("known memory refers to dead owner " + owner->name + " (observer=" + obs->name
+ ", card=" + kc.name + ", uid=" + std::to_string(kc.uid) + ", ownerHand=" + std::to_string(owner->handCards.size())
+ ", obsKnown=" + std::to_string(obs->knownOppHand.size()) + ")");
bool inHand = false;
for (size_t h = 0; h < owner->handCards.size(); ++h) {
if (samePhysicalCard(owner->handCards[h], kc)) { inHand = true; break; }
}
if (!inHand) fail("stale known memory: " + obs->name + " thinks " + owner->name + " holds " + kc.name);
for (size_t j = 0; j < i; ++j) {
if (obs->knownOppOwner[j] == owner && samePhysicalCard(obs->knownOppHand[j], kc)) {
fail("duplicate known memory entry for " + obs->name + " -> " + owner->name);
break;
}
}
}
}
if (!err.empty()) { if (error != NULL) *error = err; return false; }
return true;
}

// 调试/正式流程共用的不变量断言：失败时输出位置原因并立即中止（fail fast），避免带着错误状态继续结算
static void enforceInvariants(const Game* g, const char* where) {
std::string err;
if (g != NULL && !g->validateInvariants(&err)) {
std::string full = std::string("不变量断言失败@") + where + ": " + err;
throw InvariantViolation(full); // 自检程序捕获落盘；普通游戏未捕获即快速失败
}
}

// 装备区在“手牌之后”的顺序编号：0 武器 / 1 防具 / 2 进攻马 / 3 防御马（只计已装备的），未装备返回 -1
int Game::equipZoneIndex(Player* p, int zone) const {
if (p == NULL) return -1;
bool has[4] = { p->hasWeapon(), p->hasArmor(), p->hasOffMount(), p->hasDefMount() };
if (zone < 0 || zone > 3 || !has[zone]) return -1;
int idx = (int)p->handCards.size();
for (int k = 0; k < zone; ++k) if (has[k]) ++idx;
return idx;
}

// ==================== 2v2：建立四个座位与队伍 ====================
void Game::setupTeamSeats() {
if (teamMode) return;
teamMode = true;
deckWithMounts = true;
p1->name = "玩家1";
p1->isAI = forceAllAI;
p2->name = "电脑甲";
p2->isAI = true;
// 3 号位 = 电脑乙（红队），4 号位 = 队友（蓝队，与玩家1 相邻）；队伍由 addSeat 按座位号自动分配
extraOwners.push_back(std::unique_ptr<Player>(new Player("电脑乙", GeneralRegistry::get(0)->maxHp(), true, this)));
extraOwners.push_back(std::unique_ptr<Player>(new Player("队友", GeneralRegistry::get(0)->maxHp(), true, this)));
addSeat(extraOwners[0].get());
addSeat(extraOwners[1].get());
for (size_t i = 0; i < seatOrder.size(); ++i) {
if (seatOrder[i] == NULL) continue;
seatOrder[i]->aiDifficulty = (i < seatDifficultyPreset.size()) ? seatDifficultyPreset[i] : defaultAiDifficulty;
}
initDeck(true);            // 160 张：153 张基础牌 + 官方 7 张坐骑
cout << "\n【2v2 团队战】1 号位 玩家1（蓝队）· 2 号位 电脑甲（红队）· 3 号位 电脑乙（红队）· 4 号位 队友（蓝队）" << endl;
cout << "  牌堆：160 张（军争官方牌表 + 7 张坐骑）；1/4 号位为一队，2/3 号位为一队，一队全灭则另一队获胜。" << endl;
}

// ==================== 身份局：建立 N 个座位与军争牌堆 ====================
void Game::setupIdentitySeats() {
if (!isIdentityMode()) return;
int n = mode->playerCount();
if (n < 3) n = 5;
p1->name = "玩家1";
p1->isAI = forceAllAI;
p2->name = "电脑2";
p2->isAI = true;
while ((int)seatOrder.size() < n) {
string nm = "电脑" + to_string((int)seatOrder.size() + 1);
extraOwners.push_back(std::unique_ptr<Player>(new Player(nm, GeneralRegistry::get(0)->maxHp(), true, this)));
addSeat(extraOwners.back().get());
}
initDeck(true); // 身份局使用军争 160 张牌堆（含官方 7 张坐骑）
for (size_t i = 0; i < seatOrder.size(); ++i) if (seatOrder[i] != NULL) seatOrder[i]->lordStance = 0;
for (size_t i = 0; i < seatOrder.size(); ++i) {
if (seatOrder[i] == NULL) continue;
seatOrder[i]->aiDifficulty = (i < seatDifficultyPreset.size()) ? seatDifficultyPreset[i] : defaultAiDifficulty;
}
invalidateRoleBeliefCache();
cout << "\n【身份局】" << n << " 人身份场：1 号位 玩家1（主公）· 其余为电脑玩家；军争牌堆 160 张（含坐骑）。" << endl;
cout << "  身份配置：标准 " << n << " 人局；主公身份公开，其余身份隐藏，结算时揭示。" << endl;
}

// ==================== 距离系统 ====================
// 登记一个座位（未来多人模式直接调用即可）
void Game::addSeat(Player* p) {
if (p == NULL) return;
seatOrder.push_back(p);
p->seat = (int)seatOrder.size();
// 队伍布局：1、4 号位为 0 队（蓝队），2、3 号位为 1 队（红队）——即“相邻座位同队”；
// 1v1 只有 1、2 号位，结果与旧公式一致
p->team = (p->seat == 1 || p->seat == 4) ? 0 : 1;
}

int Game::seatCount() const { return (int)seatOrder.size(); }

int Game::aliveSeatCount() const {
int n = 0;
for (size_t i = 0; i < seatOrder.size(); ++i) {
if (seatOrder[i] != NULL && !seatOrder[i]->isDead) ++n;
}
return n;
}

Player* Game::seatAt(int idx) const {
if (idx < 0 || idx >= (int)seatOrder.size()) return NULL;
return seatOrder[idx];
}

// 当前攻击范围：默认 1，装备武器后按武器攻击范围（全局 weaponRangeOf）
int Game::attackRange(Player* p) const {
if (p == NULL) return 1;
return weaponRangeOf(p->weaponType());
}

// 座次距离：沿顺时针 / 逆时针两个方向数"存活的角色"，取较小者（阵亡角色不计入距离）
int Game::seatDistance(Player* a, Player* b) const {
if (a == NULL || b == NULL || a == b) return 0;
int n = (int)seatOrder.size();
int ia = -1, ib = -1;
for (int i = 0; i < n; ++i) {
if (seatOrder[i] == a) ia = i;
if (seatOrder[i] == b) ib = i;
}
if (ia < 0 || ib < 0) return 1; // 不在座位表里：按相邻处理
int cw = 0, ccw = 0, i = ia;
do { i = (i + 1) % n; if (!seatOrder[i]->isDead) ++cw; } while (i != ib);
i = ia;
do { i = (i - 1 + n) % n; if (!seatOrder[i]->isDead) ++ccw; } while (i != ib);
int d = (cw < ccw) ? cw : ccw;
return (d <= 0) ? 1 : d;
}

// 实际距离 = 座次距离 + 攻击方修正（武将马术 / 装备）+ 目标方修正（+1 坐骑）+ 模式修正，最小为 1
int Game::distanceBetween(Player* from, Player* to) const {
if (from == NULL || to == NULL || from == to) return 0;
int d = seatDistance(from, to);
if (from->general != NULL) d += from->general->distMod();
d += from->distMod;
d += to->defDistMod;
// 坐骑：进攻马（-1）使“自己到别人的距离 -1”；防御马（+1）使“别人到自己的距离 +1”
if (from->hasOffMount()) d -= 1;
if (to->hasDefMount()) d += 1;
if (mode != NULL) d += mode->distanceBonus();
return (d < 1) ? 1 : d;
}

// 【杀】的合法性：距离 ≤ 攻击范围
int Game::weaponAttackRange(int weaponType) { return weaponRangeOf(weaponType); }

 // 兼容旧接口
bool Game::inShaRange(Player* from, Player* to) const {
return distanceBetween(from, to) <= attackRange(from);
}

// 通用距离判定（range <= 0 表示无距离限制）
bool Game::inCardRange(Player* from, Player* to, int range) const {
if (range <= 0) return true;
return distanceBetween(from, to) <= range;
}

// 锦囊的使用距离（官方规则）：只有【顺手牵羊】【兵粮寸断】限距离 1（数据来自声明式 CARD_META）
int Game::trickUseRange(CardType t) {
return cardMetaOf(t).trickRange;
}

bool Game::trickTargetInRange(Player* from, Player* to, CardType t) const {
// 【黄月英·奇才】锁定技：你使用锦囊牌无距离限制（仅影响原本限距离的锦囊：顺手牵羊 / 兵粮寸断）
if (from != NULL && from->general != NULL && from->general->hasQicai() && trickUseRange(t) > 0) return true;
return inCardRange(from, to, trickUseRange(t));
}

// 距离信息（开局与状态栏打印）
string Game::distanceText() const {
ostringstream os;
os << "  [座位与距离] 座位: ";
for (size_t i = 0; i < seatOrder.size(); ++i) {
if (i > 0) os << " → ";
os << seatOrder[i]->name << "(" << (i + 1) << "号位";
if (teamMode) os << "·" << teamName(seatOrder[i]->team);
os << ")";
}
os << "；";
for (size_t i = 0; i < seatOrder.size(); ++i) {
for (size_t j = i + 1; j < seatOrder.size(); ++j) {
if (i > 0 || j > 1) os << "，";
os << seatOrder[i]->name << " 与 " << seatOrder[j]->name << " 距离 "
<< distanceBetween(seatOrder[i], seatOrder[j]);
}
}
os << "（" << p1->name << " 攻击范围 " << attackRange(p1)
<< "，" << p2->name << " 攻击范围 " << attackRange(p2) << "）";
return os.str();
}

// 每回合【杀】次数上限：模式与武将技能取宽松者（张飞【咆哮】=99）
int Game::shaLimitFor(Player* p) {
int m = (mode != NULL) ? mode->shaLimit() : 1;
int g = (p != NULL && p->general != NULL) ? p->general->shaLimit() : 1;
return max(m, g);
}

string Game::generalSkillText(Player* p) {
if (p == NULL || p->general == NULL) return "";
vector<string> v = p->general->skillNames();
string r;
for (size_t i = 0; i < v.size(); ++i) {
if (i > 0) r += "、";
r += v[i];
}
return r;
}

// 武将接口通知：使用/打出一张牌后回调（预留）
void Game::noteCardUsed(Player* user, const Card& c, Player* target) {
if (user != NULL && user->general != NULL) user->general->onCardUsed(user, c, target);
}

// 开局选将（武将池机制）：从「标将池」随机抽 5 名候选武将，玩家 5 选 1；
// AI 座位从标将池随机选择（排除已被选走的武将，尽量让同一局武将不重复）
void Game::chooseGenerals() {
GeneralPool* pool = GeneralPoolRegistry::standard();
vector<int> candidates = GeneralPoolRegistry::drawFromPool(rng, pool, 5);
vector<int> used;
if (pool != NULL && pool->size() > 0) {
cout << "\n【武将池】本局使用「" << pool->poolName << "」（共 " << pool->size()
<< " 名武将），随机抽取 " << candidates.size() << " 名候选供玩家选择。" << endl;
}
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* pl = seatOrder[k];
if (pl == NULL || pl->isDead) continue;
if (pl->isAI || forceAllAI) {
int pick = -1;
if (pool != NULL && !pool->members.empty()) {
vector<int> avail;
for (size_t i = 0; i < pool->members.size(); ++i) {
int idx = pool->members[i];
bool taken = false;
for (size_t j = 0; j < used.size(); ++j) if (used[j] == idx) taken = true;
if (!taken) avail.push_back(idx);
}
if (avail.empty()) avail = pool->members;
pick = avail[rng.below((int)avail.size())];
} else {
pick = rng.below(GeneralRegistry::count());
}
pl->setGeneral(GeneralRegistry::get(pick));
used.push_back(pick);
cout << "  " << pl->seat << "号位 " << pl->name << " 从「标将池」随机选择了武将【" << pl->generalName() << "】。" << endl;
continue;
}
if (candidates.empty()) { pl->setGeneral(GeneralRegistry::get(0)); continue; }
cout << "\n【武将选择】从「" << (pool != NULL ? pool->poolName : string("标将池"))
<< "」随机抽取的 " << candidates.size() << " 名候选武将中选择 1 名:" << endl;
for (size_t i = 0; i < candidates.size(); ++i) {
General* g = GeneralRegistry::get(candidates[i]);
cout << "  " << (i + 1) << ". " << g->name() << "（体力上限 " << g->maxHp() << "）"
<< g->desc() << endl;
}
cout << "  输入 (1~" << candidates.size() << "): ";
int c = 0; bool eof = false;
if (!menuReadChoice(1, (int)candidates.size(), c, eof)) c = 1;
int pick = candidates[c - 1];
pl->setGeneral(GeneralRegistry::get(pick));
used.push_back(pick);
cout << "  " << pl->name << " 选择了武将【" << pl->generalName() << "】。" << endl;
}
}

// 切换模式（预留接口）
void Game::setMode(GameMode* m) { if (m != NULL) mode = m; }

string Game::modeName() const { return (mode != NULL) ? mode->name() : string("1v1 单挑"); }

// 开局选择模式：有真人玩家时询问，全 AI 对局直接用默认模式
void Game::chooseMode() {
if (modePreset) { cout << "  本局模式：【" << modeName() << "】" << endl; return; }
if ((p1->isAI && p2->isAI) || forceAllAI) { setMode(ModeRegistry::get(0)); return; }
cout << "\n请选择游戏模式:" << endl;
for (int i = 0; i < ModeRegistry::count(); ++i) {
GameMode* m = ModeRegistry::get(i);
cout << "  " << (i + 1) << ". " << m->name() << " —— " << m->desc() << endl;
}
cout << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(1, ModeRegistry::count(), c, eof)) c = 1;
setMode(ModeRegistry::get(c - 1));
cout << "  本局模式：【" << modeName() << "】" << endl;
}

Game::~Game() { seatOrder.clear(); }

 // 玩家对象由 p1Owner / p2Owner 自动释放
void Game::shuffleCards(vector<Card>& cards) {
rng.shuffle(cards); // 固定 Fisher-Yates，跨标准库结果一致
}

void Game::initDeck(bool withMounts) {
deckWithMounts = withMounts;
computeCardCounts(withMounts, cardNum, cardNumTotal);
drawPile.clear();
discardPile.clear();
auto makeDeckCard = [this](const DeckEntry& e) {
Card c(e.type, e.suit, e.point, e.attr);
c.uid = nextCardUid++;
return c;
};
for (int i = 0; i < DECK_SIZE; ++i) drawPile.push_back(makeDeckCard(DECK[i]));
if (withMounts) {
for (int i = 0; i < MOUNT_DECK_SIZE; ++i) drawPile.push_back(makeDeckCard(MOUNT_DECK[i]));
}
shuffleCards(drawPile);
}

// 从牌堆抽一张；牌堆空了自动把弃牌堆洗回牌堆循环使用
Card Game::drawOneCard() {
if (drawPile.empty()) {
if (!discardPile.empty()) {
drawPile.swap(discardPile);
shuffleCards(drawPile);
cout << "\n[牌堆循环] 牌堆已抽空，弃牌堆 " << drawPile.size() << " 张牌洗混后重新组成牌堆。" << endl;
} else {
initDeck(deckWithMounts);
cout << "\n[牌堆循环] 牌堆与弃牌堆均为空，重新生成标准牌堆。" << endl;
}
}
Card c = drawPile.back();
drawPile.pop_back();
return c;
}

// 翻开牌堆顶一张牌作为判定牌，判定后进入弃牌堆（真牌堆）
Card Game::flipJudgeCard() {
Card c = drawOneCard();
discardPile.push_back(c);
return c;
}

// —— 伤害来源守卫 ——
DamageSourceGuard::DamageSourceGuard(Game* game, Player* src) : g(game), prev(game ? game->currentDamageSource : NULL) {
if (g) g->currentDamageSource = src;
}
DamageSourceGuard::~DamageSourceGuard() { if (g) g->currentDamageSource = prev; }

// —— 伤害上下文守卫（来源 + 伤害牌）——
DamageContextGuard::DamageContextGuard(Game* game, Player* src)
: g(game), prevSrc(game ? game->currentDamageSource : NULL),
  prevHas(game ? game->hasDamageCard : false), prevCard(game ? game->currentDamageCard : Card()) {
if (g) {
g->currentDamageSource = src;
g->hasDamageCard = false; // 技能/环境伤害无实体伤害牌
g->currentDamageCard = Card();
}
}
DamageContextGuard::DamageContextGuard(Game* game, Player* src, const Card& dmgCard)
: g(game), prevSrc(game ? game->currentDamageSource : NULL),
  prevHas(game ? game->hasDamageCard : false), prevCard(game ? game->currentDamageCard : Card()) {
if (g) {
g->currentDamageSource = src;
g->hasDamageCard = true;
g->currentDamageCard = dmgCard;
}
}
DamageContextGuard::~DamageContextGuard() {
if (g) {
g->currentDamageSource = prevSrc;
g->hasDamageCard = prevHas;
g->currentDamageCard = prevCard;
}
}

// 统一技能/环境伤害入口：无伤害牌上下文 + 来源守卫；target->takeDamage 内部再触发藤甲/白银狮子/濒死/铁索等
void Game::dealSkillDamage(Player* source, Player* target, int dmg, int elem) {
if (target == NULL || dmg <= 0) return;
DamageContextGuard dcg(this, source);
target->takeDamage(dmg, elem);
}

// 判定结果是否对该判定的“判定者”有利（供【鬼才】AI 与人类提示参考）
bool Game::judgeCardGood(int judgeKind, const Card& c) const {
switch (judgeKind) {
case JUDGE_BAGUA:
case JUDGE_TIEJI: return c.red;                                              // 红色 → 八卦阵生效 / 铁骑不可闪
case JUDGE_GANGLE: return c.suit != 1;                                       // 不为红桃 → 刚烈生效
case JUDGE_LEBU: return c.suit == 1;                                         // 红桃 → 乐不思蜀失效
case JUDGE_BING: return c.suit == 2;                                         // 梅花 → 兵粮寸断失效
case JUDGE_SHANDIAN: return !(c.suit == 0 && c.point >= 2 && c.point <= 9);  // 避开黑桃 2~9
case JUDGE_LUOSHEN: return !c.red;                                           // 黑色 → 洛神获得并继续
default: return c.red;
}
}

// 翻开判定牌：先取牌堆顶一张，随后在“判定牌生效前”依次询问拥有【鬼才】（司马懿）的角色是否打出一张手牌代替之；
// 原判定牌进入弃牌堆；最终判定牌若判定者拥有【天妒】（郭嘉）则可以选择获得（从牌堆顶直接入手，不进弃牌堆）。
Card Game::flipJudgeCardFor(Player* who, int judgeKind) {
Card c = drawOneCard();
// 【司马懿·鬼才】判定牌生效前，可打出一张手牌代替之（从当前回合角色起按行动顺序依次询问）
bool anyGuicai = false;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q != NULL && !q->isDead && q->general != NULL && q->general->isGuicai() && !q->handCards.empty()) {
anyGuicai = true; break;
}
}
if (anyGuicai && who != NULL && judgeKind != JUDGE_GENERIC) {
vector<Player*> order = alivePlayersInOrder(currentTurnPlayer != NULL ? currentTurnPlayer : who);
bool firstPrint = true;
for (size_t oi = 0; oi < order.size(); ++oi) {
Player* s = order[oi];
if (s == NULL || s->isDead || s->general == NULL || !s->general->isGuicai()) continue;
if (s->handCards.empty()) continue;
bool goodForWho = judgeCardGood(judgeKind, c);
bool wantGood = (s == who) || aiIsAlly(s, who);
bool satisfied = (goodForWho == wantGood);
bool doReplace = false;
int chosen = -1;
if (s->isAI) {
if (!satisfied) {
int bestVal = 100000;
for (size_t i = 0; i < s->handCards.size(); ++i) {
const Card& hc = s->handCards[i];
if (judgeCardGood(judgeKind, hc) != wantGood) continue;
int v = aiKeepValue(s, hc.type);
if (v < bestVal) { bestVal = v; chosen = (int)i; }
}
// 不轻易用高价值牌（桃/闪等）：普通判定只接受保留价值 <= 70 的牌，闪电（3 点伤害）放宽到 90
int limit = (judgeKind == JUDGE_SHANDIAN) ? 90 : 70;
if (chosen != -1 && bestVal <= limit) doReplace = true;
else chosen = -1;
}
if (firstPrint) {
cout << "  【鬼才】AI 评估判定牌 " << cardLabel(c) << "（当前结果对 " << who->name
<< (goodForWho ? "有利" : "不利") << "）。" << endl;
firstPrint = false;
}
if (doReplace) {
cout << "AI 决策(鬼才)：" << s->name << " 打出手牌 " << cardLabel(s->handCards[chosen])
<< " 代替判定牌 " << cardLabel(c) << "。" << endl;
} else {
cout << "AI 决策(鬼才)：" << s->name << " 保留手牌，不改判。" << endl;
}
} else {
// 玩家：不强制、不替玩家决策，每次判定都会询问
string hint = (judgeKind == JUDGE_LEBU) ? "（红桃使其失效）"
: (judgeKind == JUDGE_BING) ? "（梅花使其失效）"
: (judgeKind == JUDGE_SHANDIAN) ? "（黑桃 2~9 会被劈中）"
: (judgeKind == JUDGE_GANGLE) ? "（红桃可使刚烈无效）"
: (judgeKind == JUDGE_BAGUA) ? "（红色使八卦阵生效）"
: (judgeKind == JUDGE_TIEJI) ? "（红色使铁骑生效）"
: (judgeKind == JUDGE_LUOSHEN) ? "（黑色使洛神继续并获得）" : "";
bool yes = confirm(s, "是否发动【鬼才】打出一张手牌代替 " + who->name + " 的判定牌 "
+ cardLabel(c) + hint + "?");
if (yes) {
vector<int> all;
for (size_t i = 0; i < s->handCards.size(); ++i) all.push_back((int)i);
int pick = playerPickHandCard(s, all, "  【鬼才】请选择要代替判定的手牌:", true);
if (pick == -1) cout << "  取消改判。" << endl;
else { chosen = pick; doReplace = true; }
}
}
if (doReplace && chosen >= 0 && chosen < (int)s->handCards.size()) {
Card old = c;
Card used = s->takeHandCardAt(chosen, false); // 离开手牌，作为新的判定牌
discardPile.push_back(old);                   // 原判定牌进入弃牌堆
cout << "  " << s->name << " 发动【鬼才】，打出 " << cardLabel(used) << " 代替判定牌（原判定牌 "
<< cardLabel(old) << " 进入弃牌堆）。" << endl;
c = used;
}
}
}
if (who != NULL && !who->isDead && who->general != NULL && who->general->hasTiandu()) {
bool take = false;
if (who->isAI) {
take = true;
} else {
take = confirm(who, "是否发动【天妒】获得这张判定牌 " + cardLabel(c) + "?");
}
if (take) {
who->gainCard(c, true); // 判定牌来自牌堆顶
cout << "  " << who->name << " 发动【天妒】，获得判定牌 " << cardLabel(c) << "。" << endl;
return c;
}
}
discardPile.push_back(c);
return c;
}

// 开局发牌：先手3张，后手4张（原代码开局无人发牌，手牌为0）
void Game::dealInitial() {
if (isIdentityMode()) {
cout << "\n【开局发牌】身份局（" << seatOrder.size() << " 人）：" << endl;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* pl = seatOrder[i];
if (pl == NULL || pl->isDead) continue;
int n = (mode != NULL) ? mode->initialHandForSeat(pl->seat) : 4;
cout << "  " << pl->seat << "号位 " << pl->name << (pl->isLord ? "（主公）" : "") << " " << n << " 张" << endl;
pl->draw(n);
}
return;
}
if (teamMode) {
cout << "\n【开局发牌】2v2 团队战：" << endl;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* pl = seatOrder[i];
if (pl == NULL || pl->isDead) continue;
int n = (mode != NULL) ? mode->initialHandForSeat(pl->seat) : 4;
cout << "  " << pl->seat << "号位 " << pl->name << "（" << teamName(pl->team) << "）" << n << " 张" << endl;
pl->draw(n);
}
return;
}
int firstN = (mode != NULL) ? mode->initialHand(true) : 3;
int secondN = (mode != NULL) ? mode->initialHand(false) : 4;
cout << "\n【开局发牌】先手 " << p1->name << " " << firstN << " 张，后手 " << p2->name
<< " " << secondN << " 张。" << endl;
p1->draw(firstN);
p2->draw(secondN);
}

Player* Game::run() {
cout << "\n╔══════════════════════════════════════════════════════════════╗" << endl;
cout << "║   三国杀 · 极简版  （军争篇官方牌堆 · 标将池随机 5 选 1）     ║" << endl;
cout << "║   1v1 单挑：153 张（不含坐骑）   2v2 团队战：160 张（含坐骑）   ║" << endl;
cout << "╚══════════════════════════════════════════════════════════════╝" << endl;
chooseMode();
if (mode != NULL && mode->teamMode()) setupTeamSeats();
else if (isIdentityMode()) setupIdentitySeats();
chooseGenerals();
if (isIdentityMode()) assignIdentities(seatCount(), 1); // 1 号位主公（身份分配在选将之后，主公体力上限+1）
if (mode != NULL) mode->onGameStart(this);
dealInitial();
enforceInvariants(this, "dealInitial");
cout << distanceText() << endl;
loopIdx = 0;
loopRounds = 0;
turnNo = 0;
return runLoop();
}

// 主循环（可恢复）：从 loopIdx / loopRounds 继续；快照恢复后直接调用即可逐字节复现后续对局
Player* Game::runLoop() {
Player* winner = NULL;
int n = seatCount();
int guard = 0;
while (guard++ < 100000) {
if (loopIdx == 0) {
++loopRounds;
turnNo = loopRounds;
cout << "\n════════════════════════════════════════════════" << endl;
cout << "               第 " << turnNo << " 回合" << endl;
cout << "════════════════════════════════════════════════" << endl;
}
Player* cur = seatAt(loopIdx);
loopIdx = (loopIdx + 1) % (n > 0 ? n : 1);
if (cur == NULL || cur->isDead) {
if (alivePlayers().empty()) break;
continue;
}
Player* opp = firstAliveEnemy(cur);
if (opp == NULL) {
if (mode != NULL && mode->isGameOver(this)) { winner = mode->pickWinner(this); break; }
opp = nextSeatPlayer(cur); // 对局尚未结束时绝不非法跳过存活角色回合（防公开信念暂误判全员友方导致僵局）
if (opp == NULL) continue;
}
startTurn(cur, opp);
enforceInvariants(this, "startTurn");
if (mode != NULL && mode->isGameOver(this)) { winner = mode->pickWinner(this); break; }
if (turnBoundaryHook) turnBoundaryHook(*this); // 完整回合边界（对局继续）
}
enforceInvariants(this, "runEnd");
if (mode != NULL) mode->onGameEnd(this, winner);
// 一方阵亡后不立刻结束运行：先结算并标出胜者，再由玩家决定是否再来一局
showGameSummary(winner, loopRounds);
return winner;
}

// ==================== 本局结算面板 ====================
void Game::showGameSummary(Player* winner, int turns) {
if (isIdentityMode()) {
int iw = identityWinner();
cout << "\n╔═══════════════════════ 本 局 结 算 ═══════════════════════╗" << endl;
cout << "║  模式: " << modeName() << "    回合数: " << turns << endl;
cout << "╟───────────────────────────────────────────────────────────╢" << endl;
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* pl = seatOrder[k];
bool win = false;
if (iw == IDW_LORD_SIDE) win = (pl->identity == ID_LORD || pl->identity == ID_LOYALIST);
else if (iw == IDW_REBELS) win = (pl->identity == ID_REBEL);
else if (iw == IDW_RENEGADE) win = (pl->identity == ID_RENEGADE);
cout << "║  " << (win ? "★ " : "  ") << pl->seat << "号位 " << pl->name
<< "（" << pl->generalName() << "·" << identityName(pl->identity) << "）"
<< (win ? "胜者" : "败者") << (pl->isDead ? "（已阵亡）" : "") << endl;
cout << "║     体力 " << pl->hp << "/" << pl->maxHp << " " << hpBar(max(0, pl->hp), pl->maxHp)
<< "   剩余手牌 " << pl->handCards.size() << " 张" << endl;
cout << "║     累计摸牌 " << pl->totalDrawn << " 张  累计离手/使用 " << pl->totalUsed
<< " 张  额外获得 " << pl->gainedCount << " 张" << endl;
}
cout << "╟───────────────────────────────────────────────────────────╢" << endl;
if (iw == IDW_LORD_SIDE) cout << "║  ★ 主公与忠臣阵营获胜！★" << endl;
else if (iw == IDW_REBELS) cout << "║  ★ 反贼阵营获胜！★" << endl;
else if (iw == IDW_RENEGADE) cout << "║  ★ 内奸获胜！★" << endl;
else cout << "║  ★ 平局 ★" << endl;
cout << "╚═══════════════════════════════════════════════════════════╝" << endl;
return;
}
cout << "\n╔═══════════════════════ 本 局 结 算 ═══════════════════════╗" << endl;
cout << "║  模式: " << modeName() << "    回合数: " << turns << endl;
cout << "╟───────────────────────────────────────────────────────────╢" << endl;
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* pl = seatOrder[k];
bool win = (winner != NULL && (pl == winner || (teamMode && sameTeam(pl, winner))));
cout << "║  " << (win ? "★ " : "  ") << pl->seat << "号位 " << pl->name << "（" << pl->generalName() << "）";
if (teamMode) cout << "·" << teamName(pl->team);
cout << "  " << (win ? "胜者" : "败者") << (pl->isDead ? "（已阵亡）" : "") << endl;
cout << "║     体力 " << pl->hp << "/" << pl->maxHp << " " << hpBar(max(0, pl->hp), pl->maxHp)
<< "   剩余手牌 " << pl->handCards.size() << " 张" << endl;
cout << "║     累计摸牌 " << pl->totalDrawn << " 张  累计离手/使用 " << pl->totalUsed
<< " 张  额外获得 " << pl->gainedCount << " 张" << endl;
}
cout << "╟───────────────────────────────────────────────────────────╢" << endl;
if (winner != NULL) {
if (teamMode) {
cout << "║  ★ " << teamName(winner->team) << " 获得胜利！（" << winner->name << " 等）★" << endl;
} else {
cout << "║  ★ " << winner->name << " 获得胜利！★" << endl;
}
} else {
cout << "║  ★ 平局 ★" << endl;
}
cout << "╚═══════════════════════════════════════════════════════════╝" << endl;
}
