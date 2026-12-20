// Hillsbrad Foothills 2.8: the barrels in the Azurelode Mine. The file keeps the name of the older field
// rendezvous it replaces; those meetings are now fixed actors and scenes of the shared field engine.
#include "ScriptMgr.h"
#include "Player.h"
#include "Item.h"
#include "ItemScript.h"
#include "GameObject.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "WorldSession.h"
#include <cmath>
#include <list>
#include <iterator>
#include <limits>
namespace
{
constexpr uint32 Quest = 97144, BarrelItem = 901011, GoblinQuest = 1086, PlaceFogger = 6620, FoggerObject = 19586, BeforeFog = 0x80000000; // the phase bit of the stage the barrels are set in
struct Spot { uint32 credit; float x, y, z; };
constexpr Spot Spots[] = {
    {9601431, -818.574f, 153.897f, 2.466f},
    {9601432, -730.271f, 129.251f, 20.608f},
    {9601433, -802.897f, 89.127f, 5.095f},
    {9601434, -740.730f, 67.523f, 9.918f},
};
constexpr float Reach = 14.0f;

struct Pending : DataMap::Base
{
    uint32 wait = 0;
    bool rewarded = false, open = false;   // how the goblins' quest stood before the cast
};

Spot const* Nearest(Player* p)
{
    Spot const* best = nullptr;
    float least = Reach * Reach;
    for (Spot const& s : Spots)
    {
        float const dx = p->GetPositionX() - s.x, dy = p->GetPositionY() - s.y, d = dx * dx + dy * dy;
        if (p->GetMapId() == 0 && std::abs(p->GetPositionZ() - s.z) < 7.0f && d <= least)
        {
            best = &s;
            least = d;
        }
    }
    return best;
}

// The item itself carries no working spell. Used at the right place it starts Blizzard's own "Place Toxic Fogger"
// for the gesture and the cast bar. That spell needs the goblins' fogger in the bag unless the item that casts it
// is marked as needing no reagents, and a spell focus of kind 15 nearby.
class ashes_fogger_barrels final : public ItemScript
{
public:
    ashes_fogger_barrels() : ItemScript("ashes_fogger_barrels") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const& /*targets*/) override
    {
        p->SendEquipError(EQUIP_ERR_NONE, item);   // frees the item button on the client
        if (p->GetQuestStatus(Quest) != QUEST_STATUS_INCOMPLETE)
            return true;
        if (p->IsInCombat() || p->IsMounted() || p->IsNonMeleeSpellCast(false))
        {
            p->GetSession()->SendAreaTriggerMessage("You can't do that right now.");
            return true;
        }
        Spot const* s = Nearest(p);
        if (!s)
        {
            p->GetSession()->SendAreaTriggerMessage("The air is still here. The barrel would do no good.");
            return true;
        }
        if (p->GetReqKillOrCastCurrentCount(Quest, s->credit))
        {
            p->GetSession()->SendAreaTriggerMessage("There is already a barrel here.");
            return true;
        }
        CastSpellExtraArgs args(item);
        args.TriggerFlags = TRIGGERED_NONE;
        p->CastSpell(p, PlaceFogger, args);
        return true;
    }
};
// The smoking barrel the spell sets down would last a minute. It stays until the player leaves and the mine changes:
// then it goes with its stage, and the mine's own barrels stand in the same four places. The spell also counts for the goblins' own quest (1086); that is put back exactly as it was.
class ashes_fogger_player final : public PlayerScript
{
public:
    ashes_fogger_player() : PlayerScript("ashes_fogger_player", { PLAYERHOOK_ON_SPELL_CAST, PLAYERHOOK_ON_UPDATE }) { }
    void OnPlayerSpellCast(Player* p, Spell* spell, bool /*skipCheck*/) override
    {
        if (spell->GetSpellInfo()->Id != PlaceFogger || !spell->m_CastItem || spell->m_CastItem->GetEntry() != BarrelItem)
            return;
        Pending* w = p->CustomData.GetDefault<Pending>("ashes_fogger");
        w->wait = 200;
        w->rewarded = p->GetQuestRewardStatus(GoblinQuest);
        w->open = p->GetQuestStatus(GoblinQuest) == QUEST_STATUS_INCOMPLETE;
    }
    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        Pending* w = p->CustomData.Get<Pending>("ashes_fogger");
        if (!w || !w->wait)
            return;
        if (w->wait > diff)
        {
            w->wait -= diff;
            return;
        }
        w->wait = 0;
        if (!w->rewarded && p->GetQuestRewardStatus(GoblinQuest))
            p->RemoveRewardedQuest(GoblinQuest);
        if (w->open && p->GetQuestStatus(GoblinQuest) == QUEST_STATUS_COMPLETE)
            p->IncompleteQuest(GoblinQuest);

        Spot const* s = Nearest(p);
        if (!s || p->GetQuestStatus(Quest) != QUEST_STATUS_INCOMPLETE || p->GetReqKillOrCastCurrentCount(Quest, s->credit))
            return;
        std::list<GameObject*> near;
        p->GetGameObjectListWithEntryInGrid(near, FoggerObject, 12.0f);
        GameObject* mine = nullptr;
        for (GameObject* go : near)
            if (go->GetOwnerGUID() == p->GetGUID())
                mine = go;
        if (!mine)
        {
            float const o = p->GetOrientation();
            mine = p->SummonGameObject(FoggerObject, p->GetPositionX() + 1.3f * std::cos(o), p->GetPositionY() + 1.3f * std::sin(o),
                p->GetPositionZ(), o, 0.f, 0.f, 0.f, 0.f, 1800);
        }
        if (mine)
        {
            mine->SetRespawnTime(1800);
            mine->SetPhaseMask(BeforeFog, true);
        }
        p->KilledMonsterCredit(s->credit);
    }
};
}
void AddSC_ashes_hillsbrad() { new ashes_fogger_barrels(); new ashes_fogger_player(); }
