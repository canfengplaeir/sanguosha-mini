#include "game.h"
#include "console.h"
#include "ai.h"
#include "controller.h"
using namespace std;

// ==================== 濒死结算 ====================
// ==================== 急救 / 救援辅助 ====================
// 是否拥有红色牌：官方 FAQ 允许华佗用装备区里的红色装备牌发动【急救】
bool Game::hasRedHandCard(Player* p) const {
if (p == NULL) return false;
for (size_t i = 0; i < p->handCards.size(); ++i) if (p->handCards[i].red) return true;
if (p->weapon && p->weapon->red) return true;
if (p->armor && p->armor->red) return true;
if (p->offMount && p->offMount->red) return true;
if (p->defMount && p->defMount->red) return true;
return false;
}

// 华佗【急救】：你的回合外，你可以将一张红色牌（手牌或装备区）当【桃】使用
static bool canUseJijiu(Game* g, Player* p) {
if (g == NULL || p == NULL || p->isDead || p->general == NULL || !p->general->isJijiu()) return false;
if (g->currentTurnPlayer == p) return false; // 只有回合外才能发动
return g->hasRedHandCard(p);
}

// AI 挑一张用于【急救】的红色牌（手牌或装备区）：保留价值最低者；返回统一 r 编号（接 takeOwnCardAt）
int Game::pickJijiuRedCard(Player* p) {
if (p == NULL) return -1;
int best = -1, bestVal = 1000;
for (size_t i = 0; i < p->handCards.size(); ++i) {
if (!p->handCards[i].red) continue;
int v = aiKeepValue(p, p->handCards[i].type);
if (v < bestVal) { bestVal = v; best = (int)i; }
}
int hs = (int)p->handCards.size();
std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
int r = hs;
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if ((**slots[k]).red) {
int v = aiKeepValue(p, (**slots[k]).type);
if (v < bestVal) { bestVal = v; best = r; }
}
++r;
}
return best;
}

// 玩家选择一张自己的红色牌（手牌或装备区）用于【急救】：返回统一 r 编号（接 takeOwnCardAt）
static int playerPickRedOwnCard(Player* p, const string& title) {
if (p == NULL) return -1;
const char* eqName[4] = { "武器", "防具", "进攻马", "防御马" };
std::optional<Card>* slots[4] = { &p->weapon, &p->armor, &p->offMount, &p->defMount };
vector<int> rs;
vector<string> labels;
for (size_t i = 0; i < p->handCards.size(); ++i) {
if (!p->handCards[i].red) continue;
rs.push_back((int)i);
labels.push_back(cardLabel(p->handCards[i]));
}
int hs = (int)p->handCards.size();
int r = hs;
for (int k = 0; k < 4; ++k) {
if (!slots[k]->has_value()) continue;
if ((**slots[k]).red) {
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

// 孙权主公技【救援】：其他吴势力角色对濒死的孙权使用【桃】时，额外回复1点体力
int Game::rescueHealAmount(Player* rescuer, Player* dying) const {
int gain = 1;
if (dying != NULL && rescuer != NULL && rescuer != dying && hasJiuyuanActive(dying)
&& rescuer->general != NULL && rescuer->general->faction() == 3) {
gain = 2;
}
return gain;
}

void Game::resolveDyingState(Player* dyingPlayer) {
if (dyingPlayer == NULL || dyingPlayer->isDead) return;
cout << "\n【濒死状态】" << dyingPlayer->name << " 体力值为 " << dyingPlayer->hp
<< "，进入濒死结算！" << endl;
Player* dyingOther = otherPlayer(dyingPlayer);
if (dyingPlayer->general != NULL && dyingPlayer->general->onDying(dyingPlayer, dyingOther)) {
cout << "  [" << dyingPlayer->generalName() << "] 技能接管了濒死结算。" << endl;
if (dyingPlayer->hp > 0) return;
}
cout << ">> 开始按座次顺序求桃救援..." << endl;
// 官方规则：从当前回合角色开始，按逆时针（座次）顺序依次询问所有存活角色；
// 轮到濒死角色本人时可用【桃】【酒】或【急救】（回合外红牌当桃）自救，轮到其他角色时可用【桃】或【急救】救援。
vector<Player*> order = alivePlayersInOrder(currentTurnPlayer != NULL ? currentTurnPlayer : dyingPlayer);
bool rescuedBySelf = false;
for (size_t i = 0; i < order.size() && dyingPlayer->hp <= 0; ++i) {
Player* actor = order[i];
if (actor == NULL || actor->isDead) continue;
if (actor == dyingPlayer) {
while (dyingPlayer->hp <= 0) {
bool used = false;
if (dyingPlayer->isAI) {
if (dyingPlayer->findCard(CARD_TAO) != -1) {
cout << "AI " << dyingPlayer->name << " 使用【桃】自救。" << endl;
dyingPlayer->removeCard(CARD_TAO);
dyingPlayer->hp = min(dyingPlayer->hp + 1, dyingPlayer->maxHp);
used = true;
} else if (dyingPlayer->findCard(CARD_JIU) != -1) {
cout << "AI " << dyingPlayer->name << " 使用【酒】自救。" << endl;
dyingPlayer->removeCard(CARD_JIU);
dyingPlayer->hp = min(dyingPlayer->hp + 1, dyingPlayer->maxHp);
used = true;
} else if (canUseJijiu(this, dyingPlayer)) {
// 【华佗·急救】回合外可用红色牌（手牌或装备区）当【桃】自救
int ri = pickJijiuRedCard(dyingPlayer);
if (ri >= 0) {
Card rc = takeOwnCardAt(dyingPlayer, ri, true);
dyingPlayer->hp = min(dyingPlayer->hp + 1, dyingPlayer->maxHp);
cout << "AI " << dyingPlayer->name << " 发动【急救】，将" << cardLabel(rc) << "当【桃】使用自救。" << endl;
used = true;
}
}
} else {
bool jj = canUseJijiu(this, dyingPlayer);
if (dyingPlayer->findCard(CARD_TAO) == -1 && dyingPlayer->findCard(CARD_JIU) == -1 && !jj) {
cout << "  " << dyingPlayer->name << " 手中没有【桃】和【酒】，无法自救。" << endl;
break;
}
dyingPlayer->showHandCards();
if (jj) cout << "  1. 使用【桃】自救  2. 使用【酒】自救  3. 发动【急救】将一张红色牌（手牌或装备区）当【桃】自救  0. 放弃自救" << endl;
else cout << "  1. 使用【桃】自救  2. 使用【酒】自救  0. 放弃自救" << endl;
cout << "  输入: ";
int choice = 0; bool eofD = false;
if (!menuReadChoice(0, jj ? 3 : 2, choice, eofD)) break; // 输错原地重试，只有 EOF 才视为放弃
if (choice == 1) {
int ti = playerPickTypeCard(dyingPlayer, CARD_TAO, "  请选择要使用的【桃】:", true);
if (ti != -1) {
dyingPlayer->takeHandCardAt(ti, true);
dyingPlayer->hp = min(dyingPlayer->hp + 1, dyingPlayer->maxHp);
used = true;
} else cout << "  没有【桃】或已取消。" << endl;
} else if (choice == 2) {
int ji = playerPickTypeCard(dyingPlayer, CARD_JIU, "  请选择要使用的【酒】:", true);
if (ji != -1) {
dyingPlayer->takeHandCardAt(ji, true);
dyingPlayer->hp = min(dyingPlayer->hp + 1, dyingPlayer->maxHp);
used = true;
} else cout << "  没有【酒】或已取消。" << endl;
} else if (choice == 3 && jj) {
int ci = playerPickRedOwnCard(dyingPlayer, "  请选择一张红色牌当【桃】使用（【急救】）:");
if (ci != -1) {
Card rc = takeOwnCardAt(dyingPlayer, ci, true);
dyingPlayer->hp = min(dyingPlayer->hp + 1, dyingPlayer->maxHp);
used = true;
cout << "  " << dyingPlayer->name << " 发动【急救】，将" << cardLabel(rc) << "当【桃】使用。" << endl;
} else cout << "  取消自救。" << endl;
} else {
break; // choice==0 放弃自救
}
}
if (!used) break;
}
if (dyingPlayer->hp > 0) rescuedBySelf = true;
continue;
}
Player* other = actor;
bool hasTao = other->findCard(CARD_TAO) != -1;
bool canJj = canUseJijiu(this, other);
if (!hasTao && !canJj) {
if (!other->isAI) cout << "  " << other->name << " 手中没有【桃】，无法救援。" << endl;
else cout << "  AI " << other->name << " 手中没有【桃】。" << endl;
continue;
}
if (other->isAI) {
if (aiIsAlly(other, dyingPlayer)) {
while (dyingPlayer->hp <= 0) {
int gain = rescueHealAmount(other, dyingPlayer);
if (other->findCard(CARD_TAO) != -1) {
other->removeCard(CARD_TAO);
dyingPlayer->hp = min(dyingPlayer->hp + gain, dyingPlayer->maxHp);
recordPublicAction(other, dyingPlayer, 10); // 公开救援 → 站边偏向被救者
cout << "  AI " << other->name << " 用【桃】救援 " << dyingPlayer->name
<< "（回复 " << gain << " 点，濒死者体力 " << dyingPlayer->hp << "）。" << endl;
} else if (canUseJijiu(this, other)) {
int ri = pickJijiuRedCard(other);
if (ri < 0) break;
Card rc = takeOwnCardAt(other, ri, true);
dyingPlayer->hp = min(dyingPlayer->hp + gain, dyingPlayer->maxHp);
recordPublicAction(other, dyingPlayer, 10);
cout << "  AI " << other->name << " 发动【急救】，将" << cardLabel(rc) << "当【桃】救援 "
<< dyingPlayer->name << "（回复 " << gain << " 点，濒死者体力 " << dyingPlayer->hp << "）。" << endl;
} else break;
}
} else {
// AI 与濒死者非友方（含身份未明）时，不会用【桃】救援
cout << "  AI " << other->name << " 选择不用【桃】救援 " << dyingPlayer->name << "。" << endl;
}
} else {
while (dyingPlayer->hp <= 0 && (other->findCard(CARD_TAO) != -1 || canUseJijiu(this, other))) {
int before = dyingPlayer->hp;
askForHelp(other, dyingPlayer);
if (dyingPlayer->hp == before) break; // 玩家放弃
}
}
}
if (dyingPlayer->hp > 0) cout << dyingPlayer->name << (rescuedBySelf ? " 成功自救！" : " 被成功救援！") << endl;
else handleDeath(dyingPlayer);
}

void Game::askForHelp(Player* rescuer, Player* dyingPlayer) {
bool canJj = canUseJijiu(this, rescuer);
if (rescuer->findCard(CARD_TAO) == -1 && !canJj) return;
if (rescuer->isAI) {
if (aiIsAlly(rescuer, dyingPlayer)) {
int gain = rescueHealAmount(rescuer, dyingPlayer);
if (rescuer->findCard(CARD_TAO) != -1) {
rescuer->removeCard(CARD_TAO);
dyingPlayer->hp = min(dyingPlayer->hp + gain, dyingPlayer->maxHp);
recordPublicAction(rescuer, dyingPlayer, 10);
cout << "  AI " << rescuer->name << " 用【桃】救援 " << dyingPlayer->name << "（回复 " << gain << " 点）。" << endl;
return;
}
if (canJj) {
int ri = pickJijiuRedCard(rescuer);
if (ri >= 0) {
Card rc = takeOwnCardAt(rescuer, ri, true);
dyingPlayer->hp = min(dyingPlayer->hp + gain, dyingPlayer->maxHp);
recordPublicAction(rescuer, dyingPlayer, 10);
cout << "  AI " << rescuer->name << " 发动【急救】，将" << cardLabel(rc) << "当【桃】救援 " << dyingPlayer->name
<< "（回复 " << gain << " 点）。" << endl;
return;
}
}
}
// 非友方（含身份未明）：AI 不会花【桃】救
cout << "  AI " << rescuer->name << " 选择不用【桃】救援 " << dyingPlayer->name << "。" << endl;
return;
} else {
rescuer->showHandCards();
cout << "  " << rescuer->name << " 是否救援 " << dyingPlayer->name << "?" << endl;
cout << "    1. 使用【桃】救援" << endl;
if (canJj) cout << "    2. 发动【急救】将一张红色牌（手牌或装备区）当【桃】使用" << endl;
cout << "    0. 不救援" << endl;
cout << "   输入: ";
int choice = 0; bool eofH = false;
if (!menuReadChoice(0, canJj ? 2 : 1, choice, eofH)) return; // 输错原地重试
if (choice == 1) {
if (rescuer->findCard(CARD_TAO) == -1) { cout << "  没有【桃】。" << endl; return; }
int ti = playerPickTypeCard(rescuer, CARD_TAO, "  请选择用于救援的【桃】:", true);
if (ti == -1) {
cout << "  取消救援。" << endl;
return;
}
rescuer->takeHandCardAt(ti, true);
int gain = rescueHealAmount(rescuer, dyingPlayer);
dyingPlayer->hp = min(dyingPlayer->hp + gain, dyingPlayer->maxHp);
recordPublicAction(rescuer, dyingPlayer, 10);
} else if (choice == 2 && canJj) {
int ci = playerPickRedOwnCard(rescuer, "  请选择一张红色牌当【桃】使用（【急救】）:");
if (ci == -1) {
cout << "  取消救援。" << endl;
return;
}
Card rc = takeOwnCardAt(rescuer, ci, true);
int gain = rescueHealAmount(rescuer, dyingPlayer);
dyingPlayer->hp = min(dyingPlayer->hp + gain, dyingPlayer->maxHp);
recordPublicAction(rescuer, dyingPlayer, 10);
cout << "  " << rescuer->name << " 发动【急救】，将" << cardLabel(rc) << "当【桃】使用。" << endl;
}
}
}

// RAII 阶段守卫：确保 startTurn 任意提前返回路径都会将 currentPhase 恢复为 PHASE_NONE
struct TurnPhaseGuard {
Game* g;
explicit TurnPhaseGuard(Game* game) : g(game) {}
~TurnPhaseGuard() { if (g != NULL) g->currentPhase = PHASE_NONE; }
};

void Game::startTurn(Player* current, Player* opponent) {
TurnPhaseGuard phaseGuard(this);
currentTurnPlayer = current;
currentPhase = PHASE_PREPARE;
if (opponent == NULL) opponent = firstAliveEnemy(current);
skipDrawPhase = false;
skipPlayPhase = false;
cout << "\n┌──────────────────── " << current->name << " 的回合 ────────────────────┐" << endl;
cout << "│ 武将 " << current->generalName() << "   体力 " << current->hp << "/" << current->maxHp
<< " " << hpBar(current->hp, current->maxHp)
<< "   手牌 " << current->handCards.size() << " 张   攻击范围 " << attackRange(current)
<< "   距离 " << distanceBetween(current, opponent) << endl;
cout << "│ 本回合可用【杀】: ";
if (current->weaponType() == CARD_ZHUGE_LIANNU) cout << "不限（诸葛连弩）";
else cout << current->shaUsedCount << "/" << shaLimitFor(current);
cout << "   弃牌上限(体力): " << (max(1, current->hp) + (mode != NULL ? mode->handLimitBonus() : 0)) << endl;
cout << "└───────────────────────────────────────────────────────────┘" << endl;
if (current->general != NULL) current->general->onTurnStart(current, opponent);
current->hasUsedJiu = false;
current->isJiuActive = false;
current->shaUsedCount = 0;
current->zhihengUsed = false; // 【孙权·制衡】每回合限一次
current->luoyiActive = false; // 【许褚·裸衣】每回合重置（本回合结束也会清理）
// ===== 第五批武将：每回合状态重置 =====
current->usedShaThisTurn = false; // 【吕蒙·克己】
current->rendenGiven = 0; current->rendenHealed = false; // 【刘备·仁德】
current->jieyinUsed = false;      // 【孙尚香·结姻】
current->qingnangUsed = false;    // 【华佗·青囊】
current->lijianUsed = false;      // 【貂蝉·离间】
current->fanjianUsed = false;     // 【周瑜·反间】
current->jijiangTried = false;    // 【刘备·激将】AI 每回合只尝试一次
current->aiTriedMask = 0;         // AI 主动技能每回合各尝试一次
currentPhase = PHASE_JUDGE;
judgePhase(current, opponent);
// [修复3] 判定阶段闪电致死（含铁索传导令身份局主公阵亡）时，立即结束回合
if (current->isDead || (isIdentityMode() && mode != NULL && mode->isGameOver(this))) {
cout << "<< " << current->name << " 的回合终止。" << endl;
return;
}
currentPhase = PHASE_DRAW;
if (!skipDrawPhase) {
if (current->general != NULL && current->general->onDrawPhase(current, opponent)) {
cout << "  [" << current->generalName() << "] 技能接管了摸牌阶段。" << endl;
} else {
int drawN = (mode != NULL) ? mode->drawCount() : 2;
if (current->general != NULL && current->general->isYongsi()) {
int fx = aliveFactionCount();
drawN += fx;
cout << "  【庸肆】锁定技：场上存活势力数 " << fx << "，" << current->name
<< " 摸牌阶段额外摸 " << fx << " 张牌（共摸 " << drawN << " 张）。" << endl;
}
current->draw(drawN);
}
} else cout << current->name << " 的摸牌阶段被跳过！" << endl;
currentPhase = PHASE_PLAY;
if (!skipPlayPhase) {
if (current->general != NULL && current->general->onPlayPhase(current, opponent)) {
cout << "  [" << current->generalName() << "] 技能接管了出牌阶段。" << endl;
} else {
Player* oppRef = opponent;
controllerFor(current).runPlayPhase(*this, current, oppRef);
}
} else cout << current->name << " 的出牌阶段被跳过！" << endl;
// 身份局：出牌阶段中主公阵亡（胜负已分）→ 立即终止后续流程
if (isIdentityMode() && mode != NULL && mode->isGameOver(this)) {
cout << "<< 【身份局】胜负已分，回合结束。" << endl;
return;
}
// [修复3] 出牌阶段中一方死亡，终止回合后续流程
if (current->isDead || firstAliveEnemy(current) == NULL) {
cout << "<< " << current->name << " 的回合提前终止。" << endl;
return;
}
currentPhase = PHASE_DISCARD;
discardPhase(current);
// ==================== 结束阶段开始时（貂蝉【闭月】等）====================
currentPhase = PHASE_END;
if (!current->isDead && current->general != NULL) current->general->onEndPhase(current, opponent);
// ==================== 回合结束阶段清理 ====================
cout << "\n[回合结束阶段] " << current->name << " 清理回合状态..." << endl;
current->hasUsedJiu = false;
current->isJiuActive = false;
current->luoyiActive = false; // 官方标准版：许褚【裸衣】只持续到本回合结束
current->shaUsedCount = 0;
skipDrawPhase = false;
skipPlayPhase = false;
cout << "<< " << current->name << " 的回合结束。" << endl;
}

// 【官方 FAQ】为【闪电】找传递目标：从 current 的下一位起沿座次找第一个“存活且判定区没有【闪电】”的角色；
// 若所有其他存活角色的判定区都已有【闪电】，则绕回 current 自己（此时 current 刚移出本张闪电，本回合不再重复判定）。
static Player* findShandianReceiver(Game* g, Player* current) {
int n = (int)g->seatOrder.size();
int idx = -1;
for (int i = 0; i < n; ++i) if (g->seatOrder[i] == current) { idx = i; break; }
if (idx < 0) return NULL;
for (int k = 1; k <= n; ++k) {
Player* q = g->seatOrder[(idx + k) % n];
if (q == NULL || q->isDead) continue;
if (!q->hasJudgeCard(CARD_SHANDIAN)) return q;
}
return NULL;
}

// ==================== 判定阶段 ====================
void Game::judgePhase(Player* current, Player* opponent) {
(void)opponent;
if (current->judgeArea.empty()) return;
cout << "\n[判定阶段] " << current->name << " 开始判定..." << endl;
for (int i = (int)current->judgeArea.size() - 1; i >= 0; --i) {
Card judgeCard = current->judgeArea[i]; // 判定区存储的是实体牌
cout << "  正在判定: " << cardLabel(judgeCard) << endl;
if (resolveWuxie(current, judgeCard.type)) {
cout << "  延时锦囊被无懈！" << endl;
current->judgeArea.erase(current->judgeArea.begin() + i);
if (judgeCard.type == CARD_SHANDIAN) {
Player* recv = findShandianReceiver(this, current);
if (recv != NULL) {
cout << "  【闪电】被抵消，直接传递给 " << recv->name << " 的判定区！" << endl;
recv->judgeArea.push_back(judgeCard); // 实体【闪电】移交下一位角色判定区
} else {
cout << "  其他角色的判定区都已有【闪电】，【闪电】进入弃牌堆。" << endl;
discardPile.push_back(physicalCard(judgeCard));
}
} else {
discardPile.push_back(physicalCard(judgeCard)); // 被无懈的延时锦囊进入弃牌堆
}
continue;
}
int jkind = JUDGE_GENERIC;
if (judgeCard.type == CARD_LEBUSISHU) jkind = JUDGE_LEBU;
else if (judgeCard.type == CARD_BINGLIANGCUNDUAN) jkind = JUDGE_BING;
else if (judgeCard.type == CARD_SHANDIAN) jkind = JUDGE_SHANDIAN;
Card jc = flipJudgeCardFor(current, jkind); // 判定牌从真牌堆顶翻开（含司马懿【鬼才】改判、郭嘉【天妒】获得）；否则进入弃牌堆
int suit = jc.suit;
int point = jc.point;
cout << "  判定牌: " << cardLabel(jc) << "（" << suitText(suit) << pointText(point) << "）" << endl;
if (judgeCard.type == CARD_LEBUSISHU) {
if (suit != 1) {
cout << "  【乐不思蜀】生效！跳过出牌阶段。" << endl;
skipPlayPhase = true;
} else cout << "  【乐不思蜀】失效。" << endl;
current->judgeArea.erase(current->judgeArea.begin() + i);
discardPile.push_back(physicalCard(judgeCard));
} else if (judgeCard.type == CARD_BINGLIANGCUNDUAN) {
if (suit != 2) {
cout << "  【兵粮寸断】生效！跳过摸牌阶段。" << endl;
skipDrawPhase = true;
} else cout << "  【兵粮寸断】失效。" << endl;
current->judgeArea.erase(current->judgeArea.begin() + i);
discardPile.push_back(physicalCard(judgeCard));
} else if (judgeCard.type == CARD_SHANDIAN) {
if (suit == 0 && point >= 2 && point <= 9) {
cout << "  [闪电]判定生效！" << current->name << " 受到 3 点雷电伤害！" << endl;
current->judgeArea.erase(current->judgeArea.begin() + i);
discardPile.push_back(physicalCard(judgeCard));
dealSkillDamage(NULL, current, 3, ELEM_THUNDER); // 闪电是无来源、无伤害牌的环境伤害（不触发刚烈/反馈/奸雄）
// [修复3] 闪电致死或身份局主公因连环传导阵亡，立即停止后续判定
if (current->isDead || (isIdentityMode() && mode != NULL && mode->isGameOver(this))) return;
} else {
current->judgeArea.erase(current->judgeArea.begin() + i);
Player* recv = findShandianReceiver(this, current);
if (recv != NULL) {
cout << "  【闪电】判定未中，传递给 " << recv->name << " 的判定区！" << endl;
recv->judgeArea.push_back(judgeCard); // 实体【闪电】移交下一位角色判定区
} else {
cout << "  【闪电】判定未中，其他角色判定区都已有【闪电】，【闪电】进入弃牌堆。" << endl;
discardPile.push_back(physicalCard(judgeCard));
}
}
}
}
}
