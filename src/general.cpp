// ==================== 武将公共模块：基类默认实现 / 无名武将 / 注册表 / 武将池（v1.2.12 按势力拆分） ====================
#include "general.h"
#include "player.h"
#include "game.h"
#include "console.h"
using namespace std;

// ==================== 武将基类默认实现（需要 Game 完整定义） ====================
bool General::onShaTargeted(Player* self, Player* target, Game* g) {
(void)self; (void)target; (void)g;
return false;
}
// 基类默认：没有主动技能
bool General::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)self; (void)opponent; (void)g;
return false;
}

// 默认武将：无技能、5 体力（0 号占位，不进标将池）
class GeneralNone : public General {
public:
virtual std::string name() const { return "无名武将"; }
virtual int maxHp() const { return 5; }
virtual std::string desc() const { return "无技能（武将接口预留），体力上限 5"; }
};

std::unique_ptr<General> createGeneralNone() { return std::unique_ptr<General>(new GeneralNone()); }

// ==================== 武将注册表：按固定下标 0..27 调用工厂注册 ====================
// 所有具名武将实现分布在 general_shu.cpp / general_wu.cpp / general_wei.cpp / general_qun.cpp；
// 下标顺序严格锁定（快照 generalIdx、选将池与测试均依赖该顺序），不要调整 push_back 次序。
GeneralRegistry::Holder::Holder() {
list.push_back(createGeneralNone()); // 0  无名武将
list.push_back(createGeneralGuanYu()); // 1  蜀 关羽
list.push_back(createGeneralZhangFei()); // 2  蜀 张飞
list.push_back(createGeneralZhaoYun()); // 3  蜀 赵云
list.push_back(createGeneralMaChao()); // 4  蜀 马超
list.push_back(createGeneralHuangZhong()); // 5  蜀 黄忠
list.push_back(createGeneralSunQuan()); // 6  吴 孙权
list.push_back(createGeneralGanNing()); // 7  吴 甘宁
list.push_back(createGeneralHuangGai()); // 8  吴 黄盖
list.push_back(createGeneralZhenJi()); // 9  魏 甄姬
list.push_back(createGeneralGuoJia()); // 10 魏 郭嘉
list.push_back(createGeneralCaoCao()); // 11 魏 曹操
list.push_back(createGeneralZhangLiao()); // 12 魏 张辽
list.push_back(createGeneralZhugeLiang()); // 13 蜀 诸葛亮
list.push_back(createGeneralLvBu()); // 14 群 吕布
list.push_back(createGeneralXiahouDun()); // 15 魏 夏侯惇
list.push_back(createGeneralLuXun()); // 16 吴 陆逊
list.push_back(createGeneralSimaYi()); // 17 魏 司马懿
list.push_back(createGeneralXuChu()); // 18 魏 许褚
list.push_back(createGeneralDaQiao()); // 19 吴 大乔
list.push_back(createGeneralYuanShu()); // 20 群 袁术
list.push_back(createGeneralLiuBei()); // 21 蜀 刘备
list.push_back(createGeneralHuangYueYing()); // 22 蜀 黄月英
list.push_back(createGeneralSunShangXiang()); // 23 吴 孙尚香
list.push_back(createGeneralLvMeng()); // 24 吴 吕蒙
list.push_back(createGeneralHuaTuo()); // 25 群 华佗
list.push_back(createGeneralDiaoChan()); // 26 群 貂蝉
list.push_back(createGeneralZhouYu()); // 27 吴 周瑜
}
GeneralRegistry::Holder& GeneralRegistry::holder() { static Holder h; return h; }

// ==================== 武将池：随机抽取候选武将 ====================
vector<int> GeneralPoolRegistry::drawFromPool(Rng& rng, GeneralPool* pool, int k) {
vector<int> pick;
if (pool == NULL || k <= 0 || pool->members.empty()) return pick;
vector<int> tmp = pool->members;
for (int i = (int)tmp.size() - 1; i > 0; --i) {
int j = rng.below(i + 1);
if (j != i) swap(tmp[i], tmp[j]);
}
int n = (k < (int)tmp.size()) ? k : (int)tmp.size();
for (int i = 0; i < n; ++i) pick.push_back(tmp[i]);
return pick;
}
