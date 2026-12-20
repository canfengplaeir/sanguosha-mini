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

#include "card.h"
class Game;
class General;

// ==================== AI 难度档位（v1.4.0） ====================
// AI_CASUAL：休闲/入门（基础直接出牌，不启用贝叶斯坑位消元、明牌连招、最后无懈留防与弃牌协同）；
// AI_STANDARD：标准（常规记牌 + 公开立场 + 基础技能协同，不做精细连招排序与全深度无懈留牌）；
// AI_TACTICAL：高手（默认，完整 EV 动作评分器 + 精确贝叶斯 3 维信念 + 明牌/装备技能联动 + 弃牌协同）。
enum AiDifficulty {
AI_CASUAL = 0,
AI_STANDARD = 1,
AI_TACTICAL = 2
};
inline const char* aiDifficultyName(int d) {
switch (d) {
case AI_CASUAL: return "休闲";
case AI_STANDARD: return "标准";
case AI_TACTICAL: return "高手";
default: return "未知";
}
}
// AI 本回合已尝试过的主动技能位（aiTriedMask 具名常量，消除 1/2/4/8/16 魔数）
enum AiTriedBit {
AI_TRIED_RENDE = 1 << 0,
AI_TRIED_JIEYIN = 1 << 1,
AI_TRIED_QINGNANG = 1 << 2,
AI_TRIED_LIJIAN = 1 << 3,
AI_TRIED_FANJIAN = 1 << 4
};

class Player;
// ==================== 身份局铺路：身份枚举 ====================
// 身份局（5 人 / 8 人）的标准身份配置；当前版本只用于「主公」认定与胜利判定，
// 普通 1v1 / 2v2 对局身份保持 ID_NONE。
enum Identity {
ID_NONE = 0,     // 未分配（1v1 / 2v2 模式）
ID_LORD = 1,     // 主公
ID_LOYALIST = 2, // 忠臣
ID_REBEL = 3,    // 反贼
ID_RENEGADE = 4  // 内奸
};
inline std::string identityName(Identity id) {
switch (id) {
case ID_LORD: return "主公";
case ID_LOYALIST: return "忠臣";
case ID_REBEL: return "反贼";
case ID_RENEGADE: return "内奸";
default: return "无身份";
}
}
// 身份局胜负归属（供身份局模式接入时使用）
enum IdentityWinner {
IDW_NONE = 0,       // 未分身份或对局尚未结束
IDW_LORD_SIDE = 1,  // 主公 + 忠臣胜
IDW_REBELS = 2,     // 反贼胜
IDW_RENEGADE = 3    // 内奸胜
};
// 牌离开手牌时，移除对手对本角色的“已知手牌”记录
void pruneKnownAfterLeave(Player* owner, const Card& c);

// 手牌展示顺序（与 showHandCards 的编号一致）：分组顺序下的真实手牌下标
std::vector<int> handDisplayOrder(const Player* p);

class Player {
public:
public:
std::string name;
int hp;
int maxHp;
std::vector<Card> handCards;
std::vector<Card> judgeArea;
// 【AI 明牌记忆】本角色“确定知道”在对手手里的牌：五谷丰登明拿 / 火攻展示 / 顺手牵羊、借刀杀人交来的牌
// 由 observer（本角色）记录；当该牌离开真正持有者手牌时由 pruneKnownAfterLeave() 自动移除
std::vector<Card> knownOppHand;
// 与 knownOppHand 一一对应的“牌真正持有者”（多人模式用于区分是哪个对手的手牌；可为空表示未知）
std::vector<Player*> knownOppOwner;
bool hasUsedJiu;
bool isJiuActive;
bool luoyiActive; // 【许褚·裸衣】：本回合【杀】/【决斗】伤害+1（本回合结束时清理）
// ==================== 身份 / 主公（为身份局铺路）====================
Identity identity; // 身份：普通模式为 ID_NONE；身份局为主公/忠臣/反贼/内奸
bool isLord;       // 是否为主公（主公体力上限 +1，且拥有对应主公技）
// 身份局公开信息信念：其他角色对主公的站边评分（[-100,100]；正=亲主公，负=反主公，0=尚未表明）。
// 只由公开可见行为经 Game::recordPublicAction() 更新；AI 只按它（而非真实身份）推断同/敌方。
int lordStance;
// ==================== 第五批武将（标准版补齐）回合状态 ====================
bool usedShaThisTurn; // 本回合是否使用或打出过【杀】（吕蒙【克己】判定）
int rendenGiven;      // 【刘备·仁德】本阶段已交出的手牌数
bool rendenHealed;    // 【刘备·仁德】本阶段是否已因首次达到两张而回复过体力
bool jieyinUsed;      // 【孙尚香·结姻】本回合是否已发动
bool qingnangUsed;    // 【华佗·青囊】本回合是否已发动
bool lijianUsed;      // 【貂蝉·离间】本回合是否已发动
bool fanjianUsed;     // 【周瑜·反间】本回合是否已发动
bool jijiangTried;    // AI：【刘备·激将】本回合是否已尝试发动（避免重复刷日志）
int aiTriedMask;      // AI：本回合已尝试过的主动技能位掩码（AiTriedBit：1仁德 2结姻 4青囊 8离间 16反间）
AiDifficulty aiDifficulty; // AI 难度档位（默认 AI_TACTICAL；随 pflags 持久化，可逐座位指定以做 A/B 对战）
bool isAI;
int shaUsedCount;
bool zhihengUsed;
//    // 【孙权·制衡】本回合是否已发动（回合开始时重置）
// ==================== 全局记牌账本 ====================
int totalDrawn;
//       // 总过牌量：累计从牌堆摸到的牌数
int totalUsed;
//        // 累计离开手牌的牌数（使用/打出/弃置/装备/被拆/被牵/当材料）
int gainedCount;
//      // 通过【顺手牵羊】等非摸牌方式获得的牌数
int leftByType[CARD_TYPE_COUNT];
//      // 累计离开手牌的各牌型数量（含装备、被牵走、被拆）
int consumedByType[CARD_TYPE_COUNT];
//  // 累计已消耗（进入弃牌堆/打出结算/被拆）的各牌型数量
std::optional<Card> weapon;
//  // 装备区：武器实体牌（含牌型/花色/点数/属性，真牌堆守恒由实体牌直接保证）
std::optional<Card> armor;
//   // 装备区：防具实体牌
std::optional<Card> offMount;
// // 装备区：进攻马（-1）实体牌
std::optional<Card> defMount;
// // 装备区：防御马（+1）实体牌
bool chained;
//         // 【铁索连环】横置状态
bool ignoreArmorNow;
//  // 【青釭剑】：本次【杀】无视目标防具
bool isDead;
//     // [修复3] 标记是否阵亡，用于回合中提前终止
bool handFresh;
//   // UI：手牌面板刚刚打印过（避免同一屏重复打印）
int shownCount;
//   // UI：上次打印手牌面板时的手牌数
// // ==================== 距离系统 ====================
int seat;
//         // 座位号（1 号位、2 号位……），由 Game::addSeat() 登记
int team;
//         // 队伍编号：1v1 为 0/1；2v2 为 1、4 号位同队、2、3 号位同队
int distMod;
//      // 攻击方距离修正（预留：-1 坐骑；默认 0）
int defDistMod;
//   // 防守方距离修正（预留：+1 坐骑；默认 0）
Game* game;
General* general;
Player(std::string n, int health, bool ai, Game* g)
;
void gainCard(const Card& c, bool fromDraw);
void setGeneral(General* g);
std::string generalName() const;
void draw(int count);
void takeDamage(int damage, int elem = 0);
void putToDiscard(const Card& c);
//  // 将一张已消耗的牌放入弃牌堆（真牌堆循环用）
bool baguaJudge();
bool hasWeapon() const;
bool hasArmor() const;
int weaponType() const;
int armorType() const;
bool hasOffMount() const;
bool hasDefMount() const;
int offMountType() const;
int defMountType() const;
void heal(int amount);
int pickResponseCard(const std::vector<int>& cands, const std::string& prompt,
const std::vector<std::string>* tags = NULL);
bool respondWithCard(CardType requiredType, int need = 1);
// 响应一张牌（内部单次询问/打出）；need>1 时由 respondWithCard 循环调用（吕布【无双】需两张【闪】/【杀】）
bool respondOnce(CardType requiredType);
int findCard(CardType type);
int countCard(CardType type);
int totalCards();
Card takeHandCardAt(int idx, bool consumed);
void removeCard(CardType type);
bool hasJudgeCard(CardType type);
void showHandCards();
};
