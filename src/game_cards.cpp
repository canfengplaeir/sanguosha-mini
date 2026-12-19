#include "game.h"
#include "console.h"
#include "ai.h"
using namespace std;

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

void Game::duelLoop(Player* current, Player* opponent, const Card* dmgCard) {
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
if (dmgCard != NULL) {
DamageContextGuard dcg(this, duelSrc, *dmgCard);
turn->takeDamage(duelDmg);
} else {
DamageContextGuard dcg(this, duelSrc);
turn->takeDamage(duelDmg);
}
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
duelLoop(current, opponent, &c); // 【奸雄】决斗造成的伤害牌是【决斗】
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
DamageContextGuard dcg(this, current, c); // 【奸雄】伤害牌为【南蛮入侵】
t->takeDamage(1);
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
DamageContextGuard dcg(this, current, c); // 【奸雄】伤害牌为【万箭齐发】
t->takeDamage(1);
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
int wVal = weaponScoreForAI(opponent, current, (CardType)opponent->weaponType(), isMultiPlayerMode() ? (int)enemiesOf(opponent).size() : 1);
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
{
DamageContextGuard dcg(this, current, usedCard); // 【奸雄】伤害牌为【火攻】
opponent->takeDamage(1, ELEM_FIRE);
}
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
