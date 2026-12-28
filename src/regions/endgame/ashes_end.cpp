// Ashes of Lordaeron 5.0: the end of the campaign. SPOILERS.
// Aldric in Stratholme (101070), the riders of Terrordale (101076), Darkreaver's stable (101084), Plaguewood standing still
// (99657), Malrec's door in Naxxramas (101087), and what the last mount quest teaches (101085). Places and people: content/r500.py.
// Nothing of Blizzard's in the dungeons is changed: everyone here is a personal summon of the player whose quest it is.
#include "../../shared/ashes_helper.h"
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "Item.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include "MotionMaster.h"
#include "Map.h"
#include "QuestDef.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <list>
#include <string>
#include <vector>

namespace
{
struct Pos { float x, y, z, o; };
#include "ashes_end_data.h"
using namespace XData;

constexpr uint32 QOmen = 99657, QAldric = 101070, QRiders = 101076, QStable = 101084, QAsk = 101085, QDoor = 101087;
constexpr uint32 MapStratholme = 329, MapScholomance = 289, MapNaxxramas = 533, AreaTerrordale = 2627;
constexpr uint32 SpellHolyLight = 635, SpellBurst = 46225;                                         // Blizzard's own; no damage
constexpr uint32 SpellCleave = 15284, SpellShadowBolt = 17393, SpellMortalStrike = 15708;         // what Rivendare uses in the next room
constexpr uint32 Darkreaver = 14516, KelThuzad = 351019, SpellRidingApprentice = 33388, SpellRidingJourneyman = 33391, SpellCharger = 110103;
constexpr uint32 EmoteEmerge = 449;

bool Open(Player* p, uint32 q) { return p->GetQuestStatus(q) == QUEST_STATUS_INCOMPLETE; }
bool Done(Player* p, uint32 q) { return p->GetQuestRewardStatus(q); }
uint16 Count(Player* p, uint32 q, int32 credit) { return Open(p, q) ? p->GetReqKillOrCastCurrentCount(q, credit) : 0; }
float Dist2(WorldObject const* w, Pos const& a) { return std::hypot(w->GetPositionX() - a.x, w->GetPositionY() - a.y); }
Creature* Get(Player* p, ObjectGuid const& g) { return g && p->IsInWorld() ? ObjectAccessor::GetCreature(*p, g) : nullptr; }
Creature* Living(Player* p, ObjectGuid const& g) { Creature* c = Get(p, g); return c && c->IsAlive() ? c : nullptr; }
void Drop(Player* p, ObjectGuid& g) { if (Creature* c = Get(p, g)) c->DespawnOrUnsummon(); g.Clear(); }
void Drop(Player* p, std::vector<ObjectGuid>& v) { for (ObjectGuid& g : v) Drop(p, g); v.clear(); }
float Ground(Player* p, float x, float y, float z)
{
    float const g = p->GetMap()->GetHeight(p->GetPhaseMask(), x, y, z + 2.0f, true, 7.0f);
    return std::isfinite(g) && std::abs(g - z) < 3.0f ? g : z;
}
Creature* Summon(Player* p, uint32 entry, Pos const& a) { return p->SummonCreature(entry, a.x, a.y, Ground(p, a.x, a.y, a.z), a.o, TEMPSUMMON_MANUAL_DESPAWN, 0, nullptr, true); }
Creature* Figure(Player* p, uint32 entry, Pos const& a) { Creature* c = Summon(p, entry, a); if (c) { c->SetImmuneToAll(true); c->SetReactState(REACT_PASSIVE); } return c; }
void Fall(Creature* c) { if (c && c->IsAlive()) { c->SetCorpseDelay(3600); c->SetHealth(0); c->setDeathState(DeathState::JustDied); } }
void Say(Player* p, Creature* c, uint32 emote, std::string t, bool yell = false)
{
    if (!c || !c->IsAlive()) return;
    for (std::size_t n = t.find("$n"); n != std::string::npos; n = t.find("$n", n + p->GetName().size())) t.replace(n, 2, p->GetName());
    if (yell) c->Yell(t, LANG_UNIVERSAL); else c->Say(t, LANG_UNIVERSAL);
    if (emote) c->HandleEmoteCommand(emote);
}
// A free place on the ground around the player that he can see.
bool Around(Player* p, float angle, float dist, Pos& out)
{
    for (float d = dist; d > 3.0f; d -= 2.0f)
    {
        float const x = p->GetPositionX() + d * std::cos(angle), y = p->GetPositionY() + d * std::sin(angle), z = Ground(p, x, y, p->GetPositionZ());
        if (!p->IsWithinLOS(x, y, z + 1.5f)) continue;
        out = { x, y, z, angle + float(M_PI) }; return true;
    }
    return false;
}
struct Talk { uint32 at; uint32 who; uint32 emote; char const* text; };

struct State : DataMap::Base
{
    uint32 tick = 0;
    // Aldric
    ObjectGuid aldric; uint32 meet = 0, end = 0; bool answered = false;
    // Terrordale
    std::vector<ObjectGuid> riders;
    // the stable
    std::vector<ObjectGuid> grooms, horses; ObjectGuid reaver; uint32 stable = 0, wave = 0; Pos hall{};
    // Plaguewood
    std::vector<ObjectGuid> calm;
    // the door
    ObjectGuid malrec, edran; uint32 door = 0;
    // riding
    uint32 chores = 0;
};
State* Of(Player* p) { return p->CustomData.GetDefault<State>("ashes_end"); }
enum AldricData { DataDown = 1, DataHalf = 2, DataLow = 3 };

// ------------------------------------------------------------------------------------------------ Aldric (101070)
Talk const Greeting[] = {
    { 1, 0, EMOTE_ONESHOT_EXCLAMATION, "$n! I was beginning to think that nobody would come." },
    { 6, 0, EMOTE_ONESHOT_TALK, "Look at me. Go on, look! It's stopped. The rot. I have a face again, and there isn't a road in the north where they don't know the name that goes with it." },
    { 14, 0, EMOTE_ONESHOT_QUESTION, "Did Malrec send you? He'll have written me down as fallen. He was always so quick to write people down." },
    { 21, 0, EMOTE_ONESHOT_NO, "I can hear him, you know. He's telling me what to do with you. I'd have liked to talk for longer." },
};
Talk const Ending[] = {
    { 2, 0, 0, "Wait. Wait. It's quiet." },
    { 6, 0, EMOTE_ONESHOT_QUESTION, "I can't hear him. $n? Is that you?" },
    { 11, 0, EMOTE_ONESHOT_QUESTION, "The gate, at Andorhal. Did they get out? I told them not to look round. I never knew whether they got out." },
    { 19, 0, EMOTE_ONESHOT_QUESTION, "Who else saw it?" },
};
void EndAldric(Player* p, State& s) { Drop(p, s.aldric); s.meet = s.end = 0; s.answered = false; }
void UpdateAldric(Player* p, State& s)
{
    if (!Open(p, QAldric)) { if (s.aldric) { if (Creature* a = Get(p, s.aldric); !a || !a->IsAlive()) { if (p->GetDistance2d(AldricAt.x, AldricAt.y) > 60.0f) EndAldric(p, s); } else EndAldric(p, s); } return; }
    float const d = Dist2(p, AldricAt);
    Creature* a = Get(p, s.aldric);
    if (!a)
    {
        s.meet = s.end = 0; s.answered = false;
        if (d > 75.0f || std::abs(p->GetPositionZ() - AldricAt.z) > 15.0f) return;
        if ((a = Summon(p, E_ALDRIC_X, AldricAt))) { a->SetImmuneToAll(true); a->SetReactState(REACT_PASSIVE); s.aldric = a->GetGUID(); }
        return;
    }
    if (!a->IsAlive()) return;
    if (a->AI()->GetData(DataDown))
    {
        ++s.end;
        if (!s.answered)
        {
            for (Talk const& l : Ending) if (l.at == s.end) { a->SetFacingToObject(p); Say(p, a, l.emote, l.text); }
            if (s.end == 20) a->SetNpcFlag(UNIT_NPC_FLAG_GOSSIP);
            if (s.end > 45 && s.end % 30 == 0) Say(p, a, 0, "$n? Who else saw it?");
            return;
        }
        if (s.end == 2) Say(p, a, 0, "You did.");
        if (s.end == 6) Say(p, a, 0, "Yes. Yes, that's... that'll do. That's one.");
        if (s.end == 11) Say(p, a, 0, "Tell Edran that I didn't lose the sword this time.");
        if (s.end == 15) { a->CastSpell(a, SpellBurst, true); p->KilledMonsterCredit(E_CR_ALDRIC); Fall(a); }
        return;
    }
    if (s.meet < 26)
    {
        if (p->IsInCombat() || (!s.meet && (p->GetDistance(a) > 16.0f || !p->IsWithinLOSInMap(a)))) return;
        ++s.meet;
        for (Talk const& l : Greeting) if (l.at == s.meet) { a->SetFacingToObject(p); Say(p, a, l.emote, l.text); }
        if (s.meet == 26) { Say(p, a, EMOTE_ONESHOT_ROAR, "Come on, then! I'd sooner that it was you!", true); a->SetImmuneToAll(false); a->SetReactState(REACT_AGGRESSIVE); if (a->AI()) a->AI()->AttackStart(p); }
        return;
    }
    if (!a->IsInCombat() && !a->IsInEvadeMode() && p->IsAlive() && p->GetDistance(a) < 40.0f && a->AI()) a->AI()->AttackStart(p);
}
constexpr uint32 AldricMenu = 61175;
class ashes_aldric final : public CreatureScript
{
public:
    ashes_aldric() : CreatureScript("ashes_aldric") { }
    struct AI : public ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { }
        uint32 cleave = 6000, bolt = 9000, strike = 14000; bool down = false, half = false, low = false;
        uint32 GetData(uint32 what) const override { return what == DataDown ? uint32(down) : 0; }
        void Reset() override { cleave = 6000; bolt = 9000; strike = 14000; half = low = false; }
        void MoveInLineOfSight(Unit*) override { }
        void DamageTaken(Unit*, uint32& damage, DamageEffectType, SpellSchoolMask) override
        {
            if (down) { damage = 0; return; }
            if (damage < me->GetHealth()) return;
            damage = me->GetHealth() - 1; down = true;
            Creature* c = me;
            me->m_Events.AddEventAtOffset([c] { c->InterruptNonMeleeSpells(true); c->CombatStop(true); c->SetReactState(REACT_PASSIVE); c->SetImmuneToAll(true); c->SetFaction(35); c->GetMotionMaster()->MoveIdle(); c->SetStandState(UNIT_STAND_STATE_KNEEL); }, 1ms);      // nobody can talk to an enemy
        }
        void EnterEvadeMode(EvadeReason why) override { if (!down) ScriptedAI::EnterEvadeMode(why); }
        void UpdateAI(uint32 diff) override
        {
            if (down || !UpdateVictim()) return;
            if (!half && me->GetHealthPct() < 60.0f) { half = true; me->Yell("You're good! You were always the best of us, and nobody ever said it to you either!", LANG_UNIVERSAL); }
            if (!low && me->GetHealthPct() < 25.0f) { low = true; me->Yell("He promised me! He said that nobody would ever forget me again!", LANG_UNIVERSAL); }
            if (me->HasUnitState(UNIT_STATE_CASTING)) return;
            if (strike <= diff) { strike = 15000; DoCastVictim(SpellMortalStrike); return; }
            strike -= diff;
            if (bolt <= diff) { bolt = urand(9000, 13000); DoCastVictim(SpellShadowBolt); return; }
            bolt -= diff;
            if (cleave <= diff) { cleave = urand(7000, 11000); DoCastVictim(SpellCleave); return; }
            cleave -= diff;
            DoMeleeAttackIfReady();
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
    bool OnGossipHello(Player* p, Creature* c) override
    {
        State& s = *Of(p);
        if (s.aldric == c->GetGUID() && !s.answered && c->AI()->GetData(DataDown)) AddGossipItemFor(p, GOSSIP_ICON_CHAT, "I did. I saw it.", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
        SendGossipMenuFor(p, p->GetGossipTextId(AldricMenu, c), c);     // named here, because he can only be spoken to at the end
        return true;
    }
    bool OnGossipSelect(Player* p, Creature* c, uint32, uint32) override
    {
        CloseGossipMenuFor(p);
        State& s = *Of(p);
        if (s.aldric != c->GetGUID() || s.answered || !c->AI()->GetData(DataDown)) return true;
        s.answered = true; s.end = 0; c->RemoveNpcFlag(UNIT_NPC_FLAG_GOSSIP); p->HandleEmoteCommand(EMOTE_ONESHOT_YES);
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ the riders of Terrordale (101076)
class ashes_end_censer final : public ItemScript
{
public:
    ashes_end_censer() : ItemScript("ashes_end_censer") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const&) override
    {
        p->SendEquipError(EQUIP_ERR_NONE, item);
        if (!Open(p, QRiders)) return true;
        if (p->GetMapId() != 0 || (p->GetAreaId() != AreaTerrordale && Dist2(p, Terrordale) > 170.0f)) { p->GetSession()->SendAreaTriggerMessage("Nobody comes to the smoke. The riders are in Terrordale."); return true; }
        State& s = *Of(p);
        s.riders.erase(std::remove_if(s.riders.begin(), s.riders.end(), [p](ObjectGuid const& g) { return !Living(p, g); }), s.riders.end());
        if (s.riders.size() >= 3) { p->GetSession()->SendAreaTriggerMessage("They are already here."); return true; }
        p->HandleEmoteCommand(EMOTE_ONESHOT_USE_STANDING);
        float const start = frand(0.0f, 6.28f);
        for (uint32 i = 0; i < 3; ++i)
        {
            Pos a;
            if (!Around(p, start + i * 2.1f + frand(-0.4f, 0.4f), frand(9.0f, 14.0f), a)) continue;
            if (Creature* r = p->SummonCreature(E_RIDER, a.x, a.y, a.z, a.o, TEMPSUMMON_TIMED_OR_CORPSE_DESPAWN, 120000, nullptr, true))
            {
                r->SetImmuneToNPC(false); s.riders.push_back(r->GetGUID());
                if (i == 0) r->Say(urand(0, 1) ? "Hold! Hold for the others!" : "Nobody is left behind!", LANG_UNIVERSAL);
                ObjectGuid const g = p->GetGUID();
                r->m_Events.AddEventAtOffset([r, g] { if (Player* q = ObjectAccessor::GetPlayer(*r, g)) if (r->IsAlive() && q->IsAlive()) r->AI()->AttackStart(q); }, Milliseconds(1200 + i * 600));
            }
        }
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ the stable under the school (101084)
void EndStable(Player* p, State& s) { Drop(p, s.grooms); Drop(p, s.horses); Drop(p, s.reaver); s.stable = s.wave = 0; }
bool AnyLiving(Player* p, std::vector<ObjectGuid> const& v) { for (ObjectGuid const& g : v) if (Living(p, g)) return true; return false; }
void Grooms(Player* p, State& s, std::initializer_list<uint32> kinds)
{
    s.grooms.clear(); uint32 i = 0;
    for (uint32 e : kinds)
    {
        float const a = s.hall.o + 0.8f + i++ * 6.283f / float(kinds.size());
        Pos at{ s.hall.x + 9.0f * std::cos(a), s.hall.y + 9.0f * std::sin(a), s.hall.z, a + float(M_PI) };
        if (!p->IsWithinLOS(at.x, at.y, at.z + 1.5f)) at = { s.hall.x + 3.0f * std::cos(a), s.hall.y + 3.0f * std::sin(a), s.hall.z, a };
        if (Creature* c = Summon(p, e, at)) { s.grooms.push_back(c->GetGUID()); if (c->AI()) c->AI()->AttackStart(p); }
    }
}
void UpdateStable(Player* p, State& s)
{
    if (!s.stable) return;
    if (!p->IsAlive() || (!Open(p, QStable) && s.wave < 4) || Dist2(p, s.hall) > 90.0f) { EndStable(p, s); return; }
    ++s.stable;
    if (s.stable > 900) { EndStable(p, s); return; }
    switch (s.wave)
    {
        case 0: if (s.stable >= 4) { s.wave = 1; Grooms(p, s, { 14514, 14514, 14514, 14514 }); } break;                    // they were squires once
        case 1: if (!AnyLiving(p, s.grooms)) { s.wave = 2; Grooms(p, s, { 14512, 14513 }); } break;
        case 2:
            if (AnyLiving(p, s.grooms)) break;
            s.wave = 3;
            if (Creature* d = Summon(p, Darkreaver, { s.hall.x + 7.0f * std::cos(s.hall.o), s.hall.y + 7.0f * std::sin(s.hall.o), s.hall.z, s.hall.o + float(M_PI) }))
            { s.reaver = d->GetGUID(); d->HandleEmoteCommand(EmoteEmerge); d->Yell("Another one! And which of my horses have you come for?", LANG_UNIVERSAL); if (d->AI()) d->AI()->AttackStart(p); }
            break;
        case 3:
        {
            Creature* d = Get(p, s.reaver);
            if (d && d->IsAlive()) { if (!d->IsInCombat() && d->AI() && p->GetDistance(d) < 45.0f) d->AI()->AttackStart(p); break; }
            if (!d && !Count(p, QStable, int32(Darkreaver))) { EndStable(p, s); break; }      // gone, not beaten: the glass still works
            s.wave = 4; s.stable = 10;
            for (uint32 i = 0; i < 5; ++i)
            {
                float const a = i * 1.257f;
                if (Creature* h = Figure(p, E_HORSE_SOUL, { s.hall.x + (4.0f + i % 2 * 2.5f) * std::cos(a), s.hall.y + (4.0f + i % 2 * 2.5f) * std::sin(a), s.hall.z, a })) { h->HandleEmoteCommand(EmoteEmerge); s.horses.push_back(h->GetGUID()); }
            }
            break;
        }
        case 4:      // nobody holds them, and they find that out one after another
        {
            std::size_t const i = s.stable - 14;
            if (s.stable >= 14 && i < s.horses.size()) if (Creature* h = Living(p, s.horses[i]))
            {
                float const a = float(i) * 1.257f; h->SetWalk(false);
                h->GetMotionMaster()->MovePoint(0, s.hall.x + 24.0f * std::cos(a), s.hall.y + 24.0f * std::sin(a), s.hall.z, FORCED_MOVEMENT_RUN, 0.0f, 0.0f, true, true);
                h->DespawnOrUnsummon(3200ms);
            }
            if (s.stable == 20 && Open(p, QStable)) p->KilledMonsterCredit(E_CR_DARK);
            if (s.stable > 24) EndStable(p, s);
            break;
        }
        default: break;
    }
}
class ashes_end_glass final : public ItemScript
{
public:
    ashes_end_glass() : ItemScript("ashes_end_glass") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const&) override
    {
        p->SendEquipError(EQUIP_ERR_NONE, item);
        State& s = *Of(p);
        if (!Open(p, QStable) || s.stable) return true;
        if (p->GetMapId() != MapScholomance || Dist2(p, Ossuary) > 40.0f || std::abs(p->GetPositionZ() - Ossuary.z) > 9.0f) { p->GetSession()->SendAreaTriggerMessage("The glass stays dark. It belongs in the hall where Rattlegore stands, under the Scholomance."); return true; }
        if (p->IsInCombat()) { p->GetSession()->SendAreaTriggerMessage("Not while you are fighting."); return true; }
        if (p->FindNearestCreature(11622, 60.0f, true)) { p->GetSession()->SendAreaTriggerMessage("Not while Rattlegore stands."); return true; }
        p->HandleEmoteCommand(EMOTE_ONESHOT_KNEEL);
        s.hall = { p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(), p->GetOrientation() }; s.stable = 1; s.wave = 0;
        p->GetSession()->SendAreaTriggerMessage("The glass breaks. Somebody laughs, a long way down.");
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ nothing moves in Plaguewood (99657)
// Blizzard's ghouls there stand still while he looks, and go about their business when he has gone.
void Wake(Player* p, State& s)
{
    for (ObjectGuid const& g : s.calm) if (Creature* c = Living(p, g)) { c->SetReactState(REACT_AGGRESSIVE); if (!c->IsInCombat()) c->GetMotionMaster()->Initialize(); }
    s.calm.clear();
}
void UpdateOmen(Player* p, State& s)
{
    bool near = false;
    if (Open(p, QOmen)) for (Pos const& l : LookAt) if (Dist2(p, l) < 110.0f) near = true;
    if (!near) { if (!s.calm.empty()) Wake(p, s); return; }
    for (uint32 e : { 8523u, 8524u, 8525u, 8530u, 8534u, 8540u, 8541u, 8543u, 8553u })
    {
        std::list<Creature*> l; p->GetCreatureListWithEntryInGrid(l, e, 100.0f);
        for (Creature* c : l)
        {
            if (!c->IsAlive() || c->IsSummon() || c->IsInCombat() || c->HasReactState(REACT_PASSIVE) || std::find(s.calm.begin(), s.calm.end(), c->GetGUID()) != s.calm.end()) continue;
            c->SetReactState(REACT_DEFENSIVE); c->StopMoving(); c->GetMotionMaster()->Clear(); c->GetMotionMaster()->MoveIdle(); c->SetFacingTo(frand(-0.15f, 0.15f) + 0.05f);      // north
            s.calm.push_back(c->GetGUID());
        }
    }
}

// ------------------------------------------------------------------------------------------------ the door (101087)
Talk const DoorLines[] = {       // 0 Malrec, 1 Edran
    { 3, 0, 0, "Is it done, $n?" },
    { 7, 0, 0, "I kept it shut. There were a good many of them. I counted, for a while." },
    { 14, 1, 0, "Malrec! You stupid, stubborn old... Don't talk. Let me see that." },
    { 19, 0, 0, "You don't carry bandages, Edran." },
    { 23, 1, EMOTE_ONESHOT_NO, "Shut up. Hold still, and shut up." },
    { 29, 1, EMOTE_ONESHOT_EXCLAMATION, "Well? Come on, then! You come when anybody calls you! You came for murderers! You came for that thing with the four horses! Come here!" },
    { 39, 1, 0, "Come on. Please." },
    { 47, 0, 0, "Oh. There you are." },
    { 51, 0, 0, "Edran. It's you. Look at your hands." },
    { 57, 1, EMOTE_ONESHOT_NO, "No. No, no. Not now. What's the good of it now?" },
    { 63, 1, EMOTE_ONESHOT_EXCLAMATION, "Where were you? Where were you all this time?" },
    { 71, 1, 0, "You didn't see that, $n." },
    { 76, 1, 0, "Go home. I'll carry him." },
};
void EndDoor(Player* p, State& s) { Drop(p, s.malrec); Drop(p, s.edran); s.door = 0; }
void UpdateDoor(Player* p, State& s)
{
    if (!s.door)
    {
        // where the lich has fallen, once the fighting is over
        if (!Open(p, QDoor) || !Count(p, QDoor, int32(KelThuzad)) || Count(p, QDoor, E_CR_DOOR) || p->IsInCombat() || !p->IsAlive()) return;
        Pos a;
        if (!Around(p, p->GetOrientation() + 0.5f, 9.0f, a)) return;
        Creature* m = Figure(p, E_MALREC_N, a);
        if (!m) return;
        m->SetStandState(UNIT_STAND_STATE_SIT); s.malrec = m->GetGUID(); s.door = 1;
        return;
    }
    Creature* m = Get(p, s.malrec);
    if (!m || !p->IsAlive()) { EndDoor(p, s); return; }
    if (s.door == 1 && p->GetDistance(m) > 14.0f) return;                                           // he waits until somebody comes over
    ++s.door;
    if (s.door == 11)
    {
        float const a = m->GetAngle(p) + 0.9f; Pos b{ m->GetPositionX() + 14.0f * std::cos(a), m->GetPositionY() + 14.0f * std::sin(a), m->GetPositionZ(), a + float(M_PI) };
        if (Creature* e = Figure(p, E_EDRAN_N, b))
        {
            s.edran = e->GetGUID(); e->SetWalk(false);
            e->GetMotionMaster()->MovePoint(0, m->GetPositionX() + 1.4f * std::cos(a), m->GetPositionY() + 1.4f * std::sin(a), m->GetPositionZ(), FORCED_MOVEMENT_RUN, 0.0f, a + float(M_PI), true, true);
        }
    }
    Creature* e = Living(p, s.edran);
    if (s.door == 17 && e) { e->SetFacingToObject(m); e->SetStandState(UNIT_STAND_STATE_KNEEL); }
    if (s.door == 45 && e) { e->SetStandState(UNIT_STAND_STATE_KNEEL); e->CastSpell(m, SpellHolyLight, true); }
    if (s.door == 49 && e) e->CastSpell(m, SpellHolyLight, true);
    for (Talk const& l : DoorLines) if (l.at == s.door) Say(p, l.who ? e : m, l.emote, l.text);
    if (s.door == 55) Fall(m);
    if (s.door == 70 && e) e->SetStandState(UNIT_STAND_STATE_STAND);
    if (s.door == 79 && Open(p, QDoor)) p->KilledMonsterCredit(E_CR_DOOR);
    if (s.door > 240 || (s.door > 80 && p->GetDistance(m) > 80.0f)) EndDoor(p, s);
}

// ------------------------------------------------------------------------------------------------ the player
class ashes_end_player final : public PlayerScript
{
public:
    ashes_end_player() : PlayerScript("ashes_end_player", { PLAYERHOOK_ON_UPDATE, PLAYERHOOK_ON_BEFORE_LOGOUT, PLAYERHOOK_ON_BEFORE_TELEPORT }) { }
    static void Clear(Player* p) { State& s = *Of(p); EndAldric(p, s); Drop(p, s.riders); EndStable(p, s); Wake(p, s); EndDoor(p, s); }
    // What the last quest gives: the riding that goes with the horse, and the horse.
    static void Ride(Player* p)
    {
        if (!Done(p, QAsk) || p->HasSpell(SpellCharger)) return;
        if (!p->HasSpell(SpellRidingApprentice)) p->learnSpell(SpellRidingApprentice);
        if (p->GetPureSkillValue(SKILL_RIDING) < 150) p->learnSpell(SpellRidingJourneyman);
        p->learnSpell(SpellCharger);
    }
    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        if (!p->IsInWorld()) return;
        State& s = *Of(p);
        if ((s.tick += diff) < 1000) return;
        s.tick = 0;
        if (++s.chores >= 3) { s.chores = 0; Ride(p); }
        switch (p->GetMapId())
        {
            case 0: UpdateOmen(p, s); break;
            case MapStratholme: UpdateAldric(p, s); break;
            case MapScholomance: UpdateStable(p, s); break;
            case MapNaxxramas: UpdateDoor(p, s); break;
            default: break;
        }
    }
    void OnPlayerBeforeLogout(Player* p) override { Clear(p); }
    bool OnPlayerBeforeTeleport(Player* p, uint32 map, float x, float y, float, float, uint32, Unit*) override
    {
        if (p->IsInWorld() && (map != p->GetMapId() || std::hypot(p->GetPositionX() - x, p->GetPositionY() - y) > 200.0f)) Clear(p);
        return true;
    }
};
}  // namespace

void AddSC_ashes_end() { new ashes_end_player(); new ashes_aldric(); new ashes_end_censer(); new ashes_end_glass(); }
