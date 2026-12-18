#include "mode.h"
#include "player.h"
#include "game.h"
using namespace std;

// ==================== 模式钩子默认实现（需要 Game 完整定义） ====================
void GameMode::onGameStart(Game* g) { (void)g; }
bool GameMode::isGameOver(Game* g) {
if (g == NULL) return false;
if (g->teamMode) {
// 2v2：任意一队全灭即分出胜负
return g->teamWiped(0) || g->teamWiped(1);
}
return g->p1->isDead || g->p1->hp <= 0 || g->p2->isDead || g->p2->hp <= 0;
}
Player* GameMode::pickWinner(Game* g) {
if (g == NULL) return NULL;
if (g->teamMode) {
if (g->teamWiped(0) && g->teamWiped(1)) return NULL; // 同归于尽：平局
std::vector<Player*> alive = g->alivePlayers();
int winTeam = g->teamWiped(0) ? 1 : 0;
for (size_t i = 0; i < alive.size(); ++i) {
if (alive[i]->team == winTeam) return alive[i];
}
return NULL;
}
bool p1Out = (g->p1->isDead || g->p1->hp <= 0);
bool p2Out = (g->p2->isDead || g->p2->hp <= 0);
if (p1Out && p2Out) return NULL; // 双方同归于尽：平局
if (p1Out) return g->p2;
if (p2Out) return g->p1;
return NULL;
}
void GameMode::onGameEnd(Game* g, Player* winner) { (void)g; (void)winner; }

// ==================== 身份局（5 / 8 人）胜负 ====================
bool ModeIdentity::isGameOver(Game* g) {
if (g == NULL) return false;
if (g->identityWinner() != IDW_NONE) return true;
if (g->aliveSeatCount() == 0) return true; // 全员阵亡平局
if (g->lordPlayer != NULL && g->lordPlayer->isDead) return true; // 主公阵亡游戏立即结束
return false;
}

Player* ModeIdentity::pickWinner(Game* g) {
if (g == NULL) return NULL;
int iw = g->identityWinner();
if (iw == IDW_NONE) return NULL;
Player* fallback = NULL;
for (size_t i = 0; i < g->seatOrder.size(); ++i) {
Player* p = g->seatOrder[i];
if (p == NULL || p->isDead) continue;
bool win = false;
if (iw == IDW_LORD_SIDE) win = (p->identity == ID_LORD || p->identity == ID_LOYALIST);
else if (iw == IDW_REBELS) win = (p->identity == ID_REBEL);
else if (iw == IDW_RENEGADE) win = (p->identity == ID_RENEGADE);
if (!win) continue;
if (p->identity == ID_LORD) return p; // 主公方胜优先返回主公作为代表
if (fallback == NULL) fallback = p;
}
return fallback;
}
