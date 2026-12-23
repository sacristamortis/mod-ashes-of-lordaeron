// Ashes of Lordaeron 5.0.2: standing with the Defilers (Arathi) and the Frostwolf clan (Alterac).
// Every quest of the two regions brings some of it; all of them together lead well into Revered. The rest of the way to
// Exalted is won only by wearing the faction's tabard and killing humanoids who are still a match for the player.
// Quests that only the Horde can do carry their share in quest_template, where the player sees it. Those that both sides can do
// are paid here, so that nobody of the Alliance is thanked by the Defilers. What a character had finished before this release is
// paid once, when he logs in (character_settings, source 'ashes-standing', remembers that and the quests paid here).
#include "Creature.h"
#include "DBCStores.h"
#include "DatabaseEnv.h"
#include "Formulas.h"
#include "Item.h"
#include "Player.h"
#include "ReputationMgr.h"
#include "ScriptMgr.h"
#include <cstdlib>
#include <set>
#include <string>
namespace
{
struct Share { uint32 quest, faction; int32 points; bool here; };      // here: paid by this file, not by the core
#include "ashes_standing_data.h"
struct Tabard { uint32 item, faction; };
constexpr Tabard Tabards[] = { { 20131, 510 }, { 19031, 729 } };
constexpr float PerKill = 15.0f;

struct State : DataMap::Base { uint32 tick = 0; bool read = false, known = false; std::set<uint32> paid; };
State* Of(Player* p) { return p->CustomData.GetDefault<State>("ashes_standing"); }
void Give(Player* p, uint32 faction, float points)
{
    if (FactionEntry const* f = sFactionStore.LookupEntry(faction)) p->GetReputationMgr().ModifyReputation(f, points);
}
void Save(Player* p, State const& s)
{
    std::string all = "1"; for (uint32 q : s.paid) { all += ' '; all += std::to_string(q); }
    CharacterDatabase.Execute("REPLACE INTO character_settings (guid, source, data) VALUES ({}, 'ashes-standing', '{}')", p->GetGUID().GetCounter(), all);
}
void Read(Player* p, State& s)
{
    s.read = true;
    if (QueryResult r = CharacterDatabase.Query("SELECT data FROM character_settings WHERE guid = {} AND source = 'ashes-standing'", p->GetGUID().GetCounter()))
    {
        std::string const all = r->Fetch()[0].Get<std::string>();
        char const* t = all.c_str(); char* end = nullptr;
        for (bool first = true;; first = false) { unsigned long const n = std::strtoul(t, &end, 10); if (end == t) break; if (!first) s.paid.insert(uint32(n)); t = end; }
        s.known = true;
    }
}
void Settle(Player* p)
{
    if (p->GetTeamId(true) != TEAM_HORDE) return;
    State& s = *Of(p);
    if (!s.read) Read(p, s);
    std::set<uint32> const before = s.paid; bool const first = !s.known;
    float due[2] = { 0.0f, 0.0f };
    for (Share const& h : Shares)
    {
        if (!p->GetQuestRewardStatus(h.quest)) continue;
        if (h.here ? !s.paid.insert(h.quest).second : !first) continue;
        due[h.faction == 510 ? 0 : 1] += float(h.points);
    }
    if (due[0] > 0.0f) Give(p, 510, due[0]);
    if (due[1] > 0.0f) Give(p, 729, due[1]);
    if (first || s.paid != before) { s.known = true; Save(p, s); }
}
class ashes_standing final : public PlayerScript
{
public:
    ashes_standing() : PlayerScript("ashes_standing", { PLAYERHOOK_ON_LOGIN, PLAYERHOOK_ON_UPDATE, PLAYERHOOK_ON_CREATURE_KILL_CREDIT }) { }
    void OnPlayerLogin(Player* p) override { Settle(p); }
    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        State& s = *Of(p);
        if ((s.tick += diff) < 2000) return;
        s.tick = 0;
        if (p->IsInWorld()) Settle(p);
    }
    void OnPlayerCreatureKillCredit(Player* p, Creature* c) override
    {
        if (!p || !c || c->GetCreatureTemplate()->type != CREATURE_TYPE_HUMANOID || c->IsPet() || c->IsTotem() || c->IsCritter()) return;
        if (c->GetLevel() <= Acore::XP::GetGrayLevel(p->GetLevel())) return;
        Item const* worn = p->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_TABARD);
        if (!worn) return;
        for (Tabard const& t : Tabards) if (worn->GetEntry() == t.item) Give(p, t.faction, PerKill);
    }
};
}
void AddSC_ashes_standing() { new ashes_standing(); }
