#include "game.h"
#include "console.h"
#include "ai.h"
#include "controller.h"
using namespace std;

bool Game::resolveWuxie(Player* target, CardType currentCardType) {
if (target == NULL) return false;
// 【优化】场上没有任何人手里有【无懈可击】时，整个结算流程静默跳过
bool anyoneHas = false;
for (size_t i = 0; i < seatOrder.size(); ++i) {
if (seatOrder[i] != NULL && !seatOrder[i]->isDead && seatOrder[i]->findCard(CARD_WUXIE) != -1) { anyoneHas = true; break; }
}
if (!anyoneHas) return false;
Card cardInfo(currentCardType);
cout << "\n========== 【无懈可击结算】 ==========" << endl;
cout << "  锦囊【" << cardInfo.name << "】正在对 " << target->name << " 生效..." << endl;
showBothStatus();
// 官方：从当前回合角色开始，按座次依次询问是否打出【无懈可击】
vector<Player*> order = alivePlayersInOrder(currentTurnPlayer != NULL ? currentTurnPlayer : p1);
if (order.empty()) return false;
bool isNegated = false;
size_t pos = 0;
int passCount = 0;
int total = (int)order.size();
while (passCount < total) {
Player* currentCheck = order[pos % order.size()];
++pos;
if (currentCheck->isDead) { ++passCount; continue; }
// 【优化】当前轮到询问的一方手里没有【无懈可击】，视为默认放弃
if (currentCheck->findCard(CARD_WUXIE) == -1) { ++passCount; continue; }
bool usedWuxie = false;
if (currentCheck->isAI) {
bool shouldUseWuxie = controllerFor(currentCheck).decideWuxie(*this, currentCheck, target, currentCardType, isNegated);
if (shouldUseWuxie) {
cout << "  AI " << currentCheck->name << " 打出了【无懈可击】！" << endl;
int wi = currentCheck->findCard(CARD_WUXIE);
if (wi != -1) {
Card wc = currentCheck->takeHandCardAt(wi, true);
noteCardUsed(currentCheck, wc, NULL); // 【黄月英·集智】：使用无懈可击（非延时锦囊）可摸牌
usedWuxie = true;
}
} else {
cout << "  AI " << currentCheck->name << " 选择不用【无懈可击】。" << endl;
}
} else {
currentCheck->showHandCards();
cout << "  >> " << currentCheck->name << "，是否对【" << cardInfo.name
<< "】使用【无懈可击】? (1:是 0:否) 输入: ";
int choice = 0; bool eofW = false;
if (!menuReadChoice(0, 1, choice, eofW)) choice = 0; // EOF 才视为不使用；输错原地重试
if (choice == 1) {
int wi = playerPickTypeCard(currentCheck, CARD_WUXIE, "  请选择要打出的【无懈可击】:", true);
if (wi == -1) {
cout << "  取消，视为不使用【无懈可击】。" << endl;
} else {
Card wc = currentCheck->takeHandCardAt(wi, true);
noteCardUsed(currentCheck, wc, NULL); // 【黄月英·集智】：使用无懈可击可摸牌
usedWuxie = true;
}
}
}
if (usedWuxie) {
isNegated = !isNegated;
passCount = 0;
} else {
++passCount;
}
}
if (isNegated) {
cout << "  结果：【无懈可击】生效，【" << cardInfo.name << "】被抵消！" << endl;
} else {
cout << "  结果：【" << cardInfo.name << "】正常生效。" << endl;
}
cout << "=====================================\n" << endl;
return isNegated;
}

// ==================== 目标选择（1v1 自动唯一目标；2v2 由玩家/AI 选择） ====================
std::vector<Player*> Game::legalTargets(Player* current, CardType t) const {
std::vector<Player*> res;
if (current == NULL) return res;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* p = seatOrder[i];
if (p == NULL || p->isDead) continue;
switch (t) {
case CARD_SHA:
// 【空城】锁定技：没有手牌的角色不能成为【杀】的目标
if (p != current && inShaRange(current, p) && !kongchengBlocks(p)) res.push_back(p);
break;
case CARD_JU_DUEL:
// 【空城】锁定技：没有手牌的角色不能成为【决斗】的目标
if (p != current && !kongchengBlocks(p)) res.push_back(p);
break;
case CARD_GUOHECHAIQIAO:
if (p != current && p->totalCards() > 0) res.push_back(p);
break;
case CARD_SHUNSHOU:
// 【谦逊】锁定技：陆逊不能成为【顺手牵羊】的目标
if (p != current && p->totalCards() > 0 && trickTargetInRange(current, p, t) && !qianxunBlocks(p, t)) res.push_back(p);
break;
case CARD_HUOGONG:
// 官方 FAQ：可以对有手牌的自己使用【火攻】，但不能是最后一张手牌【火攻】本身
// （使用后须仍有手牌可供展示，故按当前手牌数 >= 2 判定）。
if (p == current) {
if (current->handCards.size() >= 2) res.push_back(p);
} else if (!p->handCards.empty()) {
res.push_back(p);
}
break;
case CARD_LEBUSISHU:
// 【谦逊】锁定技：陆逊不能成为【乐不思蜀】的目标
if (p != current && !p->hasJudgeCard(CARD_LEBUSISHU) && !qianxunBlocks(p, t)) res.push_back(p);
break;
case CARD_BINGLIANGCUNDUAN:
if (p != current && !p->hasJudgeCard(CARD_BINGLIANGCUNDUAN) && trickTargetInRange(current, p, t)) res.push_back(p);
break;
case CARD_JIEDAO:
if (p != current && p->hasWeapon()) {
bool any = false;
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* q = seatOrder[k];
if (q != NULL && !q->isDead && q != p && inShaRange(p, q) && !kongchengBlocks(q)) { any = true; break; }
}
if (any) res.push_back(p);
}
break;
case CARD_TIESUO:
res.push_back(p); // 【铁索连环】可指定任意角色（含自己）
break;
default:
break;
}
}
return res;
}

bool Game::hasLegalTarget(Player* current, CardType t) {
return !legalTargets(current, t).empty();
}

// 玩家选择目标：只有 1 个合法目标时自动选中（1v1 行为不变），多个目标时列出座位/队伍/距离供选择
Player* Game::playerPickTarget(Player* current, CardType t) {
std::vector<Player*> cands = legalTargets(current, t);
if (cands.empty()) {
cout << "  没有合法目标（距离、区域或条件不满足），这张牌不能使用。" << endl;
return NULL;
}
if (cands.size() == 1) return cands[0];
cout << "\n  请选择【" << cardNameOf(t, ELEM_NONE) << "】的目标:" << endl;
for (size_t k = 0; k < cands.size(); ++k) {
Player* p = cands[k];
cout << "   " << (k + 1) << ". " << p->seat << "号位 " << p->name
<< campTag(current, p)
<< "  体力 " << p->hp << "/" << p->maxHp
<< "  手牌 " << p->handCards.size() << " 张"
<< "  距离 " << distanceBetween(current, p)
<< (inShaRange(current, p) ? "（可杀）" : "");
if (p->hasWeapon()) cout << "  武器" << cardLabel(*p->weapon);
if (p->hasArmor()) cout << "  防具" << cardLabel(*p->armor);
if (p->hasOffMount()) cout << "  进攻马" << cardLabel(*p->offMount);
if (p->hasDefMount()) cout << "  防御马" << cardLabel(*p->defMount);
if (!p->judgeArea.empty()) cout << "  判定区" << p->judgeArea.size() << "张";
cout << endl;
}
cout << "   0. 取消" << endl;
cout << "  输入: ";
int c = 0; bool eof = false;
if (!menuReadChoice(0, (int)cands.size(), c, eof) || c == 0) { cout << "  已取消。" << endl; return NULL; }
return cands[c - 1];
}

// AI 选目标：2v2 只在敌方角色中挑；1v1 直接返回唯一合法目标（保持旧行为）
Player* Game::aiPickTarget(Player* current, CardType t) {
std::vector<Player*> cands = legalTargets(current, t);
if (cands.empty()) return NULL;
if (!isMultiPlayerMode()) {
// 官方允许【火攻】自己，但 AI 单挑仍优先选择其他合法目标（不主动自伤）
for (size_t i = 0; i < cands.size(); ++i) if (cands[i] != current) return cands[i];
return cands[0];
}
std::vector<Player*> foes;
for (size_t i = 0; i < cands.size(); ++i) {
if (cands[i] != current && aiIsFoe(current, cands[i])) foes.push_back(cands[i]);
}
if (foes.empty()) return NULL;
Player* best = foes[0];
int bestScore = -100000;
for (size_t i = 0; i < foes.size(); ++i) {
Player* f = foes[i];
int s = 0;
switch (t) {
case CARD_SHA: {
int pShan = estimateDodgeVs(current, f); // 【无双】时按“至少两张【闪】”估算
s = 100 - pShan;
if (f->hp <= 1) {
s += 70;
s -= estimateResponse(current, f, CARD_TAO) / 3; // 残血敌人可能被【桃】救回，斩杀价值打折
} else {
s += (4 - f->hp) * 8;
}
// 【明牌记牌】确知目标手里有【闪】→ 降低优先度；确知全部手牌且无【闪】→ 优先打必中目标
{
int knownTotal = 0;
int knownShan = knownOppCount(current, CARD_SHAN, knownTotal, f);
int knownTao = knownOppCount(current, CARD_TAO, knownTotal, f);
if (knownShan > 0) s -= 22;
if (knownTotal > 0 && (int)f->handCards.size() <= knownTotal && knownShan == 0) s += 20;
if (f->hp <= 1) {
if (knownTao > 0) s -= 22;
else if (knownTotal > 0 && (int)f->handCards.size() <= knownTotal) s += 12; // 确知无桃，斩杀更稳
}
}
if (f->armorType() == CARD_BAGUA_ZHEN) s -= 15;
if (f->armorType() == CARD_RENWANG_DUN) s -= 10;
// 【AI 应对·急救/救援】残血华佗回合外红色牌可当【桃】（纯公开信息概率估算，零隐藏手牌透视）；孙权为主公时吴势力救援多回 1 点 → 斩杀更稳再打
if (f->general != NULL && f->general->isJijiu() && f->hp <= 2 && estimateRedCardProb(current, f) >= 50) s -= 20;
if (f->general != NULL && hasJiuyuanActive(f) && f->hp <= 1) s -= 10;
if (f->hasDefMount()) s -= 5;
s += enemyThreat(current, f) / 5; // 【2v2】集火高威胁敌人（连弩 / 多刀武将 / 手牌多）
// 【AI 适配·刚烈】目标是夏侯惇且未残血：杀他会触发判定反击，自己血少/牌少时优先换别人打
if (f->general != NULL && f->general->isGanglie() && f->hp > 1) {
int after = (int)current->handCards.size() - 1;
if (current->hp <= 1 || after < 2) s -= 45;
else if (current->hp == 2) s -= 25;
else s -= 12;
}
// 【AI 适配·流离】目标大乔有牌可弃，且其攻击范围内还有其他角色可接刀 → 杀可能被转走，优先换目标
if (f->general != NULL && f->general->hasLiuli() && f->totalCards() > 0) {
for (size_t k = 0; k < seatOrder.size(); ++k) {
Player* q = seatOrder[k];
if (q != NULL && !q->isDead && q != f && q != current && inShaRange(f, q)) { s -= 25; break; }
}
}
break;
}
case CARD_JU_DUEL: {
int pSha = estimateResponse(current, f, CARD_SHA);
s = 100 - pSha;
if (f->hp <= 2) s += 30;
// 【明牌记牌】确知全部手牌且无【杀】→ 决斗几乎白赚 1 点伤害；确知有【杀】→ 降低优先度
{
int knownTotal = 0;
int knownSha = knownOppCount(current, CARD_SHA, knownTotal, f);
if (knownSha > 0) s -= 18;
if (knownTotal > 0 && (int)f->handCards.size() <= knownTotal && knownSha == 0) s += 45;
}
s += enemyThreat(current, f) / 6;
// 【AI 适配·刚烈】与夏侯惇决斗可能连续触发刚烈反制，风险高时优先换目标
if (f->general != NULL && f->general->isGanglie() && f->hp > 1) {
if (current->hp <= 2 || (int)current->handCards.size() < 4) s -= 50;
else s -= 18;
}
break;
}
case CARD_HUOGONG:
s = (int)f->handCards.size() * 8 + (f->hp <= 2 ? 30 : 0) + (f->armorType() == CARD_TENGJIA ? 25 : 0);
// 【明牌记牌】确知目标手里有我可弃同花色牌→火攻必中；横置目标属性伤害可传导
if (aiHuogongKnownSuit(current, f) != -1) s += 60;
if (f->chained) s += 15;
break;
case CARD_SHUNSHOU:
case CARD_GUOHECHAIQIAO:
if (!aiWorthDisrupting(f, t == CARD_SHUNSHOU, current)) { s = -100000; break; } // 拆残血白银狮子=帮回血，跳过换人
s = f->totalCards() * 10 + ((f->hasWeapon() || f->hasArmor() || f->hasOffMount() || f->hasDefMount()) ? 15 : 0)
+ (f->hp <= 2 ? 10 : 0) + enemyThreat(current, f) / 5;
// 【明牌记牌】确知目标攥着【桃】/【无懈可击】/【闪】→ 优先拆/顺其手牌再展开进攻
{
int knownTotal = 0;
int kv = knownOppCount(current, CARD_TAO, knownTotal, f)
+ knownOppCount(current, CARD_WUXIE, knownTotal, f)
+ knownOppCount(current, CARD_SHAN, knownTotal, f);
if (kv > 0) s += min(kv, 4) * 18;
if (knownTotal > 0 && (int)f->handCards.size() <= knownTotal) s += 8; // 全手牌已知更值得精准处理
}
if (f->weaponType() == CARD_ZHUGE_LIANNU) s += 20; // 连弩威胁最大，优先拆/牵
// 【AI 应对·仁德/克己】刘备能把手牌交给队友、吕蒙能囤牌：优优先拆/牵他们
if (f->general != NULL && (f->general->isRende() || f->general->isKeji())) s += 10;
break;
case CARD_LEBUSISHU:
case CARD_BINGLIANGCUNDUAN:
s = (int)f->handCards.size() * 8 + (f->hasWeapon() ? 10 : 0) + (f->hp <= 2 ? 15 : 0)
+ enemyThreat(current, f) / 4;
// 【观星】可以控制牌堆顶化解自己的判定，延时锦囊收益下降
if (f->general != NULL && f->general->hasGuanxing()) s -= 12;
// 【鬼才】司马懿有手牌时可以改判化解延时锦囊，收益大降
if (f->general != NULL && f->general->isGuicai() && !f->handCards.empty()) s -= 35;
if (f->weaponType() == CARD_ZHUGE_LIANNU) s += 25; // 连弩敌人必贴【乐不思蜀】
if (f->general != NULL && f->general->shaLimit() > 1) s += 20; // 咆哮类多刀武将必贴
break;
case CARD_JIEDAO:
s = 20 + weaponScoreForAI(f, current, (CardType)f->weaponType(), isMultiPlayerMode() ? (int)enemiesOf(f).size() : 1) / 4;
break;
case CARD_TIESUO:
s = (f->armorType() == CARD_TENGJIA ? 40 : 10) + (f->chained ? -50 : 0) + (f->hp <= 2 ? 15 : 0);
break;
default:
s = 0;
break;
}
if (isMultiPlayerMode() && aiIsFoe(current, f) && f->hp <= 2) {
s += (f->hp <= 1 ? 12 : 6); // 同一敌意层级下优先收割残血目标，减少敌方行动轮次
}
if (isIdentityMode()) {
// 身份局：按公开行为信念（aiHostility）给已表明的敌人加权、身份未明者降权
int h = aiHostility(current, f);
s += h / 4;
if (h >= 100) {
s += 25;
s += enemyThreat(current, f) / 4; // 已表明敌对者中优先压制威胁最高的（如跳反核心）
if (f->hp <= 1) s += 12;
else if (f->hp <= 2) s += 6;
} else if (h == 0) s -= 15;
}
if (s > bestScore) { bestScore = s; best = f; }
}
return best;
}

// AI 的“主攻目标”：优先选攻击范围内的最佳敌人；都不在【杀】范围内时退化为最近的敌人，
// 保证出牌阶段不会因为距离不够而整段放弃（锦囊、装备、桃仍然要正常打）
Player* Game::aiPickPrimaryEnemy(Player* current) {
if (current == NULL) return NULL;
if (!isMultiPlayerMode()) return firstAliveEnemy(current);
std::vector<Player*> foes = enemiesOf(current);
if (foes.empty()) return NULL;
Player* inRange = aiPickTarget(current, CARD_SHA);
if (inRange != NULL) return inRange;
Player* best = foes[0];
int bestScore = -100000;
for (size_t i = 0; i < foes.size(); ++i) {
Player* f = foes[i];
// 【2v2 AI 优化】都不在攻击范围时：综合距离、残血、威胁度挑最值得追的目标
int s = 100 - distanceBetween(current, f) * 12 - f->hp * 2 + enemyThreat(current, f) / 3;
if (isIdentityMode()) {
int h = aiHostility(current, f);
s += h / 3;
if (h >= 100) s += 20;
}
if (s > bestScore) { bestScore = s; best = f; }
}
return best;
}

// AI 选【借刀杀人】的被借刀者：必须是敌方、有武器，且其攻击范围内有“我方敌人”（最好能逼他打自己人）
Player* Game::aiPickJiedaoVictim(Player* current) {
if (!isMultiPlayerMode()) return NULL;
Player* best = NULL;
double bestScore = -1e9;
std::vector<Player*> foes = enemiesOf(current);
for (size_t i = 0; i < foes.size(); ++i) {
Player* q = foes[i];
if (!q->hasWeapon()) continue;
// 【2v2 AI 优化】必须能逼 q 去打“我方敌人”（即 q 的队友）：逼敌人互殴才赚；
// 若范围内只有我方角色，宁可不借刀
Player* forced = bestJiedaoForcedTarget(current, q);
if (forced == NULL) continue;
double s = 20 + weaponScoreForAI(q, current, (CardType)q->weaponType(), isMultiPlayerMode() ? (int)enemiesOf(q).size() : 1) / 4;
s += (4 - forced->hp) * 6;                         // 被打目标越残血越值
if (q->weaponType() == CARD_QINGGANG || q->weaponType() == CARD_ZHUQUE) s += 6;
if (estimateResponse(current, q, CARD_SHA) < 40) s += 8; // 估算 q 大概率没杀 → 只能交武器
if (s > bestScore) { bestScore = s; best = q; }
}
return best;
}

// 群体锦囊是否“伤敌八百、自损一千”：用记牌器算期望收益（<=0 视为会亏，不建议放）
bool Game::teamAoeHurtsAllies(Player* current, CardType t) {
if (!isMultiPlayerMode()) return false;
return teamAoeValue(current, t) <= 0.0;
}

// 【桃园结义】是否对我方更有利：按“缺血的回复价值”加权比较（残血队友 2.0、缺 2 点以上 1.3、普通 1.0）
bool Game::teamTaoyuanGood(Player* current) {
if (!isMultiPlayerMode()) return false;
double allyGain = 0.0, enemyGain = 0.0;
for (size_t i = 0; i < seatOrder.size(); ++i) {
Player* q = seatOrder[i];
if (q == NULL || q->isDead) continue;
if (q->hp >= q->maxHp) continue;
double g = 1.0;
if (q->hp <= 1) g = 2.0;
else if (q->maxHp - q->hp >= 2) g = 1.3;
int h = aiHostility(current, q);
if (h < 0) allyGain += g * (-h / 100.0);
else if (h > 0) enemyGain += g * (h / 100.0);
else enemyGain += g * 0.35; // 身份未明：可能资敌，按较低权重计入
}
return allyGain > enemyGain;
}

// ==================== 新增武将规则适配：张辽【突袭】/ 诸葛亮【观星】【空城】/ 吕布【无双】 ====================
// 【空城】锁定技：若你没有手牌，你不能成为【杀】或【决斗】的目标
bool Game::kongchengBlocks(Player* p) const {
return p != NULL && p->general != NULL && p->general->hasKongcheng() && p->handCards.empty();
}
// 【无双】锁定技：你使用的【杀】需两张【闪】才能抵消
int Game::shaResponseNeed(Player* attacker) const {
return (attacker != NULL && attacker->general != NULL && attacker->general->isWushuang()) ? 2 : 1;
}
// 【无双】锁定技：与你进行【决斗】的角色每次需打出两张【杀】（responder 为需要出【杀】的一方）
int Game::duelResponseNeed(Player* responder, Player* other) const {
(void)responder;
return (other != NULL && other->general != NULL && other->general->isWushuang()) ? 2 : 1;
}
// 估算目标能抵消【杀】的概率（【无双】时按“至少两张【闪】”计算）
int Game::estimateDodgeVs(Player* attacker, Player* target) {
if (target == NULL) return 0;
if (shaResponseNeed(attacker) <= 1) return estimateResponse(attacker, target, CARD_SHAN);
return estimateResponseAtLeast(attacker, target, CARD_SHAN, 2);
}
// 是否有存活敌人拥有指定技能（0=突袭 1=观星 2=无双 3=空城生效中 4=鬼才 5=连营 6=刚烈）
static bool enemyHasSkillFlag(const Game* g, Player* self, int which) {
if (g == NULL || self == NULL) return false;
for (size_t i = 0; i < g->seatOrder.size(); ++i) {
Player* q = g->seatOrder[i];
if (q == NULL || q->isDead || q == self) continue;
if (!g->isMultiPlayerMode()) {
Player* other = (self == g->p1) ? g->p2 : g->p1;
if (q != other) continue;
} else if (g->aiIsAlly(self, q)) continue;
if (q->general == NULL) continue;
switch (which) {
case 0: if (q->general->isTuxi()) return true; break;
case 1: if (q->general->hasGuanxing()) return true; break;
case 2: if (q->general->isWushuang()) return true; break;
case 3: if (q->general->hasKongcheng() && q->handCards.empty()) return true; break;
case 4: if (q->general->isGuicai()) return true; break;
case 5: if (q->general->hasLianying()) return true; break;
case 6: if (q->general->isGanglie()) return true; break;
case 7: if (q->general->hasLiuli()) return true; break;
case 8: if (q->general->isLuoyi() && q->luoyiActive) return true; break;
case 9: if (q->general->isRende()) return true; break;
case 10: if (q->general->hasJizhi()) return true; break;
case 11: if (q->general->hasXiaoji()) return true; break;
case 12: if (q->general->isKeji()) return true; break;
case 13: if (q->general->isJijiu()) return true; break;
case 14: if (q->general->isLijian()) return true; break;
default: break;
}
}
return false;
}
bool Game::aiEnemyHasTuxi(Player* self) const { return enemyHasSkillFlag(this, self, 0); }
bool Game::aiEnemyHasGuanxing(Player* self) const { return enemyHasSkillFlag(this, self, 1); }
bool Game::aiEnemyHasWushuang(Player* self) const { return enemyHasSkillFlag(this, self, 2); }
bool Game::aiEnemyKongchengActive(Player* self) const { return enemyHasSkillFlag(this, self, 3); }
bool Game::aiEnemyHasGuicai(Player* self) const { return enemyHasSkillFlag(this, self, 4); }
bool Game::aiEnemyHasLianying(Player* self) const { return enemyHasSkillFlag(this, self, 5); }
bool Game::aiEnemyHasLiuli(Player* self) const { return enemyHasSkillFlag(this, self, 7); }
bool Game::aiEnemyLuoyiActive(Player* self) const { return enemyHasSkillFlag(this, self, 8); }
// 【谦逊】锁定技：拥有【谦逊】的角色不能成为【顺手牵羊】和【乐不思蜀】的目标
bool Game::qianxunBlocks(Player* p, CardType t) const {
if (p == NULL || p->general == NULL || !p->general->hasQianxun()) return false;
return t == CARD_SHUNSHOU || t == CARD_LEBUSISHU;
}
// 带“对手技能语境”的手牌保留价值：
// · 敌方有【无双】（吕布）：响应其【杀】需两张【闪】、与其【决斗】每次需两张【杀】→【闪】/【杀】更该留
// · 敌方有【突袭】（张辽）：手牌会被偷走 → 非装备手牌的保留意愿略降（装备区偷不走）
int Game::aiKeepValue(Player* self, CardType t) {
int v = cardKeepValue(self, t);
if (self == NULL) return v;
if (aiEnemyHasWushuang(self)) {
if (t == CARD_SHAN) v += 25;
else if (t == CARD_SHA) v += 10;
}
if (aiEnemyHasTuxi(self) && !isWeaponCard(t) && !isArmorCard(t) && !isMountCard(t)) v -= 6;
if (enemyHasSkillFlag(this, self, 6) && !isWeaponCard(t) && !isArmorCard(t) && !isMountCard(t)) v += 6;
// 【许褚·裸衣】正在生效：对方本回合【杀】/【决斗】伤害+1 → 更该留住【闪】和【杀】
if (enemyHasSkillFlag(this, self, 8)) {
if (t == CARD_SHAN) v += 15;
else if (t == CARD_SHA) v += 8;
}
// 【AI 应对·离间】敌方貂蝉本回合还能发动【离间】：男性角色可能被迫参与决斗，多留一张【杀】防身
if (aiEnemyHasLijian(self) && t == CARD_SHA && self->general != NULL && !self->general->isFemale()) v += 5;
// 【方天画戟】多人模式多目标潜力：有 2+ 潜在目标时提高保留价值，避免制衡/奇袭/弃牌误扔
if (t == CARD_FANGTIAN && isMultiPlayerMode() && (int)enemiesOf(self).size() >= 2) {
if (v < 58) v = 58;
if ((int)self->handCards.size() <= 2) v += 6;
}
return v;
}

// ==================== 第五批武将：对手 AI 应对标记 ====================
bool Game::aiEnemyHasRende(Player* self) const { return enemyHasSkillFlag(this, self, 9); }
bool Game::aiEnemyHasJizhi(Player* self) const { return enemyHasSkillFlag(this, self, 10); }
bool Game::aiEnemyHasXiaoji(Player* self) const { return enemyHasSkillFlag(this, self, 11); }
bool Game::aiEnemyHasKeji(Player* self) const { return enemyHasSkillFlag(this, self, 12); }
bool Game::aiEnemyHasJijiu(Player* self) const { return enemyHasSkillFlag(this, self, 13); }
bool Game::aiEnemyHasLijian(Player* self) const { return enemyHasSkillFlag(this, self, 14); }
