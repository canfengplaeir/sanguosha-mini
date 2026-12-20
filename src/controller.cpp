// ==================== 玩家控制器实现（v1.4.0） ====================
#include "controller.h"
#include "game.h"
#include "ai.h"

PlayerController::~PlayerController() {}

// —— HumanConsoleController：转发既有玩家交互流程 ——
void HumanConsoleController::runPlayPhase(Game& g, Player* self, Player*& opponent) {
    if (self == NULL) return;
    g.playPhase(self, opponent);
}
bool HumanConsoleController::decideWuxie(Game& g, Player* self, Player* target, CardType t, bool asCounter) {
    (void)g; (void)self; (void)target; (void)t; (void)asCounter;
    return false; // 人类路径在 resolveWuxie 中由控制台菜单询问
}
int HumanConsoleController::decideDiscard(Game& g, Player* self) {
    (void)g; (void)self;
    return -1; // 人类弃牌走控制台交互
}

// —— AiController：按 Player::aiDifficulty 分发策略深度 ——
void AiController::runPlayPhase(Game& g, Player* self, Player*& opponent) {
    if (self == NULL) return;
    g.aiPlayPhase(self, opponent); // 内部按 AI_CASUAL / AI_STANDARD / AI_TACTICAL 分发
}
bool AiController::decideWuxie(Game& g, Player* self, Player* target, CardType t, bool asCounter) {
    return g.aiShouldUseWuxie(self, target, t, asCounter); // 内部按难度分发
}
int AiController::decideDiscard(Game& g, Player* self) {
    if (self == NULL) return -1;
    if (self->aiDifficulty == AI_TACTICAL) return g.aiPickDiscardIndex(self);
    return g.aiPickDiscardIndexBasic(self, self->aiDifficulty == AI_STANDARD);
}

// 控制器单例（函数内静态对象：不依赖跨翻译单元静态构造顺序，也无额外内存分配）
PlayerController& Game::controllerFor(Player* p) {
    static HumanConsoleController human;
    static AiController ai;
    if (p != NULL && p->isAI) return ai;
    return human;
}
