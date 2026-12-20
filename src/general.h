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

#include "rng.h"
#include "card.h"
class Player;
class Game;

// —— 技能标识（v1.4.0 收口为位标志：新增武将只需覆写一行 skillFlags()）——
enum SkillFlag : std::uint64_t {
    SKILL_TIANDU = 1ULL << 0, // 郭嘉【天妒】
    SKILL_QINGGUO = 1ULL << 1, // 甄姬【倾国】
    SKILL_ZHIHENG = 1ULL << 2, // 孙权【制衡】
    SKILL_KUROU = 1ULL << 3, // 黄盖【苦肉】
    SKILL_QIXI = 1ULL << 4, // 甘宁【奇袭】
    SKILL_YIJI = 1ULL << 5, // 郭嘉【遗计】
    SKILL_JIANXIONG = 1ULL << 6, // 曹操【奸雄】
    SKILL_TUXI = 1ULL << 7, // 张辽【突袭】
    SKILL_GUANXING = 1ULL << 8, // 诸葛亮【观星】
    SKILL_KONGCHENG = 1ULL << 9, // 诸葛亮【空城】
    SKILL_WUSHUANG = 1ULL << 10, // 吕布【无双】
    SKILL_GANGLIE = 1ULL << 11, // 夏侯惇【刚烈】
    SKILL_QIANXUN = 1ULL << 12, // 陆逊【谦逊】
    SKILL_LIANYING = 1ULL << 13, // 陆逊【连营】
    SKILL_FANKUI = 1ULL << 14, // 司马懿【反馈】
    SKILL_GUICAI = 1ULL << 15, // 司马懿【鬼才】
    SKILL_LUOYI = 1ULL << 16, // 许褚【裸衣】
    SKILL_GUOSE = 1ULL << 17, // 大乔【国色】
    SKILL_LIULI = 1ULL << 18, // 大乔【流离】
    SKILL_YONGSI = 1ULL << 19, // 袁术【庸肆】
    SKILL_WEIDI = 1ULL << 20, // 袁术【伪帝】
    SKILL_RENDE = 1ULL << 21, // 刘备【仁德】
    SKILL_JIJIANG = 1ULL << 22, // 刘备【激将】
    SKILL_HUJIA = 1ULL << 23, // 曹操【护驾】
    SKILL_JIUYUAN = 1ULL << 24, // 孙权【救援】
    SKILL_JIZHI = 1ULL << 25, // 黄月英【集智】
    SKILL_QICAI = 1ULL << 26, // 黄月英【奇才】
    SKILL_JIEYIN = 1ULL << 27, // 孙尚香【结姻】
    SKILL_XIAOJI = 1ULL << 28, // 孙尚香【枭姬】
    SKILL_KEJI = 1ULL << 29, // 吕蒙【克己】
    SKILL_JIJIU = 1ULL << 30, // 华佗【急救】
    SKILL_QINGNANG = 1ULL << 31, // 华佗【青囊】
    SKILL_LIJIAN = 1ULL << 32, // 貂蝉【离间】
    SKILL_BIYUE = 1ULL << 33, // 貂蝉【闭月】
    SKILL_YINGZI = 1ULL << 34, // 周瑜【英姿】
    SKILL_FANJIAN = 1ULL << 35, // 周瑜【反间】
    SKILL_FEMALE = 1ULL << 36 // 性别（女性武将覆写为 true；结姻/离间判定用）
};
class General {
public:
virtual ~General() {}
virtual std::string name() const { return "无名武将"; }
virtual int maxHp() const { return 5; }
virtual std::vector<std::string> skillNames() const { return std::vector<std::string>(); }
virtual std::string desc() const { return "无技能"; }
// —— 技能：牌型转化与【杀】相关 ——
virtual int shaLimit() const { return 1; }                                // 每回合【杀】次数上限（咆哮=99）
virtual bool canActAsSha(const Card& c) const { (void)c; return false; }   // 可当【杀】使用/打出
virtual bool canConvertFromEquip() const { return false; }                 // 是否可用装备区的牌“当杀”（官方：关羽【武圣】）
virtual bool canActAsShan(const Card& c) const { (void)c; return false; }  // 可当【闪】打出
virtual std::string convertTag() const { return ""; }                          // 转化技能名（用于提示）
virtual std::string shanTag() const { return convertTag(); }                   // 把牌当【闪】时的技能名（甄姬【倾国】）
// 单一虚函数返回技能位向量；以下 isX()/hasX() 均为非虚内联转发器（调用点保持不变）
virtual std::uint64_t skillFlags() const { return 0; }
bool hasSkill(SkillFlag f) const { return (skillFlags() & (std::uint64_t)f) != 0; }
bool hasTiandu() const { return hasSkill(SKILL_TIANDU); }
bool isQingguo() const { return hasSkill(SKILL_QINGGUO); }
bool isZhiheng() const { return hasSkill(SKILL_ZHIHENG); }
bool isKurou() const { return hasSkill(SKILL_KUROU); }
bool isQixi() const { return hasSkill(SKILL_QIXI); }
bool hasYiji() const { return hasSkill(SKILL_YIJI); }
bool isJianxiong() const { return hasSkill(SKILL_JIANXIONG); }
bool isTuxi() const { return hasSkill(SKILL_TUXI); }
bool hasGuanxing() const { return hasSkill(SKILL_GUANXING); }
bool hasKongcheng() const { return hasSkill(SKILL_KONGCHENG); }
bool isWushuang() const { return hasSkill(SKILL_WUSHUANG); }
bool isGanglie() const { return hasSkill(SKILL_GANGLIE); }
bool hasQianxun() const { return hasSkill(SKILL_QIANXUN); }
bool hasLianying() const { return hasSkill(SKILL_LIANYING); }
bool isFankui() const { return hasSkill(SKILL_FANKUI); }
bool isGuicai() const { return hasSkill(SKILL_GUICAI); }
bool isLuoyi() const { return hasSkill(SKILL_LUOYI); }
bool hasGuose() const { return hasSkill(SKILL_GUOSE); }
bool hasLiuli() const { return hasSkill(SKILL_LIULI); }
bool isYongsi() const { return hasSkill(SKILL_YONGSI); }
bool hasWeidi() const { return hasSkill(SKILL_WEIDI); }
bool isRende() const { return hasSkill(SKILL_RENDE); }
bool hasJijiang() const { return hasSkill(SKILL_JIJIANG); }
bool hasHujia() const { return hasSkill(SKILL_HUJIA); }
bool hasJiuyuan() const { return hasSkill(SKILL_JIUYUAN); }
bool hasJizhi() const { return hasSkill(SKILL_JIZHI); }
bool hasQicai() const { return hasSkill(SKILL_QICAI); }
bool isJieyin() const { return hasSkill(SKILL_JIEYIN); }
bool hasXiaoji() const { return hasSkill(SKILL_XIAOJI); }
bool isKeji() const { return hasSkill(SKILL_KEJI); }
bool isJijiu() const { return hasSkill(SKILL_JIJIU); }
bool isQingnang() const { return hasSkill(SKILL_QINGNANG); }
bool isLijian() const { return hasSkill(SKILL_LIJIAN); }
bool isBiyue() const { return hasSkill(SKILL_BIYUE); }
bool hasYingzi() const { return hasSkill(SKILL_YINGZI); }
bool isFanjian() const { return hasSkill(SKILL_FANJIAN); }
bool isFemale() const { return hasSkill(SKILL_FEMALE); }
// 势力（袁术【庸肆】统计场上存活势力数用）：0=群 1=魏 2=蜀 3=吴
virtual int faction() const { return 0; }
// —— 武将池 / AI 评估 ——
virtual bool inStandardPool() const { return false; }                     // 是否属于「标将池」（开局随机 5 选 1 的候选来源）
virtual int aiThreatMod() const { return 0; }                             // 2v2 AI 威胁评估修正（正=优先集火，负=暂缓处理）
// —— 出牌阶段主动技能（先手发动；玩家按快捷键，AI 在出牌阶段自动判断）——
virtual std::string activeSkillKey() const { return ""; }                      // 快捷键（单个小写字母）
virtual std::string activeSkillName() const { return ""; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
// 计算距离时的修正（马术 = -1；未来可扩展其他距离类技能）
virtual int distMod() const { return 0; }
// 使用【杀】指定目标后触发；返回 true 表示此【杀】不能被【闪】响应（铁骑 / 烈弓）
virtual bool onShaTargeted(Player* self, Player* target, Game* g);
// —— 接管型钩子 ——
virtual bool onDrawPhase(Player* self, Player* opponent) { (void)self; (void)opponent; return false; }
virtual bool onPlayPhase(Player* self, Player* opponent) { (void)self; (void)opponent; return false; }
virtual bool onDiscardPhase(Player* self, Player* opponent) { (void)self; (void)opponent; return false; }
virtual bool onDying(Player* dying, Player* rescuer) { (void)dying; (void)rescuer; return false; }
// —— 通知型钩子 ——
virtual void onTurnStart(Player* self, Player* opponent) { (void)self; (void)opponent; }
virtual void onEndPhase(Player* self, Player* opponent) { (void)self; (void)opponent; } // 结束阶段开始时（貂蝉【闭月】）
virtual void onDamaged(Player* victim, int damage, int elem) { (void)victim; (void)damage; (void)elem; }
// 失去最后一张手牌后（陆逊【连营】）
virtual void onLoseLastHandCard(Player* self) { (void)self; }
virtual void onCardUsed(Player* user, const Card& card, Player* target) { (void)user; (void)card; (void)target; }
};

// 标准版具名武将基类：默认属于「标将池」（无名武将占位不算；将来扩展包武将继承 General 并覆盖 inStandardPool）
class StandardGeneral : public General {
public:
virtual bool inStandardPool() const { return true; }
};

// ==================== 具名武将工厂声明（v1.2.12 按势力拆分实现） ====================
// 具体派生类定义位于 general_shu.cpp / general_wu.cpp / general_wei.cpp / general_qun.cpp；
// 外部只通过 GeneralRegistry / GeneralPoolRegistry 与 General 虚接口访问；
// GeneralRegistry::Holder 在 general.cpp 中按固定下标 0..27 调用这些工厂，注册顺序即快照 generalIdx 依赖的稳定顺序。
std::unique_ptr<General> createGeneralNone();           // 0  无名武将占位（general.cpp）
// —— 蜀（下标 1,2,3,4,5,13,21,22；general_shu.cpp）——
std::unique_ptr<General> createGeneralGuanYu();        // 1
std::unique_ptr<General> createGeneralZhangFei();      // 2
std::unique_ptr<General> createGeneralZhaoYun();       // 3
std::unique_ptr<General> createGeneralMaChao();        // 4
std::unique_ptr<General> createGeneralHuangZhong();    // 5
std::unique_ptr<General> createGeneralZhugeLiang();    // 13
std::unique_ptr<General> createGeneralLiuBei();        // 21
std::unique_ptr<General> createGeneralHuangYueYing();  // 22
// —— 吴（下标 6,7,8,16,19,23,24,27；general_wu.cpp）——
std::unique_ptr<General> createGeneralSunQuan();       // 6
std::unique_ptr<General> createGeneralGanNing();       // 7
std::unique_ptr<General> createGeneralHuangGai();      // 8
std::unique_ptr<General> createGeneralLuXun();         // 16
std::unique_ptr<General> createGeneralDaQiao();        // 19
std::unique_ptr<General> createGeneralSunShangXiang(); // 23
std::unique_ptr<General> createGeneralLvMeng();        // 24
std::unique_ptr<General> createGeneralZhouYu();        // 27
// —— 魏（下标 9,10,11,12,15,17,18；general_wei.cpp）——
std::unique_ptr<General> createGeneralZhenJi();        // 9
std::unique_ptr<General> createGeneralGuoJia();        // 10
std::unique_ptr<General> createGeneralCaoCao();        // 11
std::unique_ptr<General> createGeneralZhangLiao();     // 12
std::unique_ptr<General> createGeneralXiahouDun();     // 15
std::unique_ptr<General> createGeneralSimaYi();        // 17
std::unique_ptr<General> createGeneralXuChu();         // 18
// —— 群（下标 14,20,25,26；general_qun.cpp）——
std::unique_ptr<General> createGeneralLvBu();          // 14
std::unique_ptr<General> createGeneralYuanShu();       // 20
std::unique_ptr<General> createGeneralHuaTuo();        // 25
std::unique_ptr<General> createGeneralDiaoChan();      // 26

// 武将注册表：未来新增武将时用 registerGeneral() 登记即可（由注册表统一持有并在退出时释放）
class GeneralRegistry {
public:
static std::vector<std::unique_ptr<General> >& all() { return holder().list; }
static int count() { return (int)all().size(); }
static General* get(int idx) {
std::vector<std::unique_ptr<General> >& list = all();
if (list.empty()) return NULL;
if (idx < 0 || idx >= (int)list.size()) return list[0].get();
return list[idx].get();
}
// 登记一个新武将（预留扩展入口）：所有权交给注册表
static void registerGeneral(std::unique_ptr<General> g) { if (g) all().push_back(std::move(g)); }
private:
struct Holder {
std::vector<std::unique_ptr<General> > list;
Holder(); // 定义于 general.cpp：按固定顺序 0..27 调用各势力工厂注册
};
static Holder& holder(); // 定义于 general.cpp（函数内静态对象，不依赖跨翻译单元静态构造顺序）
};


// ==================== 武将池机制 ====================
// 一个武将池 = 池名 + 武将下标列表（GeneralRegistry 中的下标）。当前只有「标将池」，
// 由所有 inStandardPool()==true 的具名武将自动组成；将来扩展新池可直接 registerPool()。
class GeneralPool {
public:
std::string poolName;
std::vector<int> members;
GeneralPool() {}
explicit GeneralPool(const std::string& n) : poolName(n) {}
void add(int idx) { if (idx >= 0) members.push_back(idx); }
int size() const { return (int)members.size(); }
};
class GeneralPoolRegistry {
public:
static std::vector<GeneralPool>& all() { return holder().pools; }
static int count() { return (int)all().size(); }
static GeneralPool* get(int idx) {
std::vector<GeneralPool>& list = all();
if (list.empty()) return NULL;
if (idx < 0 || idx >= (int)list.size()) return &list[0];
return &list[idx];
}
static GeneralPool* standard() { return get(0); } // 0 号池固定为「标将池」
static void registerPool(const GeneralPool& pool) { all().push_back(pool); }
// 从指定池中随机抽取 k 个互不重复的武将下标（Fisher-Yates 洗牌抽样）；池不足 k 个时返回全部
static std::vector<int> drawFromPool(Rng& rng, GeneralPool* pool, int k);
private:
struct Holder {
std::vector<GeneralPool> pools;
Holder() {
GeneralPool stdp("标将池");
for (int i = 0; i < GeneralRegistry::count(); ++i) {
General* g = GeneralRegistry::get(i);
if (g != NULL && g->inStandardPool()) stdp.add(i);
}
pools.push_back(stdp);
}
};
static Holder& holder() { static Holder h; return h; }
};
