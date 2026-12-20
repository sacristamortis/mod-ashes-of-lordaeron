// Alterac Mountains 2.9.1: the turned bloodstone, the archmage who leaves, the captives beside the night wagon, and
// the people who come out of hiding at the hollows.
// Every spoken scene of the region belongs to the shared field engine.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "GameObject.h"
#include "Map.h"
#include "Item.h"
#include "ItemScript.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "Spell.h"
#include "TemporarySummon.h"
#include "WorldSession.h"
#include "ashes_alterac_sites.h"
#include <algorithm>
#include <list>
namespace
{
using namespace Ashes::Alterac;
enum Spells : uint32 { ArcaneBurst = 35426, Teleport = 41232, Frostbolt = 20792, ChainsOfIce = 512 };   // the first two are only for show
constexpr float Reach = 20.0f;

// The stone opens the bracers of one Elemental Slave. The slave that stood in the ruins is gone for a while, and a
// figure of this player's own sits down where it stood.
class ashes_turned_bloodstone final : public ItemScript
{
public:
    ashes_turned_bloodstone() : ItemScript("ashes_turned_bloodstone") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const& /*targets*/) override
    {
        p->SendEquipError(EQUIP_ERR_NONE, item);   // frees the item button on the client
        if (p->GetQuestStatus(StoneQuest) != QUEST_STATUS_INCOMPLETE)
            return true;
        if (p->IsMounted())
        {
            p->GetSession()->SendAreaTriggerMessage("You can't do that while mounted.");
            return true;
        }
        auto fits = [p](Creature* c)
        {
            return c && c->GetEntry() == ElementalSlave && c->IsAlive() && p->IsWithinDist(c, Reach) && p->IsWithinLOSInMap(c);
        };
        Creature* slave = p->GetSelectedUnit() ? p->GetSelectedUnit()->ToCreature() : nullptr;
        if (!fits(slave))
        {
            slave = nullptr;
            std::list<Creature*> near;
            p->GetCreatureListWithEntryInGrid(near, ElementalSlave, Reach);
            for (Creature* c : near)
                if (fits(c) && (!slave || p->GetDistance(c) < p->GetDistance(slave)))
                    slave = c;
        }
        if (!slave)
        {
            p->GetSession()->SendAreaTriggerMessage("No Elemental Slave is near enough.");
            return true;
        }
        Position const at = slave->GetPosition();
        uint32 const look = slave->GetDisplayId();
        slave->CombatStop(true);
        slave->DespawnOrUnsummon(0ms, 60s);
        p->SetFacingTo(p->GetAngle(at.GetPositionX(), at.GetPositionY()));
        p->HandleEmoteCommand(EMOTE_ONESHOT_POINT);
        if (TempSummon* free = p->SummonCreature(FreedBody, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), at.GetOrientation(), TEMPSUMMON_TIMED_DESPAWN, 14000, nullptr, true))
        {
            free->SetDisplayId(look);
            free->SetImmuneToAll(true);
            free->CastSpell(free, ArcaneBurst, true);
            free->SetStandState(UNIT_STAND_STATE_SIT);
        }
        p->KilledMonsterCredit(FreedCredit);
        return true;
    }
};

// The archmage fights until he has little left, says one thing, and is gone.
class ashes_ansirem final : public CreatureScript
{
public:
    ashes_ansirem() : CreatureScript("ashes_ansirem") { }
    struct AI : ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { }
        uint32 bolt = 0, ice = 5000, leave = 0, step = 0;
        ObjectGuid player;
        void Reset() override { bolt = 0; ice = 5000; }
        void DamageTaken(Unit* by, uint32& damage, DamageEffectType, SpellSchoolMask) override
        {
            uint32 const floor = me->CountPctFromMaxHealth(20);
            if (step)
            {
                damage = 0;
                return;
            }
            if (me->GetHealth() > damage + floor)
                return;
            damage = me->GetHealth() > floor ? me->GetHealth() - floor : 0;
            step = 1;
            leave = 1200;
            if (Player* p = by ? by->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr)
                player = p->GetGUID();
            else if (TempSummon* t = me->ToTempSummon())
                player = t->GetSummonerGUID();
            me->InterruptNonMeleeSpells(true);
            me->RemoveAllAuras();
            me->CombatStop(true);
            me->SetReactState(REACT_PASSIVE);
            me->SetImmuneToAll(true);
            me->GetMotionMaster()->Clear();
            me->GetMotionMaster()->MoveIdle();
            me->StopMoving();
        }
        void EnterEvadeMode(EvadeReason why) override
        {
            if (!step)
                ScriptedAI::EnterEvadeMode(why);
        }
        void UpdateAI(uint32 diff) override
        {
            if (step)
            {
                if (leave > diff)
                {
                    leave -= diff;
                    return;
                }
                Player* p = ObjectAccessor::GetPlayer(*me, player);
                if (step == 1)
                {
                    if (p)
                        me->SetFacingToObject(p);
                    me->Say("We are not running from you.", LANG_UNIVERSAL);
                    me->HandleEmoteCommand(EMOTE_ONESHOT_NO);
                    step = 2;
                    leave = 3600;
                }
                else if (step == 2)
                {
                    me->CastSpell(me, Teleport, true);
                    step = 3;
                    leave = 900;
                }
                else
                {
                    if (p && p->GetQuestStatus(ArchmageQuest) == QUEST_STATUS_INCOMPLETE)
                        p->KilledMonsterCredit(Archmage);
                    me->DespawnOrUnsummon();
                }
                return;
            }
            if (!UpdateVictim())
                return;
            bolt = bolt > diff ? bolt - diff : 0;
            ice = ice > diff ? ice - diff : 0;
            if (me->HasUnitState(UNIT_STATE_CASTING))
                return;
            if (!ice)
            {
                DoCastVictim(ChainsOfIce);
                ice = 11000;
            }
            else if (!bolt)
            {
                DoCastVictim(Frostbolt);
                bolt = 3600;
            }
            DoMeleeAttackIfReady();
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};

// Five people stand roped in a line. Each is cut loose once and stays to be counted.
class ashes_captive final : public CreatureScript
{
public:
    ashes_captive() : CreatureScript("ashes_captive") { }
    struct AI : ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { }
        bool loose = false;
        uint32 look = 1000;
        Player* Mine() const
        {
            TempSummon* t = me->ToTempSummon();
            return t ? ObjectAccessor::GetPlayer(*me, t->GetSummonerGUID()) : nullptr;
        }
        void UpdateAI(uint32 diff) override
        {
            if (loose || look > diff)
            {
                look = look > diff ? look - diff : 0;
                return;
            }
            look = 1000;
            Player* p = Mine();
            if (p && p->GetQuestStatus(WagonQuest) != QUEST_STATUS_INCOMPLETE)
            {
                loose = true;
                me->SetStandState(UNIT_STAND_STATE_STAND);
            }
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
    static AI* Of(Player* p, Creature* c)
    {
        AI* ai = CAST_AI(AI, c->AI());
        return ai && !ai->loose && ai->Mine() == p && p->GetQuestStatus(WagonQuest) == QUEST_STATUS_INCOMPLETE && !p->IsInCombat() ? ai : nullptr;
    }
    bool OnGossipHello(Player* p, Creature* c) override
    {
        p->PrepareGossipMenu(c, CaptiveMenu, true);
        if (Of(p, c))
            AddGossipItemFor(p, GOSSIP_ICON_CHAT, "Hold still. I will cut the rope.", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
        p->SendPreparedGossip(c);
        return true;
    }
    bool OnGossipSelect(Player* p, Creature* c, uint32 /*sender*/, uint32 /*action*/) override
    {
        CloseGossipMenuFor(p);
        AI* ai = Of(p, c);
        if (!ai)
            return true;
        // 2.9.6: nobody thanks a corpse for a knife at his ropes. They flinch, and some spit.
        static uint32 const flinch[] = { EMOTE_ONESHOT_COWER, EMOTE_ONESHOT_RUDE, EMOTE_ONESHOT_COWER, EMOTE_ONESHOT_NO, EMOTE_ONESHOT_RUDE };
        static char const* const words[] = { "Don't touch me! Get it off, get it off, and get away from me.", "Rotting thing. Don't think we owe you for this.", "",
                                             "I'd sooner have stayed in the wagon.", "Keep your hands where I can see them, corpse." };
        uint32 const count = std::min<uint32>(p->GetReqKillOrCastCurrentCount(WagonQuest, Captive), 4);
        ai->loose = true;
        p->HandleEmoteCommand(EMOTE_ONESHOT_KNEEL);
        c->SetStandState(UNIT_STAND_STATE_STAND);
        c->SetFacingToObject(p);
        if (*words[count])
            c->Say(words[count], LANG_UNIVERSAL);
        c->HandleEmoteCommand(flinch[count]);
        p->KilledMonsterCredit(Captive);
        return true;
    }
};

// Bread has been left at a hollow. Somebody was there all the time.
class ashes_hollow final : public GameObjectScript
{
public:
    ashes_hollow() : GameObjectScript("ashes_hollow") { }
    bool OnGossipHello(Player* p, GameObject* go) override
    {
        if (p->GetQuestStatus(BreadQuest) == QUEST_STATUS_INCOMPLETE && !p->GetReqKillOrCastCurrentCount(BreadQuest, -int32(go->GetEntry())))
        {
            float const a = go->GetAngle(p) + 2.2f;
            float const x = go->GetPositionX() + 1.8f * std::cos(a), y = go->GetPositionY() + 1.8f * std::sin(a);
            float z = go->GetMap()->GetHeight(p->GetPhaseMask(), x, y, go->GetPositionZ() + 2.0f, true, 6.0f);
            if (!std::isfinite(z) || std::abs(z - go->GetPositionZ()) > 2.0f)
                z = go->GetPositionZ();
            if (TempSummon* c = p->SummonCreature(go->GetEntry() == FirstHollow ? FirstHider : SecondHider, x, y, z,
                Position::NormalizeOrientation(a + float(M_PI) - 2.2f), TEMPSUMMON_TIMED_DESPAWN, 14000, nullptr, true))
                c->SetImmuneToAll(true);
        }
        return false;   // the object itself does the counting
    }
};
class ashes_hider final : public CreatureScript
{
public:
    ashes_hider() : CreatureScript("ashes_hider") { }
    struct AI : ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { me->SetStandState(UNIT_STAND_STATE_KNEEL); }
        uint32 step = 0, wait = 1300;
        void UpdateAI(uint32 diff) override
        {
            if (wait > diff)
            {
                wait -= diff;
                return;
            }
            TempSummon* t = me->ToTempSummon();
            Player* p = t ? ObjectAccessor::GetPlayer(*me, t->GetSummonerGUID()) : nullptr;
            bool const first = me->GetEntry() == FirstHider;
            switch (step++)
            {
                case 0:
                    me->SetStandState(UNIT_STAND_STATE_STAND);
                    if (p)
                        me->SetFacingToObject(p);
                    wait = 900;
                    break;
                case 1:
                    me->Say(first ? "Stay back! I saw your face. Leave it there and go, and take your stink with you."
                                  : "Is it poisoned? It would be just like your lot, to fatten us first. Go on, get away from us.", LANG_UNIVERSAL);
                    me->HandleEmoteCommand(first ? EMOTE_ONESHOT_RUDE : EMOTE_ONESHOT_COWER);
                    wait = 3800;
                    break;
                case 2:
                    me->HandleEmoteCommand(first ? EMOTE_ONESHOT_NO : EMOTE_ONESHOT_CRY);
                    wait = 2800;
                    break;
                case 3:
                    me->SetStandState(UNIT_STAND_STATE_KNEEL);
                    wait = 1600;
                    break;
                default:
                    me->DespawnOrUnsummon();
                    wait = 60000;
                    break;
            }
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};
}
void AddSC_ashes_alterac()
{
    new ashes_turned_bloodstone(); new ashes_ansirem(); new ashes_captive(); new ashes_hollow(); new ashes_hider();
}
