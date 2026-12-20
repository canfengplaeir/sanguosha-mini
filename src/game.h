#pragma once
#include <string>
#include <vector>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <limits>
#include <optional>
#include <random>
#include <memory>
#include <chrono>
#include <utility>
#include <stdexcept>
#include <functional>

#include "rng.h"
#include "card.h"
#include "player.h"
#include "general.h"
#include "mode.h"
#include "ai.h"

// 不变量/自检断言失败异常：正常游戏未捕获（快速失败），自检程序捕获后落盘复现材料
struct InvariantViolation : std::runtime_error {
explicit InvariantViolation(const std::string& msg) : std::runtime_error(msg) {}
};

// 判定用途：供司马懿【鬼才】与 AI 判断“什么判定结果对该角色有利”
enum JudgeKind {
JUDGE_GENERIC = 0,   // 未指定用途（不主动改判）
JUDGE_BAGUA,         // 八卦阵：判定者希望红色
JUDGE_TIEJI,         // 马超铁骑：马超希望红色
JUDGE_GANGLE,        // 夏侯惇刚烈：夏侯惇希望不为红桃
JUDGE_LEBU,          // 乐不思蜀：判定者希望红桃（失效）
JUDGE_BING,          // 兵粮寸断：判定者希望梅花（失效）
JUDGE_SHANDIAN,      // 闪电：判定者希望不是黑桃 2~9
JUDGE_LUOSHEN        // 甄姬洛神：判定者希望黑色（获得并可继续）
};

// 当前回合所处阶段（运行期瞬态状态，回合边界必为 PHASE_NONE；用于吕蒙【克己】严格限定“出牌阶段内”）
enum TurnPhase {
PHASE_NONE = 0,
PHASE_PREPARE,
PHASE_JUDGE,
PHASE_DRAW,
PHASE_PLAY,
PHASE_DISCARD,
PHASE_END
};

// 伤害来源（供【刚烈】【反馈】等“受到伤害后”技能读取）的 RAII 守卫：进入作用域设置，离开自动恢复
class DamageSourceGuard {
public:
DamageSourceGuard(class Game* game, class Player* src);
~DamageSourceGuard();
DamageSourceGuard(const DamageSourceGuard&) = delete;
DamageSourceGuard& operator=(const DamageSourceGuard&) = delete;
private:
class Game* g;
class Player* prev;
};

// 伤害上下文（伤害来源 + 本次伤害牌）的统一 RAII 守卫：构造时保存旧值并设置，
// 析构时原样恢复；支持任意嵌套（如【反间】→【刚烈】→反伤、【杀】→【刚烈】→反伤）。
// 无伤害牌重载用于技能/环境伤害（hasDamageCard=false，避免【奸雄】误拿外层的伤害牌）；
// 带牌重载用于有实体伤害牌的牌伤害（【杀】/【决斗】/【火攻】/【南蛮入侵】/【万箭齐发】等）。
class DamageContextGuard {
public:
DamageContextGuard(class Game* game, class Player* src);
DamageContextGuard(class Game* game, class Player* src, const Card& dmgCard);
~DamageContextGuard();
DamageContextGuard(const DamageContextGuard&) = delete;
DamageContextGuard& operator=(const DamageContextGuard&) = delete;
private:
class Game* g;
class Player* prevSrc;
bool prevHas;
Card prevCard;
};

class PlayerController;

class Game {
public:
// 控制器分派（定义于 controller.cpp）：AI 玩家返回 AiController，人类返回 HumanConsoleController
PlayerController& controllerFor(Player* p);
public:
// 所有权统一由 unique_ptr 管理；p1 / p2 为指向同一对象的非拥有句柄（规则代码与测试中直接使用）
std::unique_ptr<Player> p1Owner;
std::unique_ptr<Player> p2Owner;
Player* p1;
Player* p2;
Player* currentTurnPlayer;
TurnPhase currentPhase = PHASE_NONE;
bool skipDrawPhase;
bool skipPlayPhase;
bool chainLock;
 // 属性伤害传导防重入
int turnNo;
     // 当前回合序号（UI 横幅用）
GameMode* mode;
 // 模式接口：规则参数 + 流程钩子
// 座位表：按座次排列的角色；当前 1v1 固定 2 个座位，未来多人模式直接 addSeat() 即可
std::vector<Player*> seatOrder;
// 真牌堆：按官方军争牌表构建的153张实体牌（坐骑除外），无放回抽取；抽空后弃牌堆自动洗回
std::vector<Card> drawPile;
std::vector<Card> discardPile;
int nextCardUid = 1; // 物理实体牌唯一编号分配器（重开牌堆也继续递增，保证 uid 全局不重复）
// ==================== 多人 / 队伍系统（2v2）====================
bool teamMode = false;        // 当前对局是否为队伍模式（1、4 号位一队，2、3 号位一队）
bool deckWithMounts = false;  // 牌堆是否包含官方 7 张坐骑（2v2 启用，共 160 张）
int cardNum[CARD_TYPE_COUNT] = { 0 }; // 本局牌堆各牌型张数（实例隔离，不随其他 Game 变化）
int cardNumTotal = 0;                 // 本局牌堆总张数（实例隔离）
bool forceAllAI = false;      // 静默模拟：所有座位都按 AI 处理
// 【曹操·奸雄】当前正在结算伤害的“伤害牌”（实体牌副本）；hasDamageCard=false 表示无来源牌（闪电等）
Card currentDamageCard;
bool hasDamageCard = false;
// 当前正在结算的伤害来源角色（无来源如【闪电】为 NULL）；由 DamageContextGuard / DamageSourceGuard 维护
Player* currentDamageSource = NULL;
// 统一技能/环境伤害入口：以无伤害牌上下文（source 可为 NULL）对 target 造成 dmg 点 elem 属性伤害；
// 自动处理来源守卫、清空伤害牌（不触发【奸雄】）与嵌套恢复，并沿用 takeDamage 的藤甲/白银狮子/铁索/濒死语义。
void dealSkillDamage(Player* source, Player* target, int dmg, int elem = ELEM_NONE);
bool modePreset = false;      // 模式已由外部指定，跳过 chooseMode()
bool omniscientAI = false;    // 身份局 AI 是否开启全知视角（默认 false：只用公开信息与 lordStance 信念；true 退化为 sameTeam）
AiDifficulty defaultAiDifficulty = AI_TACTICAL; // 新建/重置玩家时继承的默认 AI 难度（可逐座位覆盖以做 A/B 对战）
std::vector<AiDifficulty> seatDifficultyPreset; // 可选的逐座位难度预设（按 seatOrder 下标；空则全部继承 defaultAiDifficulty）
// ==================== 身份局信念缓存（v1.4.0） ====================
std::uint64_t beliefEpoch = 1; // 公开身份信息版本号：lordStance/阵亡/身份分配/主公变更/快照提交时递增
struct RoleBeliefCacheSlot {
    std::uint64_t stamp = 0;
    const Player* observer = nullptr;
    std::vector<RoleBelief> beliefs;
};
struct RoleBeliefCost { static const int MAX_SLOTS = 16; };
mutable RoleBeliefCacheSlot roleBeliefCache[RoleBeliefCost::MAX_SLOTS]; // 按观察者座位下标缓存
mutable RoleBeliefCacheSlot roleBeliefExternal;                          // 非座位/空观察者兜底槽
// 带 beliefEpoch + 公开状态指纹的缓存版身份信念（结果与 computeRoleBeliefsUncached 逐位一致）
const std::vector<RoleBelief>& cachedRoleBeliefs(const Player* observer) const;
std::vector<RoleBelief> computeRoleBeliefsUncached(const Player* observer) const;
// 公开身份信息变化时调用：递增版本号并清空缓存槽
void invalidateRoleBeliefCache() {
++beliefEpoch;
for (int i = 0; i < RoleBeliefCost::MAX_SLOTS; ++i) { roleBeliefCache[i].stamp = 0; roleBeliefCache[i].observer = nullptr; roleBeliefCache[i].beliefs.clear(); }
roleBeliefExternal.stamp = 0; roleBeliefExternal.observer = nullptr; roleBeliefExternal.beliefs.clear();
}
// ==================== 身份局铺路：主公 / 身份 / 拼点 ====================
Player* lordPlayer = NULL;    // 当前主公（无主公时为 NULL）
void setLord(Player* p);                                  // 设为主公：体力上限+1并回复1点体力，身份置为主公
void assignIdentities(int playerCount = 0, int lordSeat = 1); // 按人数给座位分配身份（5人/8人标准配置）
int identityWinner() const;                               // 身份局胜负归属（IDW_*；未分身份/未结束返回 IDW_NONE）
bool hasJijiangActive(Player* p) const;                   // 是否拥有【激将】（刘备主公，或袁术【伪帝】复制）
bool hasHujiaActive(Player* p) const;                     // 是否拥有【护驾】（曹操主公，或袁术【伪帝】复制）
bool hasJiuyuanActive(Player* p) const;                   // 是否拥有【救援】（孙权主公，或袁术【伪帝】复制）
bool askJijiang(Player* lord, int* outShaColor = NULL, int* outShaAttr = NULL); // 主公技：蜀势力角色替主公打出【杀】
bool askHujia(Player* lord);                              // 主公技：魏势力角色替主公打出【闪】
bool useJijiang(Player* lord, Player* opponent);          // 出牌阶段主动发动【激将】使用【杀】
int pindian(Player* initiator, Player* target);           // 拼点：返回 1 发起者赢 / 0 发起者输 / -1 不可拼点
int aiPickPindianCard(Player* p, Player* opp, bool initiator); // AI 选择拼点牌
std::vector<std::unique_ptr<Player> > extraOwners; // 2v2 新增座位（3、4 号位）的所有权
Rng rng; // 本局确定性随机源（随 Game 持有，可快照/复现）
// ==================== 主循环可恢复状态 / 快照 ====================
int loopIdx = 0;    // 下一个行动座位下标（runLoop 续跑点）
int loopRounds = 0; // 已完成/正在进行的回合计数（与 turnNo 同步）
// 回合边界探针（不参与快照）：在 runLoop 每次“完整回合结束且对局继续”后调用；
// 快照变形测试/自检可在其中保存快照并抛出异常中断，再用 loadSnapshot + runLoop 续跑。
std::function<void(Game&)> turnBoundaryHook;
Game();
explicit Game(std::uint64_t seed);
private:
// 快照加载专用标签与轻量构造（v1.2.12）：仅初始化空状态，不创建默认 Player、不构建/洗牌牌堆；
// 仅供 Game::loadSnapshot() 的临时 staging 对象使用，随后填充完整快照状态并通过不变量校验。
struct SnapshotStagingTag {};
explicit Game(SnapshotStagingTag);
public:
int randomInt(int n) { return rng.below(n); }
Player* otherPlayer(Player* p);
bool isIdentityMode() const;    // 当前是否为身份局模式（5 / 8 人）
bool isMultiPlayerMode() const; // 2v2 团队战或身份局（>2 人；含 1v1 以外的多人结算）
bool isInOwnPlayPhase(const Player* p) const; // 是否正处于 p 自己的出牌阶段（吕蒙【克己】判定用）
void addSeat(Player* p);
int seatCount() const;
int aliveSeatCount() const;
Player* seatAt(int idx) const;
int attackRange(Player* p) const;
int seatDistance(Player* a, Player* b) const;
int distanceBetween(Player* from, Player* to) const;
static int weaponAttackRange(int weaponType);
bool inShaRange(Player* from, Player* to) const;
bool inCardRange(Player* from, Player* to, int range) const;
static int trickUseRange(CardType t);
bool trickTargetInRange(Player* from, Player* to, CardType t) const;
std::string distanceText() const;
int shaLimitFor(Player* p);
std::string generalSkillText(Player* p);
void noteCardUsed(Player* user, const Card& c, Player* target);
void chooseGenerals();
void setMode(GameMode* m);
std::string modeName() const;
void chooseMode();
// Rule of Five：Game 独占玩家对象，禁止拷贝与移动（避免 p1/p2 句柄悬空或二次释放）
Game(const Game&) = delete;
Game& operator=(const Game&) = delete;
Game(Game&&) = delete;
Game& operator=(Game&&) = delete;
~Game();
void shuffleCards(std::vector<Card>& cards);
void initDeck(bool withMounts = false);
// 状态不变量自检（类似 Lean 的“不变量前置/断言”）：牌数守恒、uid 唯一、体力合法、明牌记忆一致等
bool validateInvariants(std::string* error = NULL) const;
Card drawOneCard();
Card flipJudgeCard();
Card flipJudgeCardFor(Player* who, int judgeKind = JUDGE_GENERIC); // 翻开判定牌；含【鬼才】改判与【天妒】获得
bool judgeCardGood(int judgeKind, const Card& c) const;              // 该判定结果是否对该判定的“判定者”有利
void dealInitial();
Player* run();
Player* runLoop(); // 从 loopIdx / loopRounds 续跑主循环（run() 的开局准备完成后调用）
void showGameSummary(Player* winner, int turns);
// 完整状态快照（文本，版本化）：可在任意完整回合边界保存，loadSnapshot 恢复后 runLoop 续跑
std::string saveSnapshot() const;
bool loadSnapshot(const std::string& text, std::string* error = NULL);
bool aiShouldUseWuxieImpl(Player* self, Player* target, CardType t, bool asCounter, bool holdLastForJudge);
bool aiShouldUseWuxie(Player* self, Player* target, CardType t, bool asCounter);
bool aiShouldUseWuxieTactical(Player* self, Player* target, CardType t, bool asCounter);
bool aiShouldUseWuxieStandard(Player* self, Player* target, CardType t, bool asCounter);
bool aiShouldUseWuxieCasual(Player* self, Player* target, CardType t, bool asCounter);
// 出牌阶段“手牌编号直选”的强制选牌下标：-1 表示无；选牌菜单命中该下标时直接返回并清零
int forcedPickIdx = -1;
// 尝试把 current 手牌 rawIdx 当作一张牌直接打出（直选输入的核心分发）
bool tryPlayHandCard(Player* current, Player* opponent, int rawIdx);
bool resolveWuxie(Player* target, CardType currentCardType);
// —— 队伍 / 座位 / 目标选择（2v2）——
void setupTeamSeats();
void setupIdentitySeats(); // 身份局：建立 N 个座位 + 军争 160 张牌堆（含坐骑）
bool sameTeam(const Player* a, const Player* b) const;
// —— 身份局公开信息 AI：精确贝叶斯 3 维身份信念与敌意关系（非身份局 / omniscientAI 时等价于 sameTeam）——
std::vector<RoleBelief> computeRoleBeliefs(const Player* observer) const; // 精确槽位消元 + 公开 lordStance 似然
int aiHostility(const Player* self, const Player* other) const; // <0 友方，0 身份未明，>0 敌方
bool aiIsAlly(const Player* self, const Player* other) const;   // 严格友方：不攻击、愿意给牌/救援/无懈保护
bool aiIsFoe(const Player* self, const Player* other) const;    // 可攻击对象（含身份未明者；己方与严格友方除外）
void recordPublicAction(Player* actor, Player* target, int delta); // 公开行为更新 actor->lordStance（delta>0 援助，<0 攻击）
int aiPickFanjianSuit(Player* observer, Player* source);        // 周瑜【反间】目标 AI 选花色（仅用公开信息，不读 source 手牌牌面）
std::string campTag(Player* viewer, Player* q) const; // 菜单阵营标签（身份局隐藏身份时不显示）
std::vector<Player*> alivePlayers() const;
std::vector<Player*> alivePlayersInOrder(Player* start) const;
std::vector<Player*> enemiesOf(Player* p) const;
std::vector<Player*> alliesOf(Player* p) const;
Player* firstAliveEnemy(Player* p) const;
Player* nextSeatPlayer(Player* p) const;
int aliveTeamCount() const;
bool teamWiped(int team) const;
std::string teamName(int team) const;
std::string seatMapText(Player* perspective) const;
void handleDeath(Player* dead);
void noteKnownCard(Player* observer, Player* owner, const Card& c);
std::vector<Player*> legalTargets(Player* current, CardType t) const;
bool hasLegalTarget(Player* current, CardType t);
Player* playerPickTarget(Player* current, CardType t);
Player* aiPickTarget(Player* current, CardType t);
Player* aiPickPrimaryEnemy(Player* current);
Player* aiPickJiedaoVictim(Player* current);
bool teamAoeHurtsAllies(Player* current, CardType t);
bool teamTaoyuanGood(Player* current);
// —— 2v2 AI 优化：威胁评估 / 多敌人装备评分 / 群体锦囊期望收益 / 借刀目标 ——
int enemyThreat(Player* from, Player* foe) const;
int weaponScoreVsEnemies(Player* self, CardType t);
int armorScoreVsEnemies(Player* self, CardType t);
int mountScoreVsEnemies(Player* self, CardType t);
double teamAoeValue(Player* current, CardType t);
Player* bestJiedaoForcedTarget(Player* current, Player* victim);
bool enemyHasWeapon(Player* current, CardType w) const;
int equipZoneIndex(Player* p, int zone) const;
void showBothStatus();
void resolveDyingState(Player* dyingPlayer);
public:
void askForHelp(Player* rescuer, Player* dyingPlayer);
void startTurn(Player* current, Player* opponent);
void judgePhase(Player* current, Player* opponent);
struct MenuItem {
int action;
std::string label;
};
;
static std::string withCount(const std::string& name, int cnt);
bool canUseShaCount(Player* p);
bool canPlayShaNow(Player* p);
bool canPlayTaoNow(Player* p);
bool canPlayJiuNow(Player* p);
bool canPlayZhangbaNow(Player* p);
bool canPlayTrickNow(Player* current, Player* opponent, CardType t);
int countHandEquip(Player* p);
void basicCardMenu(Player* current, Player* opponent);
void trickCardMenu(Player* current, Player* opponent);
void showRuleHelp();
void playPhase(Player* current, Player* opponent);
bool prepareEstimatePool(Player* self, Player* opponent, int pool[CARD_TYPE_COUNT],
                         int &poolTotal, int &sampleH);
int effectiveResponseCount(Player* opponent, const int pool[CARD_TYPE_COUNT], int poolTotal, CardType need);
int knownOppCount(Player* self, CardType need, int &knownTotal, Player* about = NULL);
void subtractKnownHand(Player* self, int pool[CARD_TYPE_COUNT], int &poolTotal, int &sampleH, int knownTotal, Player* about = NULL);
int estimateResponse(Player* self, Player* opponent, CardType need);
int estimateResponseAtLeast(Player* self, Player* opponent, CardType need, int k);
int estimateRedCardProb(Player* observer, Player* target); // 纯公开信息估算目标持有红牌概率（0~100，用于应对华佗【急救】）
int aiWuguScore(Player* current, bool isOverflow);         // 评估【五谷丰登】在当前局面的期望价值（<=0 不开）
int aiDiscardCardValue(Player* current, int handIdx);      // 弃牌阶段手牌结构协同估值（连弩保杀/酒杀配对/残血保命/花色多样）
int aiPickDiscardIndex(Player* current);                   // 弃牌阶段选择价值最低的手牌下标
int aiPickYongsiDiscard(Player* current);                  // 袁术【庸肆】弃牌选择（含古锭刀防空手与受伤白银狮子回血）
int aiHandExpectedValue(Player* target, bool toThief, Player* thief, int &poolTotal);
void aiCollectZoneScores(Player* target, bool toThief, Player* thief,
std::vector<std::pair<int, int> > &zs, std::vector<std::string> &labels, int &poolTotal, bool allowJudge = true);
int aiPickTargetZone(Player* target, bool toThief, Player* thief, bool allowJudge = true);
bool aiShouldUseHanbing(Player* current, Player* opponent, int realDmg);
bool aiShouldDuel(Player* current, Player* opponent, int pSha);
bool aiCanJiuSha(Player* current, Player* opponent, int pShan, int glRisk, int* outBonus = NULL); // 仅评估是否值得发动【酒杀】（无副作用）
bool aiTryJiuSha(Player* current, Player* opponent, int pShan, int glRisk); // AI【酒杀】决策与连招执行（实杀/丈八/转化杀、白银狮子锁伤、明牌闪、斩杀线、方天/铁索）
// —— 标准版扩展武将 AI 加强 ——
bool aiShouldKurou(Player* current, Player* opponent);                      // 黄盖：是否发动【苦肉】
std::vector<int> aiPickZhihengCards(Player* current, Player* opponent);    // 孙权：制衡要弃哪些手牌
int aiPickQixiCard(Player* current, Player* opponent, bool targetingAllyJudge); // 甘宁：哪张黑牌拿来奇袭
Player* aiPickDisruptTarget(Player* current, bool toThief);                // 2v2：拆/顺目标（优先帮队友解乐/兵/闪电）
void aiPlayPhase(Player* current, Player* opponent);                     // 出牌阶段入口：按 current->aiDifficulty 分派
void aiPlayPhaseCore(Player* current, Player* opponent, bool tactical);  // EV 评分器主循环（tactical=false 时为标准难度：关闭连招/明牌火攻/弃牌协同等高级项）
void aiPlayPhaseCasual(Player* current, Player* opponent);               // 休闲/入门：基础直接出牌逻辑
int aiPickDiscardIndexBasic(Player* current, bool withContext);          // 休闲/标准弃牌：cardKeepValue（标准叠加对手技能语境 aiKeepValue），无组合协同
int playerPickHandCard(Player* p, const std::vector<int>& candidates, const std::string& prompt, bool allowCancel);
bool playerPickTwoHandCards(Player* p, const std::string& title, int &first, int &second);
int playerPickTypeCard(Player* p, CardType t, const std::string& title, bool allowCancel);
int playerPickTargetZone(Player* target, const std::string& title, bool allowJudge = true);
int estimateHuogong(Player* self, Player* opponent, int &matchedPool, int &poolTotal);
int aiHuogongKnownSuit(Player* self, Player* target); // 明牌火攻必中：已知目标有某花色且自己可弃同花色牌 → 返回花色 0..3，否则 -1
int aiPickRevealIndex(Player* target, Player* attacker);
void discardPhase(Player* current);
bool confirm(Player* p, const std::string& q);
int totalDiscardable(Player* p);
void discardOwnCardAt(Player* p, int r);
// 取走自己的牌（手牌或装备区，r 与 discardOwnCardAt 编号一致）；consumed=true 进入弃牌堆并结算白银狮子/枭姬
Card takeOwnCardAt(Player* p, int r, bool consumed, bool announce = true);
// 查看/统计自己的牌（r 编号同上：手牌 0..hs-1，其后装备区按存在顺序）；不改变状态
int ownCardCount(Player* p) const;
bool ownCardAt(Player* p, int r, Card& out) const;
// 若把 r 这张自己的牌当【杀】使用/打出：结算时攻击范围（用的是武器本身则按无武器范围 1）
int attackRangeIfUseOwnCard(Player* p, int r) const;
int playerPickOwnCard(Player* p, const std::vector<int>& cands, const std::string& prompt, bool allowCancel);
bool takeCardByIndex(Player* target, int r, bool toThief, Player* thief);
bool takeOneCardFrom(Player* target, bool toThief, Player* thief);
bool aiTakeOneCardFrom(Player* target, bool toThief, Player* thief);
void equipCard(Player* p, int handIdx);
void equipMenu(Player* current);
// shaTargets：同一张【杀】已指定的全部目标（方天画戟多目标时由调用方传入；流离会追加转移出的新目标）
void shaStrike(Player* current, Player* opponent, int shaColor, bool jiuBonus, int shaAttr, const Card* srcCard = NULL,
std::vector<Player*>* shaTargets = NULL);
void useZhangba(Player* current, Player* opponent);
std::vector<int> collectConvertSha(Player* p);
void useShaWithCard(Player* current, Player* opponent, int idx, const std::string& skillTag);
// 【方天画戟】：使用最后一张手牌【杀】时额外选择至多 2 名合法目标（玩家交互 / AI 自动）
std::vector<Player*> pickExtraShaTargets(Player* current, Player* primary);
void useConvertSha(Player* current, Player* opponent);
void useSha(Player* current, Player* opponent);
bool consumeHandCard(Player* user, CardType t, Player* target, Card& outCard, bool announceTarget = true);
void useTao(Player* current);
void useWuzhongshengyou(Player* current);
void useDuel(Player* current, Player* opponent);
void useGuohe(Player* current, Player* opponent);
void useShunshou(Player* current, Player* opponent);
void useJiu(Player* current);
void useDelayJudge(Player* current, Player* opponent, CardType type);
void useNanman(Player* current, Player* opponent);
void useWanjian(Player* current, Player* opponent);
void useTaoyuan(Player* current, Player* opponent);
void useWugu(Player* current, Player* opponent);
bool hasShaForJiedao(Player* actor, Player* target);
bool useShaByJiedao(Player* actor, Player* target);
// —— 标准版扩展武将主动技能：孙权制衡 / 黄盖苦肉 / 甘宁奇袭 ——
bool useZhihengSkill(Player* current);
bool useKurouSkill(Player* current);
bool useQixiSkill(Player* current, Player* opponent);
void useQixiAsGuohe(Player* current, Player* target, int idx);
// —— 第四批武将主动/触发技能：大乔【国色】/【流离】、袁术【庸肆】 ——
bool useGuoseSkill(Player* current, Player* opponent);
// ==================== 第五批武将（标准版补齐）：规则实现 ====================
bool useRendeSkill(Player* current);                                  // 刘备【仁德】
bool useJieyinSkill(Player* current);                                 // 孙尚香【结姻】
bool useQingnangSkill(Player* current);                               // 华佗【青囊】
bool useLijianSkill(Player* current);                                 // 貂蝉【离间】
bool useFanjianSkill(Player* current);                                // 周瑜【反间】
void duelLoop(Player* src, Player* dst, const Card* dmgCard = NULL);  // 决斗结算公共循环（useDuel 与【离间】共用；dmgCard 为伤害牌，可为 NULL）
void notifyLoseEquipment(Player* p, const Card& c);                   // 装备区失去牌后的通知（孙尚香【枭姬】）
int pickOwnCardMenu(Player* p, const std::string& title, bool allowCancel); // 自选一张自己的牌（手牌或装备，返回弃牌编号）
int pickJijiuRedCard(Player* p);                                      // 华佗【急救】：挑一张红色牌（手牌或装备区）的 r 编号（AI 用），无则 -1
bool hasRedHandCard(Player* p) const;                                 // 是否拥有红色牌（手牌或装备区，用于【急救】可用性）
int rescueHealAmount(Player* rescuer, Player* dying) const;           // 救援回复量（孙权主公技【救援】+1）
bool aiEnemyHasRende(Player* self) const;
bool aiEnemyHasJizhi(Player* self) const;
bool aiEnemyHasXiaoji(Player* self) const;
bool aiEnemyHasKeji(Player* self) const;
bool aiEnemyHasJijiu(Player* self) const;
bool aiEnemyHasLijian(Player* self) const;
void useGuoseAsLebu(Player* current, Player* target, int idx);
int aiPickGuoseCard(Player* current, Player* opponent, bool targetingAllyJudge);
int aliveFactionCount() const;                         // 场上存活角色所属势力数（袁术【庸肆】X），至少 1
void useJiedao(Player* current, Player* opponent);
void useHuogong(Player* current, Player* opponent);
void useTiesuoRecast(Player* current);
void useTiesuo(Player* current, Player* opponent, int aiMode);
public:
int skillEstimateResponse(Player* self, Player* opponent, CardType need);
// —— 新增武将规则适配：张辽【突袭】/ 诸葛亮【观星】【空城】/ 吕布【无双】 ——
bool kongchengBlocks(Player* p) const;                 // 【空城】：没有手牌时不能成为【杀】/【决斗】的目标
int shaResponseNeed(Player* attacker) const;           // 【无双】：目标需打出几张【闪】才能抵消
int duelResponseNeed(Player* responder, Player* other) const; // 【无双】：与吕布决斗的一方每次需打出几张【杀】
int estimateDodgeVs(Player* attacker, Player* target); // 估算目标能抵消【杀】的概率（已计入【无双】需两张【闪】）
int aiKeepValue(Player* self, CardType t);             // 带对手技能语境的手牌保留价值
bool aiEnemyHasTuxi(Player* self) const;               // 敌方是否有【突袭】（张辽）
bool aiEnemyHasGuanxing(Player* self) const;           // 敌方是否有【观星】（诸葛亮）
bool aiEnemyHasWushuang(Player* self) const;           // 敌方是否有【无双】（吕布）
bool aiEnemyKongchengActive(Player* self) const;       // 敌方是否有人正处于【空城】状态
bool aiEnemyHasGuicai(Player* self) const;             // 敌方是否有【鬼才】（司马懿）
bool aiEnemyHasLianying(Player* self) const;           // 敌方是否有【连营】（陆逊）
bool aiEnemyHasLiuli(Player* self) const;              // 敌方是否有【流离】（大乔）
bool aiEnemyLuoyiActive(Player* self) const;           // 敌方【许褚·裸衣】是否正在生效
bool qianxunBlocks(Player* p, CardType t) const;       // 【谦逊】：不能成为【顺手牵羊】/【乐不思蜀】目标
bool skillConfirm(Player* p, const std::string& q);
Card skillFlipJudge(Player* who = NULL, int judgeKind = JUDGE_GENERIC);
};
