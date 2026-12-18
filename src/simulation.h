#pragma once

// 主菜单调试入口：AI vs AI 静默模拟 N 局
// 全部对局输出由 ScopedCoutCapture 吞掉，只输出汇总统计：
// 各武将出场/胜率、平均回合数、先手（玩家1）胜率。
void runAiSelfPlaySimulation();
