#pragma once
// ==================== 玩家控制器策略层（v1.4.0） ====================
// 将“谁来做出决策”从规则内核 Game 中解耦：
//   · HumanConsoleController：人类玩家，转发既有控制台交互流程（playPhase / 菜单询问）；
//   · AiController：AI 玩家，按 Player::aiDifficulty 分发不同策略深度
//       - AI_CASUAL   休闲：基础直接出牌（无贝叶斯消元/明牌连招/最后无懈留防/弃牌协同）
//       - AI_STANDARD 标准：常规记牌 + 公开立场 + 基础技能协同（无精细连招排序与全深度无懈留牌）
//       - AI_TACTICAL 高手（默认）：完整 v1.3.0 EV 动作评分器 + 精确贝叶斯 3 维信念 + 弃牌协同
// AI 策略本身仍复用 Game 上的 ai* 实现（保证快照/确定性零变化），控制器负责分派与策略选择。
#include "player.h"

class Game;

class PlayerController {
public:
    virtual ~PlayerController();
    virtual bool isHuman() const = 0;
    virtual const char* controllerName() const = 0;
    // 出牌阶段：由控制器驱动 self 的整个出牌阶段（AI 用 aiPlayPhase，人类走控制台循环）
    virtual void runPlayPhase(Game& g, Player* self, Player*& opponent) = 0;
    // 【无懈可击】决策（仅 AI 路径调用；人类由控制台询问，返回 false）
    virtual bool decideWuxie(Game& g, Player* self, Player* target, CardType t, bool asCounter) = 0;
    // 弃牌阶段选择要弃的手牌下标（人类返回 -1 表示走控制台交互；AI 按难度返回）
    virtual int decideDiscard(Game& g, Player* self) = 0;
};

class HumanConsoleController : public PlayerController {
public:
    bool isHuman() const override { return true; }
    const char* controllerName() const override { return "human-console"; }
    void runPlayPhase(Game& g, Player* self, Player*& opponent) override;
    bool decideWuxie(Game& g, Player* self, Player* target, CardType t, bool asCounter) override;
    int decideDiscard(Game& g, Player* self) override;
};

class AiController : public PlayerController {
public:
    bool isHuman() const override { return false; }
    const char* controllerName() const override { return "ai-heuristic"; }
    void runPlayPhase(Game& g, Player* self, Player*& opponent) override;
    bool decideWuxie(Game& g, Player* self, Player* target, CardType t, bool asCounter) override;
    int decideDiscard(Game& g, Player* self) override;
};
