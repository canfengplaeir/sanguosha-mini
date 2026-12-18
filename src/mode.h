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

class Player;
// ==================== 模式接口（预留扩展） ====================
// 一套规则参数 + 流程钩子。新增模式只需继承 GameMode 并在 ModeRegistry 里登记。
// 已接入的规则参数：开局发牌数、摸牌阶段摸牌数、弃牌上限加成、每回合【杀】次数上限。
// 流程钩子：onGameStart / isGameOver / pickWinner / onGameEnd（默认实现在 class Game 之后）。
class Game;
class GameMode {
public:
virtual ~GameMode() {}
virtual std::string name() const { return "1v1 单挑"; }
virtual std::string desc() const { return "标准规则"; }
virtual int initialHand(bool firstPlayer) const { return firstPlayer ? 3 : 4; }
// 按座位号给开局手牌数（默认：1 号位=先手，其余=后手）；2v2 可覆写为逐座位配置
virtual int initialHandForSeat(int seat) const { return initialHand(seat == 1); }
virtual int drawCount() const { return 2; }
virtual int handLimitBonus() const { return 0; }
virtual int shaLimit() const { return 1; }   // 每回合可使用的【杀】次数（【诸葛连弩】无视此限制）
virtual int playerCount() const { return 2; } // 座位数：1v1=2，2v2=4
virtual bool teamMode() const { return false; }   // 是否为队伍模式（2v2：1、4 号位一队，2、3 号位一队）
virtual bool identityMode() const { return false; } // 是否为身份局（5/8 人，主公+忠臣/反贼/内奸）
virtual bool withMounts() const { return false; } // 牌堆是否加入官方 7 张坐骑
virtual int distanceBonus() const { return 0; } // 模式整体距离修正（预留：远距离/多人模式）
virtual void onGameStart(Game* g);
virtual bool isGameOver(Game* g);
virtual Player* pickWinner(Game* g);
virtual void onGameEnd(Game* g, Player* winner);
};
// 默认模式：标准 1v1 单挑
class ModeDuel : public GameMode {
public:
virtual std::string name() const { return "1v1 单挑"; }
virtual std::string desc() const { return "先手3张/后手4张，摸2张，弃牌上限=体力，每回合1张【杀】"; }
};
// 无限火力：先手起始 2 张，每回合摸 3 张，【杀】无次数限制
class ModeBarrage : public GameMode {
public:
virtual std::string name() const { return "无限火力"; }
virtual std::string desc() const { return "先手起始2张/后手4张，每回合摸3张，弃牌上限=体力+1，每回合【杀】不限次数"; }
virtual int initialHand(bool firstPlayer) const { return firstPlayer ? 2 : 4; }
virtual int drawCount() const { return 3; }
virtual int handLimitBonus() const { return 1; }
virtual int shaLimit() const { return 99; }
};
// 2v2 团队战：4 个座位、1/4 号位一队、2/3 号位一队；牌堆加入官方 7 张坐骑（160 张）
class ModeTeam2v2 : public GameMode {
public:
virtual std::string name() const { return "2v2 团队战"; }
virtual std::string desc() const {
return "4 人 2v2（1/4 号位一队，2/3 号位一队），开局 1号位3张 / 4号位5张 / 2、3号位各4张，牌堆 160 张含坐骑，距离按座次计算";
}
virtual int initialHand(bool firstPlayer) const { (void)firstPlayer; return 4; }
virtual int initialHandForSeat(int seat) const {
// 座位平衡：先手方（1 号位）少拿 1 张（3 张），其队友（4 号位，最后行动）多拿 1 张（5 张）；对手 2、3 号位各 4 张
if (seat == 1) return 3;
if (seat == 4) return 5;
return 4;
}
virtual int playerCount() const { return 4; }
virtual bool teamMode() const { return true; }
virtual bool withMounts() const { return true; }
};
// 身份局（5 人 / 8 人）：自由混战 + 隐藏身份；主公身份公开，其余身份仅在结算时揭示。
// 胜负由 Game::identityWinner() 判定：主公+忠臣胜 / 反贼胜 / 内奸胜。
// 说明：AI 默认按“公开信息视角”决策（只看主公公开身份与公开行为形成的 lordStance 信念，
// 不读取其他角色的真实身份；Game::omniscientAI=true 可切回全知视角），玩家界面只公开主公。
class ModeIdentity : public GameMode {
public:
explicit ModeIdentity(int count = 5) : n(count) {}
virtual std::string name() const { return n >= 8 ? "身份局·8人" : "身份局·5人"; }
virtual std::string desc() const {
return n >= 8
? "8 人身份局（1主公 2忠臣 4反贼 1内奸），每人开局 4 张，军争 160 张牌堆（含坐骑）"
: "5 人身份局（1主公 1忠臣 2反贼 1内奸），每人开局 4 张，军争 160 张牌堆（含坐骑）";
}
virtual int initialHand(bool firstPlayer) const { (void)firstPlayer; return 4; }
virtual int initialHandForSeat(int seat) const { (void)seat; return 4; }
virtual int playerCount() const { return n; }
virtual bool identityMode() const { return true; }
virtual bool withMounts() const { return true; }
virtual bool isGameOver(Game* g);
virtual Player* pickWinner(Game* g);
private:
int n;
};
// 模式注册表：与武将注册表同理，统一持有并在退出时释放
class ModeRegistry {
public:
static std::vector<std::unique_ptr<GameMode> >& all() { return holder().list; }
static int count() { return (int)all().size(); }
static GameMode* get(int idx) {
std::vector<std::unique_ptr<GameMode> >& list = all();
if (list.empty()) return NULL;
if (idx < 0 || idx >= (int)list.size()) return list[0].get();
return list[idx].get();
}
// 登记一个新模式（预留扩展入口）：所有权交给注册表
static void registerMode(std::unique_ptr<GameMode> m) { if (m) all().push_back(std::move(m)); }
private:
struct Holder {
std::vector<std::unique_ptr<GameMode> > list;
Holder() {
list.push_back(std::unique_ptr<GameMode>(new ModeDuel()));
list.push_back(std::unique_ptr<GameMode>(new ModeBarrage()));
list.push_back(std::unique_ptr<GameMode>(new ModeTeam2v2()));
list.push_back(std::unique_ptr<GameMode>(new ModeIdentity(5)));
list.push_back(std::unique_ptr<GameMode>(new ModeIdentity(8)));
}
};
static Holder& holder() { static Holder h; return h; }
};
