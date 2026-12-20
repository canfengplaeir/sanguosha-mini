#include "simulation.h"
#include "game.h"
#include "console.h"
#include <map>
#include <iomanip>
#include <chrono>
using namespace std;

namespace {
struct GeneralStat {
    int games = 0;
    int wins = 0;
};
}

void runAiSelfPlaySimulation() {
    cout << "\n========== AI vs AI 静默模拟 ==========" << endl;
    cout << "  模拟局数 (1~500，0=返回): ";
    int n = 0; bool eof = false;
    if (!menuReadChoice(0, 500, n, eof) || n == 0) { cout << "  已取消。" << endl; return; }
    cout << "  模拟模式:" << endl;
    for (int i = 0; i < ModeRegistry::count(); ++i) {
        cout << "   " << (i + 1) << ". " << ModeRegistry::get(i)->name() << endl;
    }
    cout << "  输入: ";
    int mi = 0;
    if (!menuReadChoice(1, ModeRegistry::count(), mi, eof)) mi = 1;
    GameMode* simMode = ModeRegistry::get(mi - 1);
    // 【修复】自动生成的种子此前直接用时钟计数（可达数十亿），超出可输入上限 999999，
    // 导致把打印出的种子重新输入时被判“输入无效”。现在自动种子也落在可输入区间内。
    const int SEED_MAX = 999999999;
    cout << "  随机种子 (0=按当前时间随机，1~999999999 可复现): ";
    int seed = 0;
    if (!menuReadChoice(0, SEED_MAX, seed, eof)) return;
    unsigned useed = (seed == 0)
        ? (unsigned)((unsigned long long)std::chrono::high_resolution_clock::now().time_since_epoch().count()
                     % (unsigned long long)SEED_MAX + 1ULL)
        : (unsigned)seed;
    map<string, GeneralStat> stats;
    int totalTurns = 0;
    int firstWins = 0, secondWins = 0, draws = 0;
    bool isTeam = (simMode != NULL && simMode->teamMode());
    bool isIdentity = (simMode != NULL && simMode->identityMode());
    int lordWins = 0, rebelWins = 0, renegadeWins = 0; // 身份局：各阵营胜场

    for (int i = 0; i < n; ++i) {
        // 每局独立派生种子：同主种子可复现整批，也能单独定位/复现第 i 局
        std::uint64_t gameSeed = deriveSeed((std::uint64_t)useed, (std::uint64_t)i);
        Game game(gameSeed);
        game.modePreset = true;   // 跳过模式询问
        game.setMode(simMode);
        game.forceAllAI = true;   // 所有座位都按 AI 处理（2v2 四个座位全部 AI）
        game.p1->isAI = true;
        game.p2->isAI = true;
        Player* winner = NULL;
        int turns = 0;
        vector<string> generals;
        vector<int> teams;
        vector<int> identities;
        int identityWin = IDW_NONE;
        {
            ScopedSilentOutput cap; // 零开销静默输出（v1.4.0：NullStreambuf，不分配/不拼接字符串）
            winner = game.run();
            turns = game.turnNo;
            identityWin = game.identityWinner();
            for (size_t k = 0; k < game.seatOrder.size(); ++k) {
                generals.push_back(game.seatOrder[k]->generalName());
                teams.push_back(game.seatOrder[k]->team);
                identities.push_back((int)game.seatOrder[k]->identity);
            }
        }
        totalTurns += turns;
        for (size_t k = 0; k < generals.size(); ++k) stats[generals[k]].games++;
        if (isIdentity) {
            if (identityWin == IDW_NONE) draws++;
            else if (identityWin == IDW_LORD_SIDE) lordWins++;
            else if (identityWin == IDW_REBELS) rebelWins++;
            else if (identityWin == IDW_RENEGADE) renegadeWins++;
            for (size_t k = 0; k < generals.size(); ++k) {
                bool win = false;
                if (identityWin == IDW_LORD_SIDE) win = (identities[k] == ID_LORD || identities[k] == ID_LOYALIST);
                else if (identityWin == IDW_REBELS) win = (identities[k] == ID_REBEL);
                else if (identityWin == IDW_RENEGADE) win = (identities[k] == ID_RENEGADE);
                if (win) stats[generals[k]].wins++;
            }
        } else if (winner == NULL) {
            draws++;
        } else {
            bool blueWin = (winner->team == 0);
            if (blueWin) firstWins++; else secondWins++;
            for (size_t k = 0; k < generals.size(); ++k) {
                bool win = isTeam ? (teams[k] == winner->team) : (game.seatOrder[k] == winner);
                if (win) stats[generals[k]].wins++;
            }
        }
    }

    cout << "\n────────── 模拟结果（共 " << n << " 局，种子 " << useed << "，模式【"
         << (simMode != NULL ? simMode->name() : string("1v1 单挑")) << "】）──────────" << endl;
    if (isIdentity) {
        cout << "  主公+忠臣方胜: " << lordWins << " 局 (" << fixed << setprecision(1)
             << (100.0 * lordWins / n) << "%)   反贼方胜: " << rebelWins << " 局 ("
             << (100.0 * rebelWins / n) << "%)   内奸胜: " << renegadeWins << " 局 ("
             << (100.0 * renegadeWins / n) << "%)   平局: " << draws << " 局" << endl;
    } else if (isTeam) {
        cout << "  蓝队（1/4 号位）胜: " << firstWins << " 局 (" << fixed << setprecision(1)
             << (100.0 * firstWins / n) << "%)   红队（2/3 号位）胜: " << secondWins << " 局 ("
             << (100.0 * secondWins / n) << "%)   平局: " << draws << " 局" << endl;
    } else {
        cout << "  先手（玩家1）胜: " << firstWins << " 局 (" << fixed << setprecision(1)
             << (100.0 * firstWins / n) << "%)   后手（电脑）胜: " << secondWins << " 局 ("
             << (100.0 * secondWins / n) << "%)   平局: " << draws << " 局" << endl;
    }
    cout << "  平均回合数: " << fixed << setprecision(2) << (double)totalTurns / n << endl;
    cout << "\n  " << left << setw(12) << "武将" << setw(8) << "出场" << setw(8) << "胜场" << setw(9) << "胜率" << endl;
    cout << "  " << string(37, '-') << endl;
    for (map<string, GeneralStat>::iterator it = stats.begin(); it != stats.end(); ++it) {
        const GeneralStat& st = it->second;
        double rate = st.games > 0 ? 100.0 * st.wins / st.games : 0.0;
        cout << "  " << left << setw(12) << it->first << setw(8) << st.games
             << setw(8) << st.wins << fixed << setprecision(1) << rate << "%" << endl;
    }
    cout << "─────────────────────────────────────" << endl;
}
