// Ashes of Lordaeron 4.2: the Eastern Plaguelands outdoors. SPOILERS.
// Captain Corvell's company at the gate of Tyr's Hand (99645) and its way back (99646), the wall at the Bulwark (99655),
// the dead of Darrowshire (101062) and Betina's notes (99653). Places: content/r420.py.
// Everyone this file brings is a personal summon: only the player whose story it is sees him.
#include "../../shared/ashes_helper.h"
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedCreature.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include "MotionMaster.h"
#include "Chat.h"
#include "Config.h"
#include "GameTime.h"
#include "Map.h"
#include "Opcodes.h"
#include "QuestDef.h"
#include "WorldPacket.h"
#include <algorithm>
#include <cmath>
#include <ctime>
#include <list>
#include <string>
#include <vector>

namespace
{
struct Pos { float x, y, z, o; };
#include "ashes_epl_data.h"
using namespace EData;

constexpr uint32 QGate = 99645, QBack = 99646, QNotes = 99653, QWall = 99655, QBury = 101062;
constexpr uint32 SpellHolyLight = 635, SpellBurst = 46225;      // Blizzard's own; no damage
constexpr uint32 EmoteReady = 333, EmoteEmerge = 449, SoundHorn = 3439;      // the horn at the start of a battleground
constexpr uint32 TickMs = 1000;
constexpr std::size_t Company = std::size(CampAt);

bool Open(Player* p, uint32 q) { return p->GetQuestStatus(q) == QUEST_STATUS_INCOMPLETE; }
bool Full(Player* p, uint32 q) { return p->GetQuestStatus(q) == QUEST_STATUS_COMPLETE; }
bool Held(Player* p, uint32 q) { return Open(p, q) || Full(p, q); }
bool Done(Player* p, uint32 q) { return p->GetQuestRewardStatus(q); }
uint16 Count(Player* p, uint32 q, int32 credit) { return Held(p, q) ? p->GetReqKillOrCastCurrentCount(q, credit) : 0; }
float Dist2(WorldObject const* w, Pos const& a) { return std::hypot(w->GetPositionX() - a.x, w->GetPositionY() - a.y); }
Creature* Get(Player* p, ObjectGuid const& g) { return g && p->IsInWorld() ? ObjectAccessor::GetCreature(*p, g) : nullptr; }
Creature* Living(Player* p, ObjectGuid const& g) { Creature* c = Get(p, g); return c && c->IsAlive() ? c : nullptr; }
void Drop(Player* p, ObjectGuid& g) { if (Creature* c = Get(p, g)) c->DespawnOrUnsummon(); g.Clear(); }
void Drop(Player* p, std::vector<ObjectGuid>& v) { for (ObjectGuid& g : v) Drop(p, g); v.clear(); }
float Ground(Player* p, Pos const& a)
{
    float const g = p->GetMap()->GetHeight(p->GetPhaseMask(), a.x, a.y, a.z + 3.0f, true, 8.0f);
    return std::isfinite(g) && std::abs(g - a.z) < 2.5f ? g : a.z;
}
Creature* Summon(Player* p, uint32 entry, Pos const& a) { return p->SummonCreature(entry, a.x, a.y, Ground(p, a), a.o, TEMPSUMMON_MANUAL_DESPAWN, 0, nullptr, true); }
Creature* Figure(Player* p, uint32 entry, Pos const& a) { Creature* c = Summon(p, entry, a); if (c) { c->SetImmuneToAll(true); c->SetReactState(REACT_PASSIVE); } return c; }
// One who fights: players cannot touch him, other creatures can (shared/ashes_helper.h).
Creature* Fighter(Player* p, uint32 entry, Pos const& a)
{
    Creature* c = Summon(p, entry, a);
    if (c) { c->SetImmuneToNPC(false); c->SetImmuneToPC(true); c->SetReactState(REACT_DEFENSIVE); }
    return c;
}
Creature* Foe(Player* p, uint32 entry, Pos const& a)
{
    Creature* c = Summon(p, entry, a);
    if (c) { c->SetImmuneToNPC(false); c->SetReactState(REACT_DEFENSIVE); c->SetCorpseDelay(25); }
    return c;
}
using Ashes::Helper::Engage;
void Fall(Creature* c)
{
    if (!c || !c->IsAlive()) return;
    c->SetCorpseDelay(600); c->SetHealth(0); c->setDeathState(DeathState::JustDied);
}
void Say(Player* p, Creature* c, uint32 emote, std::string t, bool yell = false)
{
    if (!c || !c->IsAlive()) return;
    for (std::size_t n = t.find("$n"); n != std::string::npos; n = t.find("$n", n + p->GetName().size())) t.replace(n, 2, p->GetName());
    if (yell) c->Yell(t, LANG_UNIVERSAL); else c->Say(t, LANG_UNIVERSAL);
    if (emote) c->HandleEmoteCommand(emote);
}
void RunTo(Creature* c, Pos const& a, bool run = true)
{
    c->SetWalk(!run);
    c->GetMotionMaster()->MovePoint(0, a.x, a.y, a.z, run ? FORCED_MOVEMENT_RUN : FORCED_MOVEMENT_WALK, 0.0f, a.o, true, true);
}
void Flee(Creature* c) { c->CombatStop(true); c->SetImmuneToNPC(true); c->SetReactState(REACT_PASSIVE); c->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0); }

struct Runner { ObjectGuid who; uint32 leg = 0; float ax = 0, ay = 0; bool there = false; };
struct State : DataMap::Base
{
    uint32 tick = 0;
    // the gate
    std::vector<ObjectGuid> men; ObjectGuid captain; bool charge = false, called = false, inside = false; uint32 shout = 0;
    // the way back
    uint32 back = 0, lost = 0, stood = 0; std::vector<Runner> runners; std::vector<ObjectGuid> hunters, rest; bool spoke = false; uint32 talk = 0;
    // the wall
    std::vector<ObjectGuid> guard, foes; ObjectGuid quinn; uint32 wall = 0, wave = 0, line = 0, linger = 0; int32 hour = -1;
    // Darrowshire
    bool burying = false; uint32 grave = 0; std::vector<ObjectGuid> dead;
    // the notes
    bool notes = false;
};
State* Of(Player* p) { return p->CustomData.GetDefault<State>("ashes_epl"); }

std::list<Creature*> Around(Player* p, std::initializer_list<uint32> entries, float range)
{
    std::list<Creature*> all;
    for (uint32 e : entries)
    {
        std::list<Creature*> l; p->GetCreatureListWithEntryInGrid(l, e, range);
        for (Creature* c : l) if (c->IsAlive() && c->IsVisible() && c->InSamePhase(p) && !c->IsInEvadeMode()) all.push_back(c);
    }
    return all;
}
Creature* Nearest(Player* p, Creature* c, std::vector<ObjectGuid> const& of, float range)
{
    Creature* best = nullptr;
    for (ObjectGuid const& g : of) if (Creature* x = Living(p, g)) if (!x->IsImmuneToNPC()) { float const d = c->GetDistance(x); if (d < range) { range = d; best = x; } }
    return best;
}
uint32 AliveOf(Player* p, std::vector<ObjectGuid> const& v) { uint32 n = 0; for (ObjectGuid const& g : v) if (Living(p, g)) ++n; return n; }
// The road between the camp and the gate bends: whoever has it before him goes by way of the halfway point.
void March(Player* p, Creature* m, Pos const& post)
{
    if (Dist2(m, post) > 85.0f && m->GetPositionY() > Way[0].y + 8.0f) { Pos a = Way[0]; a.x += float(m->GetGUID().GetCounter() % 5) - 2.0f; a.z = Ground(p, a); RunTo(m, a); }
    else RunTo(m, post);
}
// A soldier at his post: he takes on the nearest enemy close to it, and goes back to it between fights.
void Fight(Player* p, Creature* man, std::list<Creature*> const& foes, Pos const& post, float reach)
{
    if (!man || !man->IsAlive()) return;
    if (man->GetVictim())
    {
        man->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
        if (Dist2(man, post) > reach + 14.0f) { man->CombatStop(true); March(p, man, post); }
        return;
    }
    Creature* best = nullptr; float bd = reach;
    for (Creature* f : foes) { float const d = man->GetDistance(f); if (d < bd && Dist2(f, post) < reach + 4.0f && man->IsWithinLOSInMap(f)) { bd = d; best = f; } }
    if (best) { Engage(man, best); return; }
    if (Dist2(man, post) > 2.5f) { if (!man->isMoving()) March(p, man, post); return; }
    if (!man->isMoving() && std::abs(man->GetOrientation() - post.o) > 0.2f) man->SetFacingTo(post.o);
}
void Shout(Player* p, uint32& wait, std::vector<ObjectGuid> const& men, char const* const* calls, uint32 n)
{
    if (++wait < 11) return;
    std::vector<Creature*> busy;
    for (ObjectGuid const& g : men) if (Creature* m = Living(p, g)) if (m->GetVictim() && p->GetDistance(m) < 40.0f) busy.push_back(m);
    if (busy.empty()) return;
    wait = urand(0, 4);
    Say(p, busy[urand(0, uint32(busy.size()) - 1)], 0, calls[urand(0, n - 1)], true);
}
// Each of ours takes the nearest of theirs, and the other way round. No more than three at a time go for the player on their own account.
void Melee(Player* p, std::vector<ObjectGuid> const& theirs, std::vector<ObjectGuid> const& ours, float reach)
{
    uint32 on = 0;
    for (ObjectGuid const& g : theirs) if (Creature* f = Living(p, g)) if (f->GetVictim() == p) ++on;
    for (ObjectGuid const& g : ours) if (Creature* m = Living(p, g)) if (!m->GetVictim() && !m->IsImmuneToNPC()) if (Creature* f = Nearest(p, m, theirs, reach)) { m->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0); Engage(m, f); }
    for (ObjectGuid const& g : theirs)
        if (Creature* f = Living(p, g))
        {
            if (f->GetVictim() && f->GetVictim()->IsAlive()) continue;
            Creature* m = Nearest(p, f, ours, 60.0f);
            bool const near = p->IsAlive() && f->GetDistance(p) < 45.0f;
            if (near && on < 3 && (!m || f->GetDistance(p) < f->GetDistance(m) || urand(0, 3) == 0)) { ++on; Engage(f, p); }
            else if (m) Engage(f, m);
        }
}

// ------------------------------------------------------------------------------------------------ the gate of Tyr's Hand (99645)
char const* const GateCalls[] = { "In! Get in there!", "Shields up!", "On your left!", "Watch the priest! Kill the priest!", "For the Dark Lady!", "Don't let them close it!", "Is that all of them?", "Next!" };
void EndGate(Player* p, State& s)
{
    Drop(p, s.men); Drop(p, s.captain); Drop(p, s.hunters); s.runners.clear();
    s.charge = s.called = s.inside = false; s.back = s.lost = s.stood = 0;
}
void EndRally(Player* p, State& s) { Drop(p, s.rest); s.spoke = false; s.talk = 0; }
bool Form(Player* p, State& s, bool inside)
{
    Creature* c = Fighter(p, E_CAPTAIN, inside ? GateAt[0] : Way[1]);
    if (!c) return false;
    s.captain = c->GetGUID();
    if (!inside) c->RemoveNpcFlag(UNIT_NPC_FLAG_QUESTGIVER); else { c->SetImmuneToNPC(true); c->SetReactState(REACT_PASSIVE); }
    for (std::size_t i = 0; i < Company; ++i)
        if (Creature* m = Fighter(p, E_COMPANY, inside ? Breach1[i] : CampAt[i]))
        {
            if (inside || i % 3 == 0) m->SetUInt32Value(UNIT_NPC_EMOTESTATE, inside ? EmoteReady : 378);
            else if (i % 3 == 1) m->SetStandState(UNIT_STAND_STATE_SIT);
            s.men.push_back(m->GetGUID());
        }
    s.charge = s.inside = inside; s.called = inside;
    return true;
}
void StartBack(Player* p, State& s);
void UpdateGate(Player* p, State& s)
{
    bool const fight = Open(p, QGate), won = Full(p, QGate) || (Done(p, QGate) && !Held(p, QBack) && !Done(p, QBack));
    if (s.back) return;
    if (!fight && !won)
    {
        if (!s.men.empty()) { if (Open(p, QBack)) StartBack(p, s); else EndGate(p, s); }
        return;
    }
    if (std::min({ Dist2(p, GateAt[0]), Dist2(p, Way[0]), Dist2(p, Way[1]) }) > 170.0f) { if (!s.men.empty()) EndGate(p, s); return; }
    if (s.men.empty()) { Form(p, s, won); return; }
    Creature* cap = Living(p, s.captain);
    if (!cap) { EndGate(p, s); return; }
    if (!s.charge)
    {
        if (!s.called && p->GetDistance(cap) < 15.0f) { s.called = true; cap->SetFacingToObject(p); Say(p, cap, EMOTE_ONESHOT_SALUTE, "There it is, $n. We go in when you do."); }
        if (Dist2(p, Way[0]) < 34.0f || Dist2(p, GateAt[0]) < 80.0f || Count(p, QGate, E_CR_BREACH))
        {
            s.charge = true;
            Say(p, cap, EMOTE_ONESHOT_SHOUT, "Bulwark! With me!", true);
            for (ObjectGuid const& g : s.men) if (Creature* m = Living(p, g)) { m->SetStandState(UNIT_STAND_STATE_STAND); m->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0); }
        }
        return;
    }
    uint32 const n = Count(p, QGate, E_CR_BREACH);
    Pos const* post = won || n < 4 ? Breach1 : n < 8 ? Breach2 : Breach3;
    std::list<Creature*> const foes = Around(p, { 9447, 9448, 9449, 9450, 9451, 9452 }, 95.0f);
    for (std::size_t i = 0; i < s.men.size() && i < Company; ++i) Fight(p, Get(p, s.men[i]), foes, post[i], won ? 22.0f : 36.0f);
    Shout(p, s.shout, s.men, GateCalls, uint32(std::size(GateCalls)));
    if (!won) { Pos c = post[0]; c.x += 2.6f; c.y -= 2.0f; c.z = Ground(p, c); Fight(p, cap, foes, c, 34.0f); return; }
    // The gate is theirs. She walks into the middle of it and waits for him there.
    if (s.inside) return;
    if (!cap->IsImmuneToNPC()) { Flee(cap); Say(p, cap, EMOTE_ONESHOT_SHOUT, "Hold here! Everybody hold here!", true); RunTo(cap, GateAt[0]); return; }
    if (Dist2(cap, GateAt[0]) > 1.6f) { if (!cap->isMoving()) RunTo(cap, GateAt[0]); return; }
    s.inside = true; cap->SetFacingTo(GateAt[0].o); cap->SetNpcFlag(UNIT_NPC_FLAG_QUESTGIVER | UNIT_NPC_FLAG_GOSSIP);
}

// ------------------------------------------------------------------------------------------------ no further (99646)
void StartBack(Player* p, State& s)
{
    s.back = 1; s.lost = s.stood = 0; s.runners.clear();
    auto run = [&](ObjectGuid const& g)
    {
        Creature* c = Living(p, g);
        if (!c) return;
        Flee(c); c->RemoveNpcFlag(UNIT_NPC_FLAG_QUESTGIVER | UNIT_NPC_FLAG_GOSSIP);
        Runner r; r.who = g; r.ax = frand(-2.8f, 2.8f); r.ay = frand(-2.8f, 2.8f); s.runners.push_back(r);
    };
    run(s.captain); for (ObjectGuid const& g : s.men) run(g);
    p->PlayDirectSound(SoundHorn, p);
    for (Pos const& a : Horn) if (Creature* h = Foe(p, E_CHASER, a)) s.hunters.push_back(h->GetGUID());
}
void MoveBack(Player* p, State& s)
{
    for (std::size_t i = 0; i < s.runners.size(); ++i)
    {
        Runner& r = s.runners[i]; Creature* c = Living(p, r.who);
        if (!c || r.there || c->isMoving()) continue;
        if (i == 0 && Dist2(c, Way[0]) < 6.0f) { r.there = true; continue; }          // the captain goes no further than this
        while (r.leg < std::size(Way) && Dist2(c, Way[r.leg]) < 6.5f) ++r.leg;
        if (r.leg >= std::size(Way)) { r.there = true; continue; }
        Pos a = Way[r.leg]; a.x += r.ax; a.y += r.ay; a.z = Ground(p, a);
        RunTo(c, a);
    }
}
void UpdateBack(Player* p, State& s)
{
    if (!s.back) return;
    if (!p->IsAlive() || !Held(p, QBack) || std::min({ Dist2(p, GateAt[0]), Dist2(p, Way[0]), Dist2(p, Way[1]), Dist2(p, Way[2]) }) > 190.0f) { EndGate(p, s); return; }
    ++s.back;
    Creature* cap = Living(p, s.captain); Creature* first = nullptr;
    for (ObjectGuid const& g : s.hunters) if (Creature* h = Living(p, g)) { first = h; break; }
    if (s.back == 2) Say(p, first, EMOTE_ONESHOT_SHOUT, "Drive them out! Leave none of them standing!", true);
    if (s.back == 4) Say(p, cap, EMOTE_ONESHOT_SHOUT, "Back to the road! Run!", true);
    MoveBack(p, s);
    // One after another they are caught. Two get away.
    if (s.back >= 8 && s.back % 5 == 3 && s.lost < Company - 2)
        for (std::size_t i = 1; i < s.runners.size(); ++i)
            if (Creature* m = Living(p, s.runners[i].who)) if (Nearest(p, m, s.hunters, 14.0f) || p->GetDistance(m) > 30.0f) { Fall(m); ++s.lost; break; }
    if (!s.runners.empty() && s.runners[0].there && cap)
    {
        if (!s.stood)
        {
            cap->SetFacingTo(4.7f); cap->SetImmuneToNPC(false); cap->SetReactState(REACT_DEFENSIVE);
            Say(p, cap, EMOTE_ONESHOT_SHOUT, "Go on! I'm right behind you!", true);
        }
        ++s.stood;
        if (s.stood == 6) Say(p, cap, EMOTE_ONESHOT_ATTACK1H, "Is that all you've got? I was told that there'd be sixty of you!", true);
        if (s.stood > 24 || (s.stood > 10 && Dist2(p, Way[1]) < 40.0f)) Fall(cap);
    }
    // The Crusade does not follow them past the camp.
    std::vector<ObjectGuid> prey; if (cap && s.stood) prey.push_back(s.captain);
    bool const over = p->GetPositionY() > Way[1].y + 25.0f;
    if (!over) Melee(p, s.hunters, prey, 26.0f);
    for (ObjectGuid& g : s.hunters)
        if (Creature* h = Living(p, g))
        {
            if (!over && h->GetPositionY() < Way[1].y + 35.0f) { if (!h->GetVictim() && !h->isMoving()) RunTo(h, Way[0]); continue; }
            if (!h->IsImmuneToPC()) { h->CombatStop(true); h->SetImmuneToAll(true); h->SetReactState(REACT_PASSIVE); RunTo(h, Way[0]); }
            else if (p->GetDistance(h) > 75.0f || Dist2(h, Way[0]) < 5.0f) Drop(p, g);
        }
    // Those who made it sit down on the hill.
    for (std::size_t i = 1; i < s.runners.size(); ++i)
        if (s.runners[i].there) if (Creature* m = Living(p, s.runners[i].who)) if (m->getStandState() == UNIT_STAND_STATE_STAND) { m->SetStandState(UNIT_STAND_STATE_SIT); if (std::find(s.rest.begin(), s.rest.end(), m->GetGUID()) == s.rest.end()) s.rest.push_back(m->GetGUID()); }
}
void UpdateRally(Player* p, State& s)
{
    float const d = Dist2(p, Way[2]);
    if (!Held(p, QBack) || d > 150.0f) { if (!s.rest.empty() && d > 120.0f) EndRally(p, s); return; }
    s.rest.erase(std::remove_if(s.rest.begin(), s.rest.end(), [p](ObjectGuid const& g) { return !Living(p, g); }), s.rest.end());
    uint32 onTheWay = 0;
    for (std::size_t i = 1; i < s.runners.size(); ++i) if (Living(p, s.runners[i].who)) ++onTheWay;
    // He outran them, or he fell and came back alone: the two of them are there all the same.
    if (s.rest.empty() && d < 100.0f && !onTheWay)
        for (std::size_t i = 0; i < 2; ++i) if (Creature* m = Figure(p, E_COMPANY, RallyAt[i])) { m->SetStandState(UNIT_STAND_STATE_SIT); s.rest.push_back(m->GetGUID()); }
    if (s.spoke || s.rest.size() < 2 || d > 16.0f) return;
    Creature* a = Living(p, s.rest[0]); Creature* b = Living(p, s.rest[1]);
    switch (++s.talk)
    {
        case 2: Say(p, a, EMOTE_ONESHOT_QUESTION, "Where's the captain?"); break;
        case 6: Say(p, b, EMOTE_ONESHOT_NO, "Still arguing with them."); break;
        case 11: Say(p, a, EMOTE_ONESHOT_TALK, "Nobody said that there'd be so many."); break;
        case 15: Say(p, b, EMOTE_ONESHOT_TALK, "Somebody wanted to find out."); s.spoke = true; break;
        default: break;
    }
}

// ------------------------------------------------------------------------------------------------ until nightfall (99655)
// The day passes over the wall: this player's sky, and nobody else's. It goes back to the true hour when he leaves.
void Clock(Player* p, int32 hour)
{
    time_t now = time_t(GameTime::GetGameTime().count()); float speed = 1.0f;
    // A server with TimeIsTime has its own day. It tells the client only at login, so its time is worked out here as it does it.
    if (hour < 0 && sConfigMgr->GetOption<bool>("TimeIsTime.Enable", false, false))
    {
        speed = sConfigMgr->GetOption<float>("TimeIsTime.SpeedRate", 1.0f, false);
        time_t const up = time_t(GameTime::GetUptime().count()), start = time_t(sConfigMgr->GetOption<int32>("TimeIsTime.TimeStart", 0, false));
        now = start > 0 ? start + time_t(sConfigMgr->GetOption<float>("TimeIsTime.HourOffset", 0.0f, false) * 3600.0f) : now - up + time_t(double(up) * speed);
    }
    if (hour >= 0)
    {
        std::tm t{}; localtime_r(&now, &t);
        t.tm_hour = hour / 60; t.tm_min = hour % 60; t.tm_isdst = -1; now = std::mktime(&t);
    }
    WorldPacket data(SMSG_LOGIN_SETTIMESPEED, 4 + 4 + 4);
    data.AppendPackedTime(now); data << float(0.01666667f * speed); data << uint32(0);
    p->SendDirectMessage(&data);
}
void Dusk(Player* p, State& s, uint32 kills)
{
    int32 const want = 17 * 60 + 30 + int32(std::min<uint32>(kills, 15)) * 17;       // half past five to a quarter to ten
    if (want == s.hour) return;
    s.hour = want; Clock(p, want);
}
void EndWall(Player* p, State& s)
{
    Drop(p, s.guard); Drop(p, s.foes); Drop(p, s.quinn); s.wall = s.wave = s.line = s.linger = 0;
    if (s.hour >= 0) { s.hour = -1; Clock(p, -1); }
}
struct Talk { uint32 at; uint32 who; uint32 emote; char const* text; };
Talk const WallLines[] = {       // who: 0 to 5 the guards, 9 Quinn
    { 3, 9, EMOTE_ONESHOT_POINT, "There they are. Take your time, all of you. They're not in a hurry." },
    { 22, 0, EMOTE_ONESHOT_EXCLAMATION, "I know that one! He was in my patrol!" }, { 26, 9, EMOTE_ONESHOT_NO, "Not anymore." },
    { 48, 2, EMOTE_ONESHOT_QUESTION, "Is it getting dark yet?" }, { 52, 1, EMOTE_ONESHOT_NO, "You asked me that a minute ago." },
    { 80, 9, EMOTE_ONESHOT_TALK, "That last one owed me money." }, { 84, 2, EMOTE_ONESHOT_QUESTION, "Did you get it?" }, { 88, 9, EMOTE_ONESHOT_LAUGH, "I got his boots." },
    { 118, 1, EMOTE_ONESHOT_TALK, "The sun's on the hills now. Not long." },
};
char const* const WallCalls[] = { "Here they come again!", "Hold the wall!", "Stay down!", "Close it up!", "Watch the left!", "Don't go down after them!" };
void UpdateWall(Player* p, State& s)
{
    float const d = Dist2(p, Wall[1]);
    bool const open = Open(p, QWall), over = Full(p, QWall) || (Done(p, QWall) && !s.guard.empty());
    if ((!open && !over) || d > 150.0f || !p->IsAlive()) { if (!s.guard.empty() || s.hour >= 0) EndWall(p, s); return; }
    if (s.guard.empty())
    {
        if (!open) return;
        for (std::size_t i = 0; i + 1 < std::size(Wall); ++i) if (Creature* m = Fighter(p, E_COMPANY, Wall[i])) { m->SetUInt32Value(UNIT_NPC_EMOTESTATE, EmoteReady); s.guard.push_back(m->GetGUID()); }
        if (Creature* q = Fighter(p, E_QUINN_L, Wall[std::size(Wall) - 1])) { q->SetUInt32Value(UNIT_NPC_EMOTESTATE, EmoteReady); s.quinn = q->GetGUID(); }
        return;
    }
    std::vector<ObjectGuid> ours(s.guard); ours.push_back(s.quinn);
    if (open)
    {
        if (!s.wall) { if (d > 34.0f) return; s.wall = 1; s.wave = 8; }
        ++s.wall;
        Dusk(p, s, Count(p, QWall, E_CR_WALL));
        if (++s.wave >= 11 && AliveOf(p, s.foes) < 7)
        {
            s.wave = 0;
            for (ObjectGuid& g : s.foes) if (Creature* f = Get(p, g); f && !f->IsAlive() && s.foes.size() > 40) Drop(p, g);
            s.foes.erase(std::remove_if(s.foes.begin(), s.foes.end(), [p](ObjectGuid const& g) { return !Get(p, g); }), s.foes.end());
            uint32 const from = urand(0, uint32(std::size(Out)) - 1);
            for (uint32 k = 0; k < 3; ++k)
                if (Creature* f = Foe(p, urand(0, 2) ? E_WFOE_S : E_WFOE_G, Out[(from + k * 3) % std::size(Out)])) { s.foes.push_back(f->GetGUID()); Pos a = Wall[(from + k) % 3]; a.y -= 5.0f; a.z = Ground(p, a); RunTo(f, a); }
        }
        for (Talk const& l : WallLines) if (l.at == s.wall) Say(p, l.who == 9 ? Living(p, s.quinn) : l.who < s.guard.size() ? Living(p, s.guard[l.who]) : nullptr, l.emote, l.text);
        Shout(p, s.shout, s.guard, WallCalls, uint32(std::size(WallCalls)));
    }
    else
    {
        if (++s.linger == 1) { Dusk(p, s, 15); Say(p, Living(p, s.quinn), EMOTE_ONESHOT_TALK, "Listen. They've stopped."); }
        if (s.linger == 5) Say(p, s.guard.size() > 1 ? Living(p, s.guard[1]) : nullptr, EMOTE_ONESHOT_YES, "It's dark. It's dark! We're still here!");
        if (Done(p, QWall) && s.linger > 180) { EndWall(p, s); return; }
        if (Done(p, QWall)) Drop(p, s.quinn);                                                               // he stands by the Executor again
    }
    Melee(p, s.foes, ours, 30.0f);
    // The wall is the post. Nobody follows them down the road.
    for (std::size_t i = 0; i < ours.size() && i < std::size(Wall); ++i)
        if (Creature* m = Living(p, ours[i]))
        {
            if (Dist2(m, Wall[i]) > 34.0f) { m->CombatStop(true); RunTo(m, Wall[i]); continue; }
            if (m->GetVictim() || m->isMoving()) continue;
            if (Dist2(m, Wall[i]) > 2.0f) RunTo(m, Wall[i], false); else { if (std::abs(m->GetOrientation() - Wall[i].o) > 0.2f) m->SetFacingTo(Wall[i].o); m->SetUInt32Value(UNIT_NPC_EMOTESTATE, open ? EmoteReady : 0); }
        }
}

// ------------------------------------------------------------------------------------------------ Darrowshire (101062)
// They come one after another out of the village, and lie down in front of her. The spoken lines belong to the field engine.
void UpdateGraves(Player* p, State& s)
{
    if (Held(p, QBury)) { s.burying = true; return; }
    if (!s.burying && !s.grave) return;
    if (s.burying) { s.burying = false; if (!Done(p, QBury) || Dist2(p, GraveAt[0]) > 25.0f) return; s.grave = 1; }
    if (Dist2(p, GraveAt[0]) > 70.0f) { Drop(p, s.dead); s.grave = 0; return; }
    Creature* e = p->FindNearestCreature(E_ELENORA_D, 60.0f, true);
    uint32 const t = s.grave++;
    // she looks at the place where they will lie, and at nothing else (5.0.1)
    if (t < 35 && e && !e->isMoving() && std::abs(e->GetOrientation() - GraveAt[0].o) > 0.05f) e->SetFacingTo(GraveAt[0].o);
    if (t == 2 && e) e->SetStandState(UNIT_STAND_STATE_KNEEL);
    if (t >= 3 && (t - 3) % 4 == 0 && (t - 3) / 4 < std::size(Graves))
    {
        std::size_t const i = (t - 3) / 4;
        if (Creature* g = Figure(p, i % 2 ? E_GHOST_F : E_GHOST_M, GhostsFrom[i])) { s.dead.push_back(g->GetGUID()); RunTo(g, Graves[i], false); }
    }
    for (std::size_t i = 0; i < s.dead.size(); ++i)
        if (Creature* g = Living(p, s.dead[i])) if (!g->isMoving() && Dist2(g, Graves[i]) < 1.8f && g->getStandState() == UNIT_STAND_STATE_STAND)
        {
            g->HandleEmoteCommand(EMOTE_ONESHOT_BOW);
            g->m_Events.AddEventAtOffset([g] { g->SetStandState(UNIT_STAND_STATE_SLEEP); }, 2500ms);
        }
    // She calls the Light for them. It is the first time since the hill.
    if (t == 35 && e) { e->SetStandState(UNIT_STAND_STATE_STAND); e->HandleEmoteCommand(EMOTE_ONESHOT_SPELL_CAST_OMNI); }
    if (t >= 36 && t < 36 + s.dead.size()) if (Creature* g = Living(p, s.dead[t - 36])) { if (e) e->CastSpell(g, SpellHolyLight, true); g->DespawnOrUnsummon(3500ms); }
    if (t > 60) { Drop(p, s.dead); s.grave = 0; }
}

// ------------------------------------------------------------------------------------------------ the player
class ashes_epl_player final : public PlayerScript
{
public:
    ashes_epl_player() : PlayerScript("ashes_epl_player", { PLAYERHOOK_ON_UPDATE, PLAYERHOOK_ON_BEFORE_LOGOUT, PLAYERHOOK_ON_BEFORE_TELEPORT }) { }
    static void Clear(Player* p, bool leaving)
    {
        State& s = *Of(p);
        EndGate(p, s); EndRally(p, s); if (leaving) s.hour = -1;
        EndWall(p, s); Drop(p, s.dead); s.grave = 0; s.burying = false;
    }
    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        if (!p->IsInWorld()) return;
        State& s = *Of(p);
        if ((s.tick += diff) < TickMs) return;
        s.tick = 0;
        if (p->GetMapId() != 0 || p->GetPositionX() < 1300.0f || p->GetPositionY() > -600.0f)
        {
            if (!s.men.empty() || !s.guard.empty() || !s.rest.empty() || s.hour >= 0 || s.back) Clear(p, false);
            return;
        }
        UpdateWall(p, s); UpdateBack(p, s);
        if (!p->IsAlive()) { if (!s.men.empty() || !s.dead.empty()) { EndGate(p, s); Drop(p, s.dead); s.grave = 0; } return; }
        UpdateGate(p, s); UpdateRally(p, s); UpdateGraves(p, s);
        if (Open(p, QNotes)) s.notes = true; else if (s.notes) { s.notes = false; p->UpdateForQuestWorldObjects(); }      // the pages stop sparkling
    }
    void OnPlayerBeforeLogout(Player* p) override { Clear(p, true); }
    bool OnPlayerBeforeTeleport(Player* p, uint32 map, float x, float y, float /*z*/, float /*o*/, uint32 /*options*/, Unit* /*target*/) override
    {
        if (p->IsInWorld() && (map != p->GetMapId() || std::hypot(p->GetPositionX() - x, p->GetPositionY() - y) > 200.0f)) Clear(p, false);
        return true;
    }
};
}  // namespace

void AddSC_ashes_epl() { new ashes_epl_player(); }
