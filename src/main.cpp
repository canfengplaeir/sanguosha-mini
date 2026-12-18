#include "game.h"
#include "console.h"
#include "simulation.h"
using namespace std;

#ifdef _WIN32
// 不直接包含 <windows.h>，避免与工程命名空间产生符号冲突（如 byte）。
// 这里只声明需要的两个控制台 API（kernel32 默认已链接）。
extern "C" __declspec(dllimport) int __stdcall SetConsoleOutputCP(unsigned int wCodePageID);
extern "C" __declspec(dllimport) int __stdcall SetConsoleCP(unsigned int wCodePageID);
#endif

// ==================== 主函数：主菜单 ====================
int main() {
#ifdef _WIN32
    // 源码与运行时输出统一为 UTF-8：Windows 控制台切到 UTF-8 代码页（65001）
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif
    while (true) {
        cout << "\n╔══════════════════════════════════════════════════╗" << endl;
        cout << "║      三国杀 · 极简版（正式版 1.2） 主菜单         ║" << endl;
        cout << "╠══════════════════════════════════════════════════╣" << endl;
        cout << "║  1. 开始对局（玩家 vs 电脑；可选 1v1 / 无限火力 / 2v2）║" << endl;
        cout << "║  2. AI vs AI 静默模拟 N 局（统计武将胜率/回合数）  ║" << endl;
        cout << "║  0. 退出                                          ║" << endl;
        cout << "╚══════════════════════════════════════════════════╝" << endl;
        cout << "  输入: ";
        int c = -1; bool eof = false;
        if (!menuReadChoice(0, 2, c, eof) || c == 0) {
            cout << "\n游戏结束，感谢游玩！" << endl;
            break;
        }
        if (c == 2) {
            runAiSelfPlaySimulation();
            continue;
        }
        Game game;
        game.run();
        // 一方胜利后不立刻结束运行：结算面板标出胜者后回到主菜单，可再来一局
    }
    return 0;
}
