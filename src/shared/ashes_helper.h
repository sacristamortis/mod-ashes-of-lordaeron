// Those who fight beside the player, in every region (4.1.1).
// They fight for real: they kill, and what they kill counts for the quests of the player they came with. They do not fall
// unless the story says so.
// Why they used to stand still: the core lets a creature fight only within 30 yards of its home, and home was the place where
// it had been called up. A soldier who had marched further than that dropped every enemy he took on, in the same moment.
// Now home is wherever he stands.
#pragma once
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MoveSplineInit.h"
#include "ScriptedCreature.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <list>
#include <memory>
#include <mutex>
#include <set>
#include <vector>

namespace Ashes::Helper
{
inline Player* Master(Creature* c)
{
    TempSummon* t = c->ToTempSummon();
    return t && t->GetSummonerGUID().IsPlayer() ? ObjectAccessor::GetPlayer(*c, t->GetSummonerGUID()) : nullptr;
}
inline void Home(Creature* c) { c->SetHomePosition(c->GetPositionX(), c->GetPositionY(), c->GetPositionZ(), c->GetOrientation()); }
// Sends c at a foe, and the foe at him. The core marks a creature that is attacked as being in combat, but it does not give him
// anybody to fight before the first blow lands: until 5.0.1 he only stood in combat and never struck back.
inline void Engage(Creature* c, Unit* foe)
{
    if (!c || !foe || !c->IsAlive() || !foe->IsAlive() || c->GetVictim() == foe) return;
    Creature* f = foe->ToCreature();
    if (f && (f->IsImmuneToNPC() || f->IsInEvadeMode())) return;
    if (c->IsImmuneToNPC()) c->SetImmuneToNPC(false);
    if (c->AI()) c->AI()->AttackStart(foe);
    if (!f || f->GetVictim() || !f->AI() || f->HasReactState(REACT_PASSIVE)) return;
    f->EngageWithTarget(c);
    f->AI()->AttackStart(c);
}
// The nearest living creature of these kinds that c can see.
inline Creature* Nearest(Creature* c, std::initializer_list<uint32> kinds, float range)
{
    Creature* best = nullptr;
    for (uint32 e : kinds)
    {
        std::list<Creature*> l; c->GetCreatureListWithEntryInGrid(l, e, range);
        for (Creature* x : l)
            if (x != c && x->IsAlive() && x->InSamePhase(c) && !x->IsInEvadeMode() && !x->IsImmuneToNPC() && c->GetDistance(x) < range && c->IsWithinLOSInMap(x)) { range = c->GetDistance(x); best = x; }
    }
    return best;
}
// Two creatures may only strike each other if at least one of them belongs to a side that is hostile to the other's (5.0.2).
// The Forsaken's own colours are neutral to the Scourge, the Syndicate and the Scarlets, so an enemy whom a soldier of ours
// attacked was not allowed to answer. Our fighters now wear the colours of the Undercity's guards, who are hostile to all of them.
inline bool Hostile(Unit const* a, Unit const* b) { return a->IsHostileTo(b) || b->IsHostileTo(a); }
struct IsFoeOf
{
    Creature* c; float range;
    WorldObject const* i_focus = c;
    bool operator()(Creature* x) const
    {
        return x != c && x->IsAlive() && x->InSamePhase(c) && c->IsWithinDist(x, range, false) && x->IsVisible() && !x->IsCritter() && !x->IsTrigger()
            && !x->IsPet() && !x->IsInEvadeMode() && !x->IsImmuneToNPC() && !x->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE)
            && Hostile(c, x);
    }
};
// The nearest creature that is an enemy of his, whoever it is.
inline Creature* NearestFoe(Creature* c, float range)
{
    std::list<Creature*> l; IsFoeOf check{ c, range };
    Acore::CreatureListSearcher<IsFoeOf> search(c, l, check); Cell::VisitObjects(c, search, range);
    Creature* best = nullptr;
    for (Creature* x : l) if (c->GetDistance(x) < range && c->IsWithinLOSInMap(x)) { range = c->GetDistance(x); best = x; }
    return best;
}
// How our own people fight, whichever side they are on. The core's way asks the list of threats first, and as long as that list
// does not name anybody, a creature runs after his enemy and never strikes him. Here he strikes the one he is after, whenever he
// stands close enough to him and his weapon is ready (5.0.1).
struct Brawler : public ScriptedAI
{
    Brawler(Creature* c) : ScriptedAI(c) { me->SetReactState(REACT_DEFENSIVE); }
    uint32 swings = 0, away = 0;
    void AttackStart(Unit* who) override { Home(me); ScriptedAI::AttackStart(who); }
    void EnterEvadeMode(EvadeReason) override { Leave(); }      // the script finds him somebody else, or sends him back
    void Leave()
    {
        me->CombatStop(true); me->GetThreatMgr().ClearAllThreat();
        if (IsEngaged()) EngagementOver();
    }
    // Whoever hits him hardest gets his attention, if the list has a name on it at all.
    void Choose()
    {
        if (Unit* t = me->GetThreatMgr().GetCurrentVictim()) if (t != me->GetVictim() && t->IsAlive()) AttackStart(t);
    }
    bool Keep()
    {
        Unit* v = me->GetVictim();
        if (!v) { if (me->IsInCombat() && me->GetThreatMgr().IsThreatListEmpty(true)) Leave(); return false; }
        Creature* c = v->ToCreature();
        if (v->IsAlive() && v->IsInWorld() && me->IsInMap(v) && me->InSamePhase(v) && me->GetDistance(v) < 60.0f && !(c && (c->IsInEvadeMode() || c->IsImmuneToNPC()))) return true;
        Leave();
        return false;
    }
    void Strike(uint32 diff)
    {
        Unit* v = me->GetVictim();
        if (!v || me->HasUnitState(UNIT_STATE_CASTING | UNIT_STATE_LOST_CONTROL)) return;
        if (!me->IsWithinMeleeRange(v))
        {
            // nothing holds him, and still he does not get there: off he goes again
            if (me->isMoving()) { away = 0; return; }
            if ((away += diff) >= 1500) { away = 0; me->GetMotionMaster()->Clear(); me->GetMotionMaster()->MoveChase(v); }
            return;
        }
        away = 0;
        if (!me->isAttackReady()) return;
        if (!me->HasInArc(2.4f, v)) me->SetInFront(v);
        ++swings;
        if (me->IsWithinLOSInMap(v)) me->AttackerStateUpdate(v);
        else      // he is close enough to touch him: a step or a fence between them does not stop the blow, as it would in the core
        {
            CalcDamageInfo d;
            me->CalculateMeleeDamage(v, &d, BASE_ATTACK);
            for (auto& part : d.damages) Unit::DealDamageMods(v, part.damage, &part.absorb);
            v->EngageWithTarget(me);
            me->SendAttackStateUpdate(&d);
            me->DealMeleeDamage(&d, true);
        }
        me->resetAttackTimer();
    }
};
struct AI : public Brawler
{
    AI(Creature* c) : Brawler(c) { }
    uint32 rest = 0, look = 1000;
    float reach = 14.0f; bool always = false;      // how far he looks for enemies of his own; always: also before the player fights
    void DamageTaken(Unit*, uint32& damage, DamageEffectType, SpellSchoolMask) override
    {
        uint32 const floor = std::max<uint32>(1, me->CountPctFromMaxHealth(30));
        damage = me->GetHealth() <= floor ? 0 : std::min(damage, me->GetHealth() - floor);
    }
    void KilledUnit(Unit* v) override
    {
        Creature* c = v ? v->ToCreature() : nullptr; Player* p = Master(me);
        if (!c || !p || !p->IsAlive() || !p->IsInMap(c) || p->GetDistance(c) > 100.0f) return;
        if (c->GetLootRecipient() == p && c->IsDamageEnoughForLootingAndReward()) return;      // the player had a hand in it: the core has paid him
        p->KilledMonster(c->GetCreatureTemplate(), c->GetGUID());
    }
    virtual void Idle(uint32 diff)
    {
        // whoever goes for the player he came with has him to deal with too
        if (look > diff) { look -= diff; return; }
        look = 1000;
        Player* p = Master(me);
        if (!p || me->HasReactState(REACT_PASSIVE) || me->IsImmuneToNPC() || !p->IsInMap(me)) return;
        for (Unit* u : p->getAttackers()) if (Creature* c = u->ToCreature()) if (me->GetDistance(c) < 25.0f) { Engage(me, c); return; }
        if (reach > 0.0f && (always || p->IsInCombat())) if (Creature* c = NearestFoe(me, reach)) Engage(me, c);
    }
    void UpdateAI(uint32 diff) override
    {
        if (me->IsInCombat() || me->GetVictim()) Home(me);
        if (!Keep())
        {
            if ((rest += diff) >= 2000) { rest = 0; if (!me->IsInCombat() && me->GetHealth() < me->GetMaxHealth()) me->ModifyHealth(int32(me->CountPctFromMaxHealth(8))); }
            Idle(diff);
            return;
        }
        Strike(diff);
    }
};
}

// 5.0.2: walking a way of several points as one movement. The places are the director's, so the way is taken as it is given.
namespace Ashes::Route
{
struct Going { std::mutex lock; std::set<ObjectGuid> who; };
inline Going& Now() { static Going g; return g; }
inline bool Busy(Creature const* c) { std::lock_guard<std::mutex> l(Now().lock); return Now().who.count(c->GetGUID()) != 0; }
inline void Hold(Creature const* c) { std::lock_guard<std::mutex> l(Now().lock); Now().who.insert(c->GetGUID()); }
inline void Free(ObjectGuid const& g) { std::lock_guard<std::mutex> l(Now().lock); Now().who.erase(g); }
template <class Done> void Wait(Creature* c, uint32 left, float o, Done done)
{
    c->m_Events.AddEventAtOffset([c, left, o, done]
    {
        bool const there = c->movespline->Finalized();
        if (!there && left && c->IsAlive()) { Wait(c, left - 1, o, done); return; }
        Free(c->GetGUID());
        if (c->IsAlive() && o >= 0.0f) c->SetFacingTo(o);
        done(c);
    }, 300ms);
}
template <class Done> void Go(Creature* c, std::vector<Position> const& way, bool run, Done done, float speed = 0.0f)
{
    if (way.empty() || !c->IsAlive()) return;
    { std::lock_guard<std::mutex> l(Now().lock); Now().who.insert(c->GetGUID()); }
    c->GetMotionMaster()->Clear(); c->GetMotionMaster()->MoveIdle(); c->StopMoving(); c->SetWalk(!run);
    Movement::MoveSplineInit init(c);
    Movement::PointsArray path; path.push_back(G3D::Vector3(c->GetPositionX(), c->GetPositionY(), c->GetPositionZ()));
    // every yard and a half on the real floor, so that nobody floats over a stair or sinks into a slope
    for (Position const& a : way)
    {
        G3D::Vector3 const from = path.back(), to(a.GetPositionX(), a.GetPositionY(), a.GetPositionZ());
        uint32 const n = std::max<uint32>(1, uint32((to - from).length() / 1.5f));
        for (uint32 i = 1; i <= n; ++i)
        {
            G3D::Vector3 q = from + (to - from) * (float(i) / float(n));
            for (float up : { 1.4f, 3.0f })      // the nearest floor first; on a steep slope the straight line may lie further off it
            {
                float const z = c->GetMap()->GetHeight(c->GetPhaseMask(), q.x, q.y, q.z + up, true, 2.0f * up);
                if (std::isfinite(z) && std::abs(z - q.z) < up) { q.z = z; break; }
            }
            path.push_back(q);
        }
    }
    init.MovebyPath(path); init.SetWalk(!run); if (speed > 0.0f) init.SetVelocity(speed);
    init.Launch();
    Wait(c, 400, way.back().GetOrientation(), done);
}
inline void Go(Creature* c, std::vector<Position> const& way, bool run) { Go(c, way, run, [](Creature*) {}); }
}
