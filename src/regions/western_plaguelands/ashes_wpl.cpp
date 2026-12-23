// Ashes of Lordaeron 4.1: the Western Plaguelands. SPOILERS.
// The deathguards in the first street (99148), the storming of the Scarlet camp (99142), Quinn and Rane before the square
// (105), the hour of Andorhal and the way out of it (99150), Ballador's ring on Sorrow Hill (101066), and the things that
// can be used or touched. Places come from the director's table and his map squares (content/r410.py).
// Everyone this file brings is a personal summon: only the player whose story it is sees him.
#include "../../shared/ashes_helper.h"
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "GameObject.h"
#include "Item.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "ObjectAccessor.h"
#include "TemporarySummon.h"
#include "MotionMaster.h"
#include "Chat.h"
#include "Map.h"
#include "Opcodes.h"
#include "QuestDef.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <cmath>
#include <list>
#include <set>
#include <string>
#include <vector>

namespace Ashes::Arrival
{
void ShowNecropolis(Player* p, float x, float y, float z, float size);
void HideNecropolis(Player* p);
}
namespace
{
struct Pos { float x, y, z, o; };
#include "ashes_wpl_data.h"
using namespace WData;

constexpr uint32 QCamp = 99142, QSupper = 99144, QStreet = 99148, QAraj = 105, QHour = 99150, QBurned = 101051, QSix = 101058, QBallador = 101066;
// Blizzard's own spells. None of the first four does damage.
constexpr uint32 SpellBurst = 46225, SpellRumble = 33271, SpellTremor = 45849, SpellHolyLight = 635;
constexpr uint32 SpellConsecration = 20922, SpellHammer = 5589, SpellSmite = 10934;
constexpr uint32 PlagueFog = 191371;
constexpr uint32 WeatherLight = 2556, HourLight = 2508;       // the light of the Lich King's storm of souls
constexpr uint32 EmoteEmerge = 449, EmoteReady = 333;
constexpr uint32 TickMs = 1000;

bool Open(Player* p, uint32 q) { return p->GetQuestStatus(q) == QUEST_STATUS_INCOMPLETE; }
bool Held(Player* p, uint32 q) { QuestStatus const s = p->GetQuestStatus(q); return s == QUEST_STATUS_INCOMPLETE || s == QUEST_STATUS_COMPLETE; }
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
Creature* Summon(Player* p, uint32 entry, Pos const& a)
{
    return p->SummonCreature(entry, a.x, a.y, Ground(p, a), a.o, TEMPSUMMON_MANUAL_DESPAWN, 0, nullptr, true);
}
Creature* Figure(Player* p, uint32 entry, Pos const& a) { Creature* c = Summon(p, entry, a); if (c) c->SetImmuneToNPC(true); return c; }
// One who fights: players cannot touch him, other creatures can. His script keeps him on his feet and leaves the kill to the player.
Creature* Fighter(Player* p, uint32 entry, Pos const& a)
{
    Creature* c = Summon(p, entry, a);
    if (c) { c->SetImmuneToNPC(false); c->SetImmuneToPC(true); c->SetReactState(REACT_DEFENSIVE); }
    return c;
}
Creature* Foe(Player* p, uint32 entry, Pos const& a, bool rises)
{
    Creature* c = Summon(p, entry, a);
    if (!c) return nullptr;
    c->SetImmuneToNPC(false); c->SetReactState(REACT_DEFENSIVE);
    c->SetCorpseDelay(20);
    if (entry == E_RISEN) { c->SetMaxHealth(std::max<uint32>(1, c->GetMaxHealth() / 2)); c->SetFullHealth(); }
    if (rises) c->HandleEmoteCommand(EmoteEmerge);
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
    if (yell) c->Yell(t, LANG_UNIVERSAL);
    else if (p->GetDistance(c) < 24.0f) c->Say(t, LANG_UNIVERSAL);
    else { WorldPacket data; ChatHandler::BuildChatPacket(data, CHAT_MSG_MONSTER_SAY, LANG_UNIVERSAL, c, p, t); p->SendDirectMessage(&data); }
    if (emote) c->HandleEmoteCommand(emote);
}
void RunTo(Creature* c, Pos const& a, bool run = true)
{
    c->SetWalk(!run);
    c->GetMotionMaster()->MovePoint(0, a.x, a.y, a.z, run ? FORCED_MOVEMENT_RUN : FORCED_MOVEMENT_WALK, 0.0f, a.o, true, true);
}
void Light(Player* p, uint32 light, uint32 fade)
{
    WorldPacket data(SMSG_OVERRIDE_LIGHT, 4 + 4 + 4);
    data << uint32(WeatherLight) << uint32(light) << uint32(fade);
    p->SendDirectMessage(&data);
}
void Fog(Player* p, Pos const& a, uint32 secs) { p->SummonGameObject(PlagueFog, a.x, a.y, a.z, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, secs); }

// ------------------------------------------------------------------------------------------------ the player's state
enum class Hour : uint8 { Off, Ours, Hold, Run, Gate, Over };
struct Runner { ObjectGuid who; uint32 leg = 0; Pos aside{}; bool held = false; };
struct Rising { ObjectGuid body; Pos at{}; uint32 wait = 0; };
struct State : DataMap::Base
{
    uint32 tick = 0;
    std::vector<ObjectGuid> line;                                   // 99148
    std::vector<ObjectGuid> squad, relief; bool charge = false, called = false, relieved = false;   // 99142
    ObjectGuid quinn, rane; uint32 meet = 0; bool joined = false, parted = false;                   // 105
    // the hour
    Hour hour = Hour::Off; uint32 t = 0, bored = 0;
    std::vector<ObjectGuid> men, foes, gate; std::vector<Runner> runners; std::vector<Rising> rising;
    ObjectGuid derr, hq, hr, marrow, araj, wounded; uint32 ambushed = 0, fallen = 0; bool sky = false, passed = false;
    // the ring
    ObjectGuid ball, elenora, malrec, aldric; std::vector<ObjectGuid> ring; uint32 ringStep = 0, ringTime = 0, burned = 0;
    std::set<ObjectGuid> examined;
    uint32 shout = 0, talk = 0;
    std::vector<ObjectGuid> diners; uint32 supper = 0, pots = 0; bool pouring = false, eaten = false;       // 99144
};
State* Of(Player* p) { return p->CustomData.GetDefault<State>("ashes_wpl"); }

std::list<Creature*> Around(Player* p, std::initializer_list<uint32> entries, float range)
{
    std::list<Creature*> all;
    for (uint32 e : entries) { std::list<Creature*> l; p->GetCreatureListWithEntryInGrid(l, e, range); for (Creature* c : l) if (c->IsAlive() && c->IsVisible() && c->InSamePhase(p) && !c->IsInEvadeMode()) all.push_back(c); }
    return all;
}
// A man at his post: he takes on the nearest enemy close to it, and goes back to it between fights.
void Fight(Creature* man, std::list<Creature*> const& foes, Pos const& post, float reach)
{
    if (!man || !man->IsAlive()) return;
    if (man->GetVictim())
    {
        man->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
        if (Dist2(man, post) > reach + 10.0f) { man->CombatStop(true); RunTo(man, post); }
        return;
    }
    Creature* best = nullptr; float bd = reach;
    for (Creature* f : foes) { float const d = man->GetDistance(f); if (d < bd && Dist2(f, post) < reach + 4.0f && man->IsWithinLOSInMap(f)) { bd = d; best = f; } }
    if (best) { Engage(man, best); return; }
    if (Dist2(man, post) > 2.5f) { if (!man->isMoving()) RunTo(man, post); return; }
    if (!man->isMoving() && std::abs(man->GetOrientation() - post.o) > 0.2f) man->SetFacingTo(post.o);
}
// Someone at the player's side.
void Assist(Player* p, Creature* f, float angle)
{
    if (!f || !f->IsAlive()) return;
    auto follow = [&] { if (f->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE) f->GetMotionMaster()->MoveFollow(p, 2.6f, angle); };
    if (!f->IsInCombat() && p->GetDistance(f) > 45.0f) { f->NearTeleportTo(p->GetPositionX(), p->GetPositionY(), p->GetPositionZ(), p->GetOrientation()); follow(); return; }
    if (f->IsInCombat() && p->GetDistance(f) > 30.0f) { f->CombatStop(true); follow(); return; }
    Unit* v = p->GetVictim();
    Creature* t = v ? v->ToCreature() : nullptr;
    if (!t && p->IsInCombat() && !p->getAttackers().empty()) t = (*p->getAttackers().begin())->ToCreature();
    if (t && t->IsAlive() && f->GetDistance(t) < 30.0f) { if (f->GetVictim() != t) Engage(f, t); return; }
    if (!f->IsInCombat()) follow();
}

// What soldiers call out while they are at it.
void Shout(Player* p, State& s, std::vector<ObjectGuid> const& men)
{
    static char const* const Calls[] = { "Stay down!", "On your left!", "Keep the line!", "Next!", "For the Dark Lady!", "This one's still moving!", "Don't stop now!", "Behind you!" };
    if (++s.shout < 11) return;
    std::vector<Creature*> busy;
    for (ObjectGuid const& g : men) if (Creature* m = Living(p, g)) if (m->GetVictim() && p->GetDistance(m) < 40.0f) busy.push_back(m);
    if (busy.empty()) return;
    s.shout = urand(0, 4);
    Say(p, busy[urand(0, uint32(busy.size()) - 1)], 0, Calls[urand(0, uint32(std::size(Calls)) - 1)], true);
}
// ------------------------------------------------------------------------------------------------ the first street (99148)
void UpdateStreet(Player* p, State& s)
{
    bool const want = Held(p, QStreet);
    if (!want || Dist2(p, Line2[0]) > 230.0f) { Drop(p, s.line); return; }
    std::vector<Pos> posts(std::begin(Line1), std::end(Line1));
    // The line moves up the street with what has been cleared.
    uint32 const cleared = Count(p, QStreet, 1787) + Count(p, QStreet, 1795);
    if (cleared >= 7) posts.insert(posts.end(), std::begin(Line2), std::end(Line2));
    if (cleared >= 14) posts.insert(posts.end(), std::begin(Line3), std::end(Line3));
    std::list<Creature*> const foes = Around(p, { 1787, 1795, 1794, 1789, 1788 }, 100.0f);
    for (std::size_t i = 0; i < posts.size(); ++i)
    {
        if (i >= s.line.size())
        {
            // The next ones come up from the post behind.
            Creature* m = Fighter(p, E_SOLDIER, i < std::size(Line1) ? posts[i] : posts[i % std::size(Line1)]);
            if (!m) return;
            s.line.push_back(m->GetGUID());
            if (i >= std::size(Line1)) RunTo(m, posts[i]);
            continue;
        }
        Fight(Get(p, s.line[i]), foes, posts[i], 32.0f);
    }
    Shout(p, s, s.line);
}

// ------------------------------------------------------------------------------------------------ the camp between the farms (99142)
void UpdateSquad(Player* p, State& s)
{
    if (!Held(p, QCamp) || Dist2(p, Camp[0]) > 260.0f) { Drop(p, s.squad); Drop(p, s.relief); s.charge = s.called = s.relieved = false; return; }
    if (s.squad.empty())
    {
        if (Dist2(p, Squad[0]) > 170.0f && Dist2(p, Camp[0]) > 90.0f) return;
        for (Pos const& a : Squad) if (Creature* m = Fighter(p, E_SOLDIER, a)) { m->SetUInt32Value(UNIT_NPC_EMOTESTATE, EmoteReady); s.squad.push_back(m->GetGUID()); }
        return;
    }
    Creature* first = Get(p, s.squad[0]);
    if (!s.charge)
    {
        if (!s.called && first && p->GetDistance(first) < 14.0f) { s.called = true; Say(p, first, EMOTE_ONESHOT_SALUTE, "We go when you go, $n."); }
        if (Dist2(p, Camp[0]) < 58.0f || (Open(p, QCamp) && Count(p, QCamp, E_CR_SCARLET))) { s.charge = true; Say(p, first, EMOTE_ONESHOT_SHOUT, "In! Before they form up!", true); }
        return;
    }
    std::list<Creature*> const foes = Around(p, { 1831, 10605, 1835, E_SCARLET_NEW }, 90.0f);
    for (std::size_t i = 0; i < s.squad.size() && i < std::size(CampPosts); ++i) Fight(Get(p, s.squad[i]), foes, CampPosts[i], 38.0f);
    Shout(p, s, s.squad);
    // Hearthglen has seen the smoke: a few more run in from the north, once.
    if (!s.relieved && Open(p, QCamp) && Count(p, QCamp, E_CR_SCARLET) >= 5 && Dist2(p, Camp[0]) < 70.0f)
    {
        s.relieved = true;
        for (Pos const& a : Relief)
            if (Creature* c = p->SummonCreature(E_SCARLET_NEW, a.x, a.y, Ground(p, a), a.o, TEMPSUMMON_TIMED_OR_CORPSE_DESPAWN, 240000, nullptr, true))
            {
                c->SetImmuneToNPC(false); s.relief.push_back(c->GetGUID());
                if (s.relief.size() == 1) c->Yell("Hearthglen! To the camp!", LANG_COMMON);
                Creature* m = s.relief.size() % 2 ? nullptr : Living(p, s.squad[s.relief.size() % s.squad.size()]);
                if (m) Engage(c, m); else if (c->AI()) c->AI()->AttackStart(p);
            }
    }
}

// ------------------------------------------------------------------------------------------------ Quinn and Rane before the square (105)
struct Talk { uint32 at; uint32 who; uint32 emote; char const* text; };
Talk const MeetLines[] = {
    { 1, 1, EMOTE_ONESHOT_TALK, "So he came himself, after all." },
    { 4, 0, EMOTE_ONESHOT_TALK, "I told Derrington I knew somebody in the town." },
    { 8, 1, EMOTE_ONESHOT_QUESTION, "Did you tell him who?" },
    { 11, 0, EMOTE_ONESHOT_NO, "No." },
    { 14, 1, EMOTE_ONESHOT_TALK, "Then you've learned something. Lead on, $n. We're right behind you." },
};
void UpdateMeeting(Player* p, State& s)
{
    bool const open = Open(p, QAraj), held = Held(p, QAraj);
    if (!held || Dist2(p, ArajAt[0]) > 330.0f)
    {
        if (s.quinn || s.rane) { Drop(p, s.quinn); Drop(p, s.rane); }
        s.meet = 0; s.joined = s.parted = false;
        return;
    }
    Creature* q = Get(p, s.quinn); Creature* r = Get(p, s.rane);
    if (!q || !r)
    {
        if (!open || (!s.joined && Dist2(p, Meet[0]) > 120.0f)) return;
        Drop(p, s.quinn); Drop(p, s.rane);
        q = Fighter(p, E_QUINN_F, Meet[0]); r = Fighter(p, E_RANE_F, Meet[1]);
        if (q) s.quinn = q->GetGUID();
        if (r) s.rane = r->GetGUID();
        return;
    }
    if (!s.joined)
    {
        if (!s.meet && p->GetDistance(q) < 10.0f && !p->IsInCombat()) s.meet = 1;
        else if (!s.meet && Dist2(p, ArajAt[0]) < 40.0f) s.joined = true;   // he has gone past them: they come after him
        if (!s.meet) return;
        for (Talk const& l : MeetLines)
            if (l.at == s.meet)
            {
                q->SetFacingToObject(r); r->SetFacingToObject(q);
                Say(p, l.who ? r : q, l.emote, l.text);
            }
        if (++s.meet > 15 || p->IsInCombat()) s.joined = true;
        return;
    }
    if (!open && !s.parted && !p->IsInCombat())
    {
        s.parted = true;
        Say(p, q, EMOTE_ONESHOT_TALK, "That's it? I thought there'd be more of him.");
    }
    Assist(p, q, float(M_PI) * 0.75f); Assist(p, r, float(M_PI) * 1.25f);
}

// ------------------------------------------------------------------------------------------------ the hour (99150)
Creature* Nearest(Player* p, Creature* c, std::vector<ObjectGuid> const& of, float range)
{
    Creature* best = nullptr;
    for (ObjectGuid const& g : of) if (Creature* x = Living(p, g)) if (!x->IsImmuneToNPC()) { float const d = c->GetDistance(x); if (d < range) { range = d; best = x; } }
    return best;
}
uint32 OnPlayer(Player* p, State& s) { uint32 n = 0; for (ObjectGuid const& g : s.foes) if (Creature* f = Living(p, g)) if (f->GetVictim() == p) ++n; return n; }
uint32 AliveOf(Player* p, std::vector<ObjectGuid> const& v) { uint32 n = 0; for (ObjectGuid const& g : v) if (Living(p, g)) ++n; return n; }
void AddFoe(Player* p, State& s, uint32 entry, Pos const& a, bool rises) { if (Creature* f = Foe(p, entry, a, rises)) s.foes.push_back(f->GetGUID()); }
// Everybody without an opponent takes the nearest. No more than two at a time go for the player on their own account.
void Melee(Player* p, State& s, std::vector<ObjectGuid> const& ours)
{
    for (ObjectGuid const& g : s.foes) if (Creature* f = Living(p, g)) if (f->IsInCombat()) Ashes::Helper::Home(f);      // no leash
    for (ObjectGuid const& g : ours) if (Creature* m = Living(p, g)) if (!m->GetVictim() && !m->IsImmuneToNPC()) if (Creature* f = Nearest(p, m, s.foes, 32.0f)) { m->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0); Engage(m, f); }
    uint32 on = OnPlayer(p, s);
    for (ObjectGuid const& g : s.foes)
        if (Creature* f = Living(p, g))
        {
            if (f->GetVictim() && f->GetVictim()->IsAlive()) continue;
            Creature* m = Nearest(p, f, ours, 45.0f);
            if (on < 2 && f->GetDistance(p) < 30.0f && (!m || urand(0, 3) == 0)) { ++on; if (f->AI()) f->AI()->AttackStart(p); }
            else if (m) Engage(f, m);
            else if (on < 3 && f->GetDistance(p) < 40.0f) { ++on; if (f->AI()) f->AI()->AttackStart(p); }
        }
}
void ManFalls(State& s, Creature* m)
{
    if (!m) return;
    Rising r; r.body = m->GetGUID(); r.at = { m->GetPositionX(), m->GetPositionY(), m->GetPositionZ(), m->GetOrientation() }; r.wait = 5;
    s.rising.push_back(r); Fall(m);
}
void Raise(Player* p, State& s)
{
    for (std::size_t i = 0; i < s.rising.size();)
    {
        Rising& r = s.rising[i];
        if (--r.wait) { ++i; continue; }
        Drop(p, r.body);
        AddFoe(p, s, E_RISEN, r.at, true);
        s.rising.erase(s.rising.begin() + i);
    }
}
void EndHour(Player* p, State& s)
{
    Drop(p, s.men); Drop(p, s.foes); Drop(p, s.gate);
    for (Rising& r : s.rising) Drop(p, r.body);
    s.rising.clear(); s.runners.clear();
    for (ObjectGuid* g : { &s.derr, &s.hq, &s.hr, &s.marrow, &s.araj, &s.wounded }) Drop(p, *g);
    if (s.sky) { s.sky = false; Light(p, 0, 9000); Ashes::Arrival::HideNecropolis(p); }
    s.hour = Hour::Off; s.t = s.ambushed = s.fallen = s.bored = 0; s.passed = false;
}
void Populate(Player* p, State& s)
{
    s.hour = Hour::Ours; s.t = 0;
    for (Pos const& a : Square) if (Creature* m = Fighter(p, E_SOLDIER, a)) s.men.push_back(m->GetGUID());
    for (Pos const& a : Street) if (Creature* m = Fighter(p, E_SOLDIER, a)) s.men.push_back(m->GetGUID());
    // What a town looks like that has just been taken: talk, looking about, a rest, the dead turned over.
    static uint32 const Doing[] = { 378, 378, 0, 68, 378, 378, 378, 333, 0, 69, 378, 378, 0, 378, 378, 0, 68, 333, 378, 378 };
    for (std::size_t i = 0; i < s.men.size() && i < std::size(Doing); ++i) if (Creature* m = Living(p, s.men[i])) { if (Doing[i]) m->SetUInt32Value(UNIT_NPC_EMOTESTATE, Doing[i]); else if (i % 3 == 0) m->SetStandState(UNIT_STAND_STATE_SIT); }
    if (Creature* c = Fighter(p, E_QUINN_F, SquareQ[0])) s.hq = c->GetGUID();
    if (Creature* c = Fighter(p, E_RANE_F, SquareQ[1])) s.hr = c->GetGUID();
    if (Creature* c = Fighter(p, E_MARROW_F, SquareQ[2])) s.marrow = c->GetGUID();
    for (std::size_t i = 0; i < std::size(Gate); ++i)
        if (Creature* c = Fighter(p, i == 0 ? E_ALDRIC_F : i % 2 ? E_RECRUIT_M : E_RECRUIT_F, Gate[i])) { c->SetUInt32Value(UNIT_NPC_EMOTESTATE, i ? EmoteReady : 0); s.gate.push_back(c->GetGUID()); }
}
void StartRun(Player* p, State& s)
{
    s.hour = Hour::Run; s.t = 0; s.ambushed = 0;
    if (Creature* w = Figure(p, E_WOUNDED, Dying[0])) { w->SetStandState(UNIT_STAND_STATE_SIT); s.wounded = w->GetGUID(); }
    auto run = [&](ObjectGuid const& g)
    {
        Creature* c = Living(p, g);
        if (!c) return;
        c->CombatStop(true); c->SetImmuneToNPC(true); c->SetReactState(REACT_PASSIVE); c->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0);
        Runner r; r.who = g; r.aside = { frand(-2.6f, 2.6f), frand(-2.6f, 2.6f), 0.0f, 0.0f };
        s.runners.push_back(r);
    };
    run(s.derr); run(s.hq); run(s.hr);
    // The street's men run. Whoever is still up in the square stays there.
    for (std::size_t i = std::size(Square); i < s.men.size(); ++i) run(s.men[i]);
}
void MoveRunners(Player* p, State& s)
{
    for (Runner& r : s.runners)
    {
        Creature* c = Living(p, r.who);
        if (!c || r.held || c->isMoving()) continue;
        while (r.leg < std::size(Way) && Dist2(c, Way[r.leg]) < 6.0f) ++r.leg;
        if (r.leg >= std::size(Way)) { c->SetVisible(false); r.held = true; continue; }
        Pos a = Way[r.leg]; a.x += r.aside.x; a.y += r.aside.y; a.o = 0.6f;
        a.z = Ground(p, a);
        RunTo(c, a);
    }
}
Runner* RunnerOf(State& s, ObjectGuid const& g) { for (Runner& r : s.runners) if (r.who == g) return &r; return nullptr; }
// Rane has hold of a man who is still talking. Quinn has seen what he is turning into.
void DyingMan(Player* p, State& s)
{
    Creature* r = Living(p, s.hr); Creature* q = Living(p, s.hq); Creature* w = Get(p, s.wounded);
    Runner* rr = RunnerOf(s, s.hr); Runner* rq = RunnerOf(s, s.hq);
    if (!r || !q || !rr || !rq) return;
    switch (s.t)
    {
        case 1:
            rr->held = rq->held = true;
            RunTo(r, { Dying[0].x + 1.4f, Dying[0].y + 0.6f, Dying[0].z, 3.6f }); RunTo(q, { Dying[0].x + 3.6f, Dying[0].y - 1.2f, Dying[0].z, 2.8f });
            break;
        case 9: if (w) { r->SetFacingToObject(w); r->SetStandState(UNIT_STAND_STATE_KNEEL); } Say(p, r, 0, "This one's still talking! Help me with him!"); break;
        case 12: Say(p, q, EMOTE_ONESHOT_NO, "Rane, let go of him."); break;
        case 14: Say(p, q, EMOTE_ONESHOT_ATTACK1H, "Let go!"); r->SetStandState(UNIT_STAND_STATE_STAND); break;
        case 15: if (w) { Pos const a{ w->GetPositionX(), w->GetPositionY(), w->GetPositionZ(), w->GetOrientation() }; Drop(p, s.wounded); AddFoe(p, s, E_RISEN, a, true); } break;
        case 17: r->SetFacingToObject(q); Say(p, r, EMOTE_ONESHOT_ATTACK_UNARMED, "Don't you ever do that to me again!"); break;
        case 19: rr->held = rq->held = false; break;
        default: break;
    }
}
void UpdateHour(Player* p, State& s)
{
    QuestStatus const st = p->GetQuestStatus(QHour);
    bool const ours = Done(p, QAraj) && !Done(p, QHour);
    if (!p->IsAlive()) { if (s.hour != Hour::Off) EndHour(p, s); return; }
    if (!ours || (st == QUEST_STATUS_COMPLETE && s.hour != Hour::Gate && s.hour != Hour::Over)) { if (s.hour != Hour::Off) EndHour(p, s); return; }
    if (st == QUEST_STATUS_NONE && s.hour > Hour::Ours) { EndHour(p, s); return; }      // given up in the middle of it
    if (Dist2(p, ArajAt[0]) > 420.0f) { if (s.hour != Hour::Off) EndHour(p, s); return; }
    bool const held = st == QUEST_STATUS_INCOMPLETE && p->GetReqKillOrCastCurrentCount(QHour, int32(E_CR_HOLD));
    // Once the town is lost there is only the road left: a player who died on the way, or logged out, just has to reach it.
    if (held && s.hour == Hour::Off) { if (Dist2(p, Way[3]) < 14.0f) p->KilledMonsterCredit(E_CR_OUT); return; }

    if (s.hour == Hour::Off)
    {
        if (st != QUEST_STATUS_COMPLETE && (Dist2(p, ArajAt[0]) < 200.0f || Dist2(p, Gate[0]) < 130.0f)) Populate(p, s);
        return;
    }
    ++s.t;
    switch (s.hour)
    {
        case Hour::Ours:
        {
            if (st == QUEST_STATUS_INCOMPLETE && Dist2(p, ArajAt[0]) < 45.0f)
            {
                s.hour = Hour::Hold; s.t = 0;
                if (Creature* d = Fighter(p, E_DERR_F, DerrAt[0])) s.derr = d->GetGUID();
                break;
            }
            if (s.t % 4 == 0 && !s.men.empty())      // an army that believes it has won
                if (Creature* m = Living(p, s.men[urand(0, uint32(s.men.size()) - 1)])) if (m->getStandState() == UNIT_STAND_STATE_STAND)
                {
                    static uint32 const Glad[] = { EMOTE_ONESHOT_CHEER, EMOTE_ONESHOT_TALK, EMOTE_ONESHOT_LAUGH, EMOTE_ONESHOT_POINT, EMOTE_ONESHOT_EXCLAMATION, EMOTE_ONESHOT_YES };
                    m->HandleEmoteCommand(Glad[urand(0, 5)]);
                }
            if (++s.talk >= 13)
            {
                static char const* const Lines[] = { "Whose town is it?", "Look at that. Not one of them left standing.", "Don't touch the grain. Dithers counted it.", "I give it a week.",
                    "Has anyone seen the third patrol?", "We should have done this years ago.", "Find me something to sit on.", "Is that all a lich is? A pile of cloth?", "Somebody burn these before they start to smell.", "So this is Andorhal. I expected more of it." };
                std::vector<Creature*> near;
                for (ObjectGuid const& g : s.men) if (Creature* m = Living(p, g)) if (p->GetDistance(m) < 22.0f) near.push_back(m);
                if (!near.empty()) { s.talk = 0; Say(p, near[urand(0, uint32(near.size()) - 1)], EMOTE_ONESHOT_TALK, Lines[urand(0, uint32(std::size(Lines)) - 1)]); }
            }
            break;
        }
        case Hour::Hold:
        {
            if (s.t == 21 || s.t == 24) for (ObjectGuid const& g : s.men) if (Creature* x = Living(p, g)) { x->SetStandState(UNIT_STAND_STATE_STAND); if (!x->GetVictim()) x->SetUInt32Value(UNIT_NPC_EMOTESTATE, EmoteReady); }
            Creature* d = Living(p, s.derr); Creature* m = Living(p, s.marrow); Creature* q = Living(p, s.hq); Creature* a = Living(p, s.araj);
            switch (s.t)
            {
                case 3: Say(p, d, EMOTE_ONESHOT_TALK, "Where was I. \"The road to the east lies open.\" Read that back to me."); break;
                case 9: Say(p, m, EMOTE_ONESHOT_TALK, "Executor, the bodies from the south street. Did you have them moved?"); break;
                case 13: Say(p, d, EMOTE_ONESHOT_QUESTION, "Moved? No. Why would I have them moved?"); break;
                case 17: Say(p, q, EMOTE_ONESHOT_QUESTION, "$n, that shard. Was that all there was of him?"); break;
                case 21:
                    s.sky = true;
                    Light(p, HourLight, 2500); p->CastSpell(p, SpellRumble, true); p->CastSpell(p, SpellTremor, true);
                    Ashes::Arrival::ShowNecropolis(p, Over[0].x, Over[0].y, Over[0].z, 3.0f);
                    break;
                case 24: Say(p, m, EMOTE_ONESHOT_SHOUT, "Backs together, all of you! Now!", true); p->CastSpell(p, SpellRumble, true); break;
                case 27:
                    if (Creature* l = Figure(p, E_ARAJ_H, ArajAt[0])) { s.araj = l->GetGUID(); l->CastSpell(l, SpellBurst, true); }
                    Fog(p, { ArajAt[0].x, ArajAt[0].y - 9.0f, ArajAt[0].z, 0.0f }, 90);
                    break;
                case 29: Say(p, a, EMOTE_ONESHOT_LAUGH, "You killed a body. I have a town full of them.", true); break;
                case 31: if (a) a->SetUInt32Value(UNIT_NPC_EMOTESTATE, EMOTE_STATE_SPELL_CHANNEL_OMNI); break;
                case 46: Say(p, q, EMOTE_ONESHOT_SHOUT, "They're not staying down!", true); break;
                case 56: Say(p, d, EMOTE_ONESHOT_SHOUT, "Hold! The second column will be here!", true); break;
                case 66: Say(p, m, EMOTE_ONESHOT_SHOUT, "There is no second column, sir! They're coming up the road, and they're not ours anymore!", true); break;
                case 74: ManFalls(s, m); break;
                case 80: Say(p, d, 0, "Fall..."); break;
                case 84:
                    Say(p, d, EMOTE_ONESHOT_SHOUT, "Fall back! Back to the wall, all of you! Run!", true);
                    p->KilledMonsterCredit(E_CR_HOLD);
                    StartRun(p, s);
                    return;
                default: break;
            }
            if (s.t < 31) break;
            if (s.t % 3 == 1 && AliveOf(p, s.foes) < 12)
                for (uint32 k = 0; k < 2; ++k) AddFoe(p, s, urand(0, 1) ? E_FOE_SKEL : E_FOE_GHOUL, Rise[urand(0, uint32(std::size(Rise)) - 1)], true);
            // The square loses a man every four seconds, and gets him back.
            if (s.t >= 38 && (s.t - 38) % 4 == 0 && s.fallen < std::size(Square) - 1 && s.fallen < s.men.size()) ManFalls(s, Living(p, s.men[s.fallen++]));
            Raise(p, s);
            std::vector<ObjectGuid> ours(s.men); ours.push_back(s.derr); ours.push_back(s.hq); ours.push_back(s.hr); ours.push_back(s.marrow);
            Melee(p, s, ours);
            break;
        }
        case Hour::Run:
        {
            DyingMan(p, s); MoveRunners(p, s); Raise(p, s);
            if (s.t % 5 == 0) for (std::size_t i = 0; i < std::size(Square) && i < s.men.size(); ++i) if (Creature* m = Living(p, s.men[i])) { ManFalls(s, m); break; }
            for (uint32 i = 0; i < 3; ++i)      // out of the side streets, as he comes to each corner
                if (!(s.ambushed & (1u << i)) && Dist2(p, Way[i]) < 30.0f)
                {
                    s.ambushed |= 1u << i;
                    for (uint32 k = 0; k < 4; ++k) AddFoe(p, s, k % 2 ? E_FOE_GHOUL : E_FOE_SKEL, Ambush[i * 4 + k], true);
                    if (i == 1) for (std::size_t j = std::size(Square); j < s.men.size(); ++j) if (Creature* m = Living(p, s.men[j])) if (Dist2(m, Way[1]) < 40.0f) { ManFalls(s, m); break; }
                }
            std::vector<ObjectGuid> ours(s.gate);
            for (std::size_t i = 0; i < std::size(Square) && i < s.men.size(); ++i) ours.push_back(s.men[i]);
            Melee(p, s, ours);
            // The gate. He does not look round to see who is watching.
            if (!s.passed && !s.gate.empty() && Dist2(p, Gate[0]) < 26.0f)
            {
                s.passed = true;
                Say(p, Living(p, s.gate[0]), EMOTE_ONESHOT_SHOUT, "Through, $n! Don't stop!", true);
                for (uint32 k = 0; k < 4; ++k) AddFoe(p, s, k % 2 ? E_FOE_SKEL : E_RISEN, Ambush[8 + k], true);
            }
            if (Dist2(p, Way[3]) < 14.0f)
            {
                p->KilledMonsterCredit(E_CR_OUT);
                s.hour = Hour::Gate; s.t = 0;
                for (ObjectGuid const& g : s.foes) if (Creature* f = Living(p, g)) if (f->GetVictim() == p) { f->CombatStop(true); f->GetThreatMgr().ClearAllThreat(); RunTo(f, Gate[0]); }
                for (uint32 k = 0; k < 5; ++k) AddFoe(p, s, k % 2 ? E_FOE_GHOUL : E_RISEN, Ambush[7 + k], false);
            }
            break;
        }
        case Hour::Gate:
        {
            MoveRunners(p, s); Raise(p, s);
            if (s.t == 3 || s.t == 6 || s.t == 9 || s.t == 12) { std::size_t const i = s.t / 3; if (i < s.gate.size()) Fall(Living(p, s.gate[i])); }
            if (s.t == 15) { Fog(p, Gate[0], 45); Fog(p, { Gate[0].x + 3.0f, Gate[0].y + 2.5f, Gate[0].z, 0.0f }, 45); p->CastSpell(p, SpellRumble, true); }
            if (s.t == 18 && !s.gate.empty()) Drop(p, s.gate[0]);
            if (s.t < 18)
            {
                for (ObjectGuid const& g : s.gate) if (Creature* m = Living(p, g)) if (!m->GetVictim()) if (Creature* f = Nearest(p, m, s.foes, 25.0f)) Engage(m, f);
                for (ObjectGuid const& g : s.foes) if (Creature* f = Living(p, g)) if (!f->GetVictim()) if (Creature* m = Nearest(p, f, s.gate, 40.0f)) Engage(f, m);
            }
            else if (s.t == 20) for (ObjectGuid const& g : s.foes) if (Creature* f = Living(p, g)) { f->SetImmuneToAll(true); RunTo(f, Way[1], false); }
            if (s.t >= 34) { s.hour = Hour::Over; Drop(p, s.foes); }
            break;
        }
        case Hour::Over:
            if (Dist2(p, Gate[0]) > 150.0f || s.t > 180) EndHour(p, s);
            break;
        default: break;
    }
}

// ------------------------------------------------------------------------------------------------ the ring on Sorrow Hill (101066)
struct BallData { enum { Down = 1, Burns = 2 }; };
Talk const RingEnd[] = {     // who: 0 Ballador, 1 Elenora, 2 Malrec, 3 Aldric
    { 2, 0, 0, "That was well struck, brother." },
    { 5, 1, EMOTE_ONESHOT_EXCLAMATION, "Now. All of you, now!" },
    { 12, 1, 0, "Why won't you finish it? Finish it!" },
    { 16, 0, 0, "Come with me, Malrec. It's only a step." },
    { 20, 2, EMOTE_ONESHOT_NO, "No." },
    { 23, 0, 0, "No... Then somebody ought to write us down." },
    { 33, 3, EMOTE_ONESHOT_TALK, "Elenora!" },
    { 36, 2, EMOTE_ONESHOT_NO, "Let her go, Aldric." },
};
void DropRing(Player* p, State& s)
{
    Drop(p, s.ring); for (ObjectGuid* g : { &s.ball, &s.elenora, &s.malrec, &s.aldric }) Drop(p, *g);
    s.ringStep = s.ringTime = s.burned = 0;
}
void Burn(Creature* c) { if (!c || !c->IsAlive()) return; c->CastSpell(c, SpellBurst, true); c->CastSpell(c, SpellHolyLight, true); c->m_Events.AddEventAtOffset([c] { Fall(c); }, 1200ms); }
void UpdateRing(Player* p, State& s)
{
    float const d = Dist2(p, RingMid[0]);
    bool const open = Open(p, QBallador);
    if (!p->IsAlive() || (!open && s.ringStep < 3) || d > 170.0f) { if (s.ringStep || s.ball) DropRing(p, s); return; }
    if (!s.ringStep)
    {
        if (d > 125.0f) return;
        s.ringStep = 1; s.ringTime = 0;
        if (Creature* b = Summon(p, E_BALL_B, BallAt[0])) { b->SetImmuneToPC(true); b->SetReactState(REACT_PASSIVE); s.ball = b->GetGUID(); }
        for (std::size_t i = 0; i < std::size(Ring); ++i) if (Creature* c = Figure(p, i % 2 ? E_RING_F : E_RING_M, Ring[i])) { c->SetStandState(UNIT_STAND_STATE_KNEEL); s.ring.push_back(c->GetGUID()); }
        if (Creature* e = Figure(p, E_ELENORA_R, RingMid[0])) s.elenora = e->GetGUID();
        return;
    }
    Creature* b = Get(p, s.ball); Creature* m = Living(p, s.malrec); Creature* a = Living(p, s.aldric); Creature* e = Living(p, s.elenora);
    if (d < 70.0f && s.ringStep < 3)
    {
        float const o = p->GetOrientation();
        Pos const at{ p->GetPositionX() - 4.0f * std::cos(o), p->GetPositionY() - 4.0f * std::sin(o), p->GetPositionZ(), o };
        if (!m) if (Creature* c = Fighter(p, E_MALREC_F, at)) { s.malrec = c->GetGUID(); m = c; }
        if (!a) if (Creature* c = Fighter(p, E_ALDRIC_F, { at.x + 1.5f, at.y + 1.5f, at.z, o })) { s.aldric = c->GetGUID(); a = c; }
    }
    if (s.ringStep == 1)
    {
        Assist(p, m, float(M_PI) * 0.75f); Assist(p, a, float(M_PI) * 1.25f);
        if (d > 24.0f) return;
        ++s.ringTime;
        if (s.ringTime == 1) Say(p, b, EMOTE_ONESHOT_TALK, "You came, brother. I hoped that you would.");
        if (s.ringTime == 5) Say(p, m, EMOTE_ONESHOT_TALK, "I came to stop you.");
        if (s.ringTime == 9) Say(p, b, EMOTE_ONESHOT_YES, "I know. It's all right.");
        if (s.ringTime >= 12 && b)
        {
            s.ringStep = 2; s.ringTime = 0;
            b->SetImmuneToPC(false); b->SetReactState(REACT_AGGRESSIVE);
            if (b->AI()) b->AI()->AttackStart(p);
        }
        return;
    }
    if (s.ringStep == 2)
    {
        if (!b || !b->IsAlive()) { DropRing(p, s); return; }
        uint32 const burns = b->AI()->GetData(BallData::Burns);
        while (s.burned < burns && s.burned < 2)
        {
            if (Creature* c = Living(p, s.ring[s.burned])) { Say(p, c, 0, "Let the Light take back what was stolen!"); Burn(c); }
            ++s.burned;
        }
        if (b->AI()->GetData(BallData::Down)) { s.ringStep = 3; s.ringTime = 0; for (Creature* c : { m, a }) if (c) { c->CombatStop(true); c->GetMotionMaster()->MoveIdle(); c->SetFacingToObject(b); } return; }
        if (!b->IsInCombat() && !b->IsInEvadeMode() && b->AI()) b->AI()->AttackStart(p);
        Assist(p, m, float(M_PI) * 0.75f); Assist(p, a, float(M_PI) * 1.25f);
        return;
    }
    // He is down. What they came here for happens anyway, to everybody but her.
    ++s.ringTime;
    if (s.ringTime > 30 && e && e->IsVisible() && (Dist2(e, EastWay[0]) < 1.6f || s.ringTime > 60)) e->SetVisible(false);
    for (Talk const& l : RingEnd) if (l.at == s.ringTime) Say(p, l.who == 0 ? b : l.who == 1 ? e : l.who == 2 ? m : a, l.emote, l.text, l.who == 1);
    switch (s.ringTime)
    {
        case 3: if (m && b) RunTo(m, { b->GetPositionX() + 1.6f, b->GetPositionY() + 0.8f, b->GetPositionZ(), m->GetAngle(b) }, false); break;
        case 7: case 8: case 9: case 10: { std::size_t const i = s.ringTime - 5; if (i < s.ring.size()) Burn(Living(p, s.ring[i])); if (s.ringTime == 9 && e) { e->CastSpell(e, SpellBurst, true); e->SetStandState(UNIT_STAND_STATE_KNEEL); } break; }
        case 26: if (b) Fall(b); break;
        case 27: if (open) p->KilledMonsterCredit(E_BALL_B); break;
        case 30: if (e) { e->SetStandState(UNIT_STAND_STATE_STAND); RunTo(e, EastWay[0], false); } break;
        case 75: DropRing(p, s); break;
        default: break;
    }
}

// ------------------------------------------------------------------------------------------------ the dead stay dead
// The field engine sets its people up anew when the player comes back to a place. Whoever has died there lies there.
void UpdateDead(Player* p, State& /*s*/)
{
    auto lay = [p](std::initializer_list<uint32> entries, float range)
    {
        for (Creature* c : Around(p, entries, range)) if (TempSummon* t = c->ToTempSummon()) if (t->GetSummonerGUID() == p->GetGUID()) { Fall(c); c->SetCorpseDelay(3600); }
    };
    if (Held(p, QSix) || Done(p, QSix)) if (!Open(p, QSix) && Dist2(p, { 1747.0f, -715.7f, 0.0f, 0.0f }) < 130.0f) lay({ E_PENITENT_M, E_PENITENT_F }, 130.0f);
}

// ------------------------------------------------------------------------------------------------ supper at the mill (99144)
constexpr uint32 Pots[] = { G_FOOD1, G_FOOD2, G_FOOD3, G_FOOD4 };
void UpdateSupper(Player* p, State& s)
{
    QuestStatus const st = p->GetQuestStatus(QSupper);
    if (st == QUEST_STATUS_INCOMPLETE)
    {
        uint32 n = 0; for (uint32 g : Pots) n += Count(p, QSupper, -int32(g));
        if (s.pouring && n > s.pots) p->UpdateForQuestWorldObjects();                                  // that one stops sparkling
        s.pots = n; s.pouring = true;
        return;
    }
    if (st != QUEST_STATUS_COMPLETE || Dist2(p, Food[0]) > 130.0f) { Drop(p, s.diners); s.supper = 0; if (st != QUEST_STATUS_COMPLETE) s.pouring = s.eaten = false; return; }
    if (s.diners.empty())
    {
        bool const comes = s.pouring && !s.eaten;
        if (s.pouring) p->UpdateForQuestWorldObjects();
        s.pouring = false; s.eaten = true; s.supper = comes ? 0 : 1000;
        for (std::size_t i = 0; i < std::size(Seats); ++i)
            if (Creature* c = Figure(p, E_WORKER, comes ? MillWay[i] : Seats[i]))
            {
                s.diners.push_back(c->GetGUID());
                if (comes) RunTo(c, Seats[i], false); else { Fall(c); c->SetCorpseDelay(3600); }
            }
        return;
    }
    if (s.supper >= 1000) return;
    ++s.supper;
    auto at = [&](std::size_t i) { return i < s.diners.size() ? Living(p, s.diners[i]) : nullptr; };
    if (s.supper == 3) Say(p, at(0), EMOTE_ONESHOT_TALK, "Finally. I could eat the bench.");
    for (std::size_t i = 0; i < s.diners.size(); ++i)
        if (Creature* c = at(i)) if (s.supper > 2 && !c->isMoving() && Dist2(c, Seats[i]) < 2.5f)
        {
            if (c->getStandState() == UNIT_STAND_STATE_STAND) { c->SetFacingTo(Seats[i].o); if (i % 2 == 0) c->SetStandState(UNIT_STAND_STATE_SIT); }
            if ((s.supper + i) % 3 == 0) c->HandleEmoteCommand(EMOTE_ONESHOT_EAT);
        }
    if (s.supper == 20) Say(p, at(1), EMOTE_ONESHOT_TALK, "Pass the salt, will you?");
    if (s.supper == 24) Say(p, at(2), EMOTE_ONESHOT_QUESTION, "Does this taste odd to you?");
    if (s.supper == 28) Say(p, at(3), 0, "I... I need to sit down.");
    if (s.supper >= 31 && s.supper < 39 && s.supper % 2) { std::size_t const i = (s.supper - 31) / 2 == 0 ? 3 : (s.supper - 31) / 2 - 1; if (Creature* c = at(i)) { Fall(c); c->SetCorpseDelay(3600); } }
}

// ------------------------------------------------------------------------------------------------ the player
class ashes_wpl_player final : public PlayerScript
{
public:
    ashes_wpl_player() : PlayerScript("ashes_wpl_player", { PLAYERHOOK_ON_UPDATE, PLAYERHOOK_ON_BEFORE_LOGOUT, PLAYERHOOK_ON_BEFORE_TELEPORT }) { }
    static void Clear(Player* p)
    {
        State& s = *Of(p);
        Drop(p, s.line); Drop(p, s.squad); Drop(p, s.relief); Drop(p, s.quinn); Drop(p, s.rane);
        s.charge = s.called = s.relieved = s.joined = s.parted = false; s.meet = 0;
        if (s.hour != Hour::Off) EndHour(p, s);
        DropRing(p, s); s.examined.clear(); Drop(p, s.diners); s.supper = 0;
    }
    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        if (!p->IsInWorld()) return;
        State& s = *Of(p);
        if ((s.tick += diff) < TickMs) return;
        s.tick = 0;
        if (p->GetMapId() != 0 || p->GetPositionX() < 700.0f || p->GetPositionY() > -600.0f) { if (s.hour != Hour::Off || !s.line.empty() || !s.squad.empty() || s.quinn || s.ringStep) Clear(p); return; }
        UpdateHour(p, s); UpdateRing(p, s);
        if (!p->IsAlive()) return;
        UpdateStreet(p, s); UpdateSquad(p, s); UpdateMeeting(p, s); UpdateDead(p, s); UpdateSupper(p, s);
    }
    void OnPlayerBeforeLogout(Player* p) override { Clear(p); }
    bool OnPlayerBeforeTeleport(Player* p, uint32 map, float x, float y, float /*z*/, float /*o*/, uint32 /*options*/, Unit* /*target*/) override
    {
        if (p->IsInWorld() && (map != p->GetMapId() || std::hypot(p->GetPositionX() - x, p->GetPositionY() - y) > 200.0f)) Clear(p);
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ those who fight against us
class ashes_wpl_foe final : public CreatureScript
{
public:
    ashes_wpl_foe() : CreatureScript("ashes_wpl_foe") { }
    struct AI : public Ashes::Helper::Brawler
    {
        AI(Creature* c) : Brawler(c) { }
        void UpdateAI(uint32 diff) override
        {
            if (me->IsInCombat() || me->GetVictim()) Ashes::Helper::Home(me);
            Choose();
            if (Keep()) Strike(diff);
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};
char const* const Litany[] = { "Let the Light take back what was stolen!", "We were never meant to wake!", "Burn, and be clean!", "It ends, brother. It ends for both of us!" };
// The Champions of Light. When they are nearly done, some of them finish it themselves.
class ashes_wpl_champion final : public CreatureScript
{
public:
    ashes_wpl_champion() : CreatureScript("ashes_wpl_champion") { }
    struct AI : public ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { }
        uint32 smite = 6000, look = urand(500, 3000); bool burning = false, asked = false;
        uint32 eyes = 0; bool seen = false;
        // 5.0.2: only a player who has the quest can see them. For anybody else the ghouls must not be fighting the air.
        bool Seen() const
        {
            for (auto const& ref : me->GetMap()->GetPlayers()) if (Player const* p = ref.GetSource()) if (p->IsInWorld() && p->InSamePhase(me) && p->GetDistance2d(me) < 140.0f) return true;
            return false;
        }
        bool CanAIAttack(Unit const* who) const override { return who->HasUnitFlag(UNIT_FLAG_PLAYER_CONTROLLED) || seen; }
        void Reset() override { smite = urand(4000, 9000); burning = asked = false; }
        // the hill does not run empty: what they kill, and they themselves when the dead get them, are soon back
        void JustDied(Unit* by) override { if (!by || !by->IsControlledByPlayer()) me->SetRespawnTime(75); }
        void KilledUnit(Unit* v) override { if (Creature* c = v ? v->ToCreature() : nullptr) if (!c->IsSummon()) c->SetRespawnTime(75); }
        void JustEngagedWith(Unit*) override { if (urand(0, 2) == 0) me->Say(Litany[urand(0, 3)], LANG_UNIVERSAL); }
        void UpdateAI(uint32 diff) override
        {
            if (burning) return;
            if (eyes > diff) eyes -= diff; else { eyes = 1500; seen = Seen(); }
            if (!UpdateVictim())
            {
                // 4.1.1: they make no difference between the dead of the Lich King and those of the Dark Lady
                if (look > diff) { look -= diff; return; }
                look = 2500;
                if (seen && me->IsAlive() && !me->IsInEvadeMode() && !me->IsInCombat()) Ashes::Helper::Engage(me, Ashes::Helper::NearestFoe(me, 30.0f));
                return;
            }
            if (!asked && me->GetHealthPct() < 22.0f)
            {
                asked = true;
                if (Player* p = urand(0, 2) == 0 ? me->GetLootRecipient() : nullptr)
                {
                    burning = true;
                    me->AttackStop(); me->GetMotionMaster()->MoveIdle(); me->SetStandState(UNIT_STAND_STATE_KNEEL);
                    me->Say("Thank you.", LANG_UNIVERSAL);
                    me->CastSpell(me, SpellBurst, true);
                    ObjectGuid const g = p->GetGUID(); Creature* c = me;
                    me->m_Events.AddEventAtOffset([c, g] { if (!c->IsAlive()) return; Unit* k = ObjectAccessor::GetPlayer(*c, g); Unit::Kill(k ? k : c, c); }, 1500ms);
                    return;
                }
            }
            if (smite <= diff) { smite = urand(9000, 15000); DoCastVictim(SpellSmite); return; }
            smite -= diff;
            DoMeleeAttackIfReady();
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};
// The six at the Bulwark (101058): the Light heals them, and that is what ends them.
class ashes_wpl_penitent final : public CreatureScript
{
public:
    ashes_wpl_penitent() : CreatureScript("ashes_wpl_penitent") { }
    struct AI : public ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { me->SetReactState(REACT_PASSIVE); }
        bool ended = false;
        void AttackStart(Unit*) override { }
        void End(Player* p)
        {
            TempSummon* t = me->ToTempSummon();
            if (ended || !p || !me->IsAlive() || !Open(p, QSix) || (t && t->GetSummonerGUID() != p->GetGUID())) return;
            ended = true;
            static char const* const Thanks[] = { "Thank you, brother.", "Thank you.", "At last... thank you.", "Light keep you for this." };
            me->Say(Thanks[urand(0, 3)], LANG_UNIVERSAL);
            me->CastSpell(me, SpellBurst, true);
            p->KilledMonsterCredit(E_PENITENT_M);
            Creature* c = me;
            me->m_Events.AddEventAtOffset([c] { Fall(c); c->SetCorpseDelay(3600); }, 1600ms);
        }
        void HealReceived(Unit* by, uint32& amount) override { if (amount) End(by ? by->ToPlayer() : nullptr); }
        void SpellHit(Unit* by, SpellInfo const* spell) override
        {
            // Holy Light and Flash of Light, whatever they still find to heal
            if (by && spell && spell->SpellFamilyName == SPELLFAMILY_PALADIN && (spell->GetSchoolMask() & SPELL_SCHOOL_MASK_HOLY) && spell->IsPositive() && spell->HasEffect(SPELL_EFFECT_HEAL)) End(by->ToPlayer());
        }
        void DamageTaken(Unit*, uint32& damage, DamageEffectType, SpellSchoolMask) override { damage = 0; }
        void EnterEvadeMode(EvadeReason) override { me->CombatStop(true); me->SetStandState(UNIT_STAND_STATE_KNEEL); }
        void UpdateAI(uint32) override { }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};
class ashes_wpl_ballador final : public CreatureScript
{
public:
    ashes_wpl_ballador() : CreatureScript("ashes_wpl_ballador") { }
    struct AI : public ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { }
        uint32 smite = 7000, ground = 11000, hammer = 19000, burns = 0; bool down = false;
        uint32 GetData(uint32 what) const override { return what == BallData::Down ? uint32(down) : what == BallData::Burns ? burns : 0; }
        void DamageTaken(Unit*, uint32& damage, DamageEffectType, SpellSchoolMask) override
        {
            if (down) { damage = 0; return; }
            if (damage < me->GetHealth()) return;
            damage = me->GetHealth() - 1; down = true;
            Creature* c = me;
            me->m_Events.AddEventAtOffset([c] { c->InterruptNonMeleeSpells(true); c->CombatStop(true); c->SetReactState(REACT_PASSIVE); c->SetImmuneToAll(true); c->GetMotionMaster()->MoveIdle(); c->SetStandState(UNIT_STAND_STATE_KNEEL); }, 1ms);
        }
        void EnterEvadeMode(EvadeReason why) override { if (!down) ScriptedAI::EnterEvadeMode(why); }
        void UpdateAI(uint32 diff) override
        {
            if (down || !UpdateVictim()) return;
            if (burns < 2 && me->GetHealthPct() < (burns ? 35.0f : 70.0f)) { ++burns; me->ModifyHealth(int32(me->CountPctFromMaxHealth(8))); me->CastSpell(me, SpellBurst, true); }
            if (me->HasUnitState(UNIT_STATE_CASTING)) return;
            if (ground <= diff) { ground = 16000; me->CastSpell(me, SpellConsecration, true); } else ground -= diff;
            if (hammer <= diff) { hammer = 24000; DoCastVictim(SpellHammer, true); } else hammer -= diff;
            if (smite <= diff) { smite = 9000; DoCastVictim(SpellSmite); return; }
            smite -= diff;
            DoMeleeAttackIfReady();
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};

// ------------------------------------------------------------------------------------------------ what can be touched and used
class ashes_wpl_burned final : public CreatureScript
{
public:
    ashes_wpl_burned() : CreatureScript("ashes_wpl_burned") { }
    bool OnGossipHello(Player* p, Creature* c) override
    {
        CloseGossipMenuFor(p);
        State& s = *Of(p);
        if (!Open(p, QBurned)) return true;
        if (!s.examined.insert(c->GetGUID()).second) { p->GetSession()->SendAreaTriggerMessage("You have looked at this one."); return true; }
        p->HandleEmoteCommand(EMOTE_ONESHOT_KNEEL);
        p->KilledMonsterCredit(E_CR_BURNED);
        return true;
    }
};
class ashes_wpl_mixture final : public ItemScript
{
public:
    ashes_wpl_mixture() : ItemScript("ashes_wpl_mixture") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const&) override
    {
        p->SendEquipError(EQUIP_ERR_NONE, item);
        if (!Open(p, QSupper)) return true;
        uint32 best = 4; float bd = 7.0f;
        for (uint32 i = 0; i < std::size(Food); ++i) { float const d = p->GetDistance(Food[i].x, Food[i].y, Food[i].z); if (d < bd && !Count(p, QSupper, -int32(Pots[i]))) { bd = d; best = i; } }
        if (best == 4) { p->GetSession()->SendAreaTriggerMessage("There is no food here."); return true; }
        p->HandleEmoteCommand(EMOTE_ONESHOT_USE_STANDING);
        p->KillCreditGO(Pots[best], ObjectGuid::Empty);
        return true;
    }
};
}  // namespace

void AddSC_ashes_wpl()
{
    new ashes_wpl_player(); new ashes_wpl_foe(); new ashes_wpl_champion(); new ashes_wpl_penitent(); new ashes_wpl_ballador();
    new ashes_wpl_burned(); new ashes_wpl_mixture();
}
