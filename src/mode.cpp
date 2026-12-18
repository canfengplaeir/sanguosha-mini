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
