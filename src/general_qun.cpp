// ==================== 武将模块 · 群势力（4 名）：吕布 / 袁术 / 华佗 / 貂蝉（v1.2.12 从 general.h/general.cpp 拆出） ====================
// 具体派生类仅在本文件可见；外部通过 general.h 的工厂声明与 GeneralRegistry 访问。
#include "general.h"
#include "player.h"
#include "game.h"
#include "console.h"
using namespace std;

// ==================== 武将类定义 ====================
// 吕布：无双——锁定技，你使用的【杀】需两张【闪】才能抵消；与你进行【决斗】的角色每次需打出两张【杀】
class GeneralLvBu : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_WUSHUANG); }
virtual std::string name() const { return "吕布"; }
virtual int faction() const { return 0; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("无双"); return v; }
virtual std::string desc() const { return "无双（锁定技）：你使用的【杀】需两张【闪】才能抵消；与你进行【决斗】的角色每次需打出两张【杀】"; }
virtual int aiThreatMod() const { return 6; } // 伪强命，优先压制
};

// 袁术：庸肆（锁定技：摸牌阶段多摸 X 张、弃牌阶段开始时须弃 X 张，X=场上存活势力数）+ 伪帝（本作无主公，仅作标识）
class GeneralYuanShu : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_YONGSI | SKILL_WEIDI); }
virtual std::string name() const { return "袁术"; }
virtual int faction() const { return 0; }
virtual int maxHp() const { return 4; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("庸肆"); v.push_back("伪帝"); return v; }
virtual std::string desc() const { return "庸肆（锁定技）：摸牌阶段你多摸 X 张牌，弃牌阶段开始时你须弃置 X 张牌（含手牌与装备区，不足则全弃；X 为场上存活势力数）；伪帝（锁定技）：你视为拥有当前主公的主公技（主公为刘备/曹操/孙权时分别获得【激将】/【护驾】/【救援】）"; }
virtual int aiThreatMod() const { return 2; } // 每回合过牌量更大
};

// 华佗：急救（你的回合外，可将一张红色手牌当【桃】使用）+ 青囊（出牌阶段限一次，弃一张手牌令一名已受伤角色回复1点体力）
class GeneralHuaTuo : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_JIJIU | SKILL_QINGNANG); }
virtual std::string name() const { return "华佗"; }
virtual int faction() const { return 0; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("急救"); v.push_back("青囊"); return v; }
virtual std::string desc() const { return "急救：你的回合外，你可以将一张红色牌（手牌或装备区）当【桃】使用；青囊：出牌阶段限一次，你可以弃置一张手牌并选择一名已受伤的角色，令其回复1点体力（快捷键 q）"; }
virtual int aiThreatMod() const { return 3; } // 治疗型武将
virtual std::string activeSkillKey() const { return "q"; }
virtual std::string activeSkillName() const { return "青囊"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
};

// 貂蝉：离间（出牌阶段限一次，弃一张牌令两名男性角色决斗）+ 闭月（结束阶段开始时摸一张牌）
class GeneralDiaoChan : public StandardGeneral {
public:
virtual std::uint64_t skillFlags() const override { return (std::uint64_t)(SKILL_LIJIAN | SKILL_BIYUE | SKILL_FEMALE); }
virtual std::string name() const { return "貂蝉"; }
virtual int faction() const { return 0; }
virtual int maxHp() const { return 3; }
virtual std::vector<std::string> skillNames() const { std::vector<std::string> v; v.push_back("离间"); v.push_back("闭月"); return v; }
virtual std::string desc() const { return "离间：出牌阶段限一次，你可以弃置一张牌并选择两名男性角色，令其中一名男性角色视为对另一名男性角色使用一张【决斗】（此【决斗】不能被【无懈可击】响应，快捷键 l）；闭月：结束阶段开始时，你可以摸一张牌"; }
virtual int aiThreatMod() const { return 3; }
virtual std::string activeSkillKey() const { return "l"; }
virtual std::string activeSkillName() const { return "离间"; }
virtual bool useActiveSkill(Player* self, Player* opponent, Game* g);
virtual void onEndPhase(Player* self, Player* opponent);
};

// ==================== 技能实现（需要 Game 完整定义） ====================
// —— 华佗【青囊】 ——
bool GeneralHuaTuo::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useQingnangSkill(self);
}

// —— 貂蝉【离间】/【闭月】 ——
bool GeneralDiaoChan::useActiveSkill(Player* self, Player* opponent, Game* g) {
(void)opponent;
if (g == NULL) return false;
return g->useLijianSkill(self);
}

void GeneralDiaoChan::onEndPhase(Player* self, Player* opponent) {
(void)opponent;
if (self == NULL || self->game == NULL || self->isDead) return;
if (self->general == NULL || !self->general->isBiyue()) return;
Game* g = self->game;
bool use = false;
if (self->isAI) {
use = true;
cout << "AI 技能【闭月】：" << self->name << " 结束阶段开始时摸一张牌。" << endl;
} else {
use = g->skillConfirm(self, "结束阶段开始时：是否发动【闭月】摸一张牌?");
}
if (use) self->draw(1);
else cout << "  " << self->name << " 放弃发动【闭月】。" << endl;
}

// ==================== 工厂函数（GeneralRegistry::Holder 按固定下标调用） ====================
std::unique_ptr<General> createGeneralLvBu() { return std::unique_ptr<General>(new GeneralLvBu()); }
std::unique_ptr<General> createGeneralYuanShu() { return std::unique_ptr<General>(new GeneralYuanShu()); }
std::unique_ptr<General> createGeneralHuaTuo() { return std::unique_ptr<General>(new GeneralHuaTuo()); }
std::unique_ptr<General> createGeneralDiaoChan() { return std::unique_ptr<General>(new GeneralDiaoChan()); }
