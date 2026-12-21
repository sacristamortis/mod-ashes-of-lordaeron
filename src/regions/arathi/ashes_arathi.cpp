// Ashes of Lordaeron 3.2: the Arathi Highlands. SPOILERS.
// The war for Stromgarde as each player lives it: the army that advances with him through the Syndicate quarter, the
// patrol at Northfold, Melisara's walk to Or'Kalar and the player in the ogre's body, the flares and the green rain, the
// meat wagons, Quinn and Rane at the player's side, and the spoken scenes at the slave pens, the cave, Strahnbrad, the
// Ruins of Lordaeron and among the dead. Places come from the director's GPS sheet (content/r310_world.py).
// Everyone this file brings is a personal summon: only the player whose story it is sees him.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "GameObject.h"
#include "Item.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "TemporarySummon.h"
#include "MotionMaster.h"
#include "CharmInfo.h"
#include "Chat.h"
#include "Config.h"
#include "Map.h"
#include "QuestDef.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <cstring>
#include <array>
#include <cmath>
#include <list>
#include <set>
#include <string>
#include <vector>

namespace
{
struct Pos { float x, y, z, o; };
// speaker: index into the cast, -1 the player. event: 0 none, 1 walk to `at`, 2 vanish, 3 daze, 4 die, 6 run to `at`
// and go, 7 clap, 8 strike the other one of the cast, 5 (3.2) appear in a burst of light.
struct Line { int32 speaker; uint32 delay; uint32 emote; char const* text; uint32 event; Pos at; };
struct Scene { std::vector<uint32> cast; std::vector<Line> lines; };
#include "ashes_arathi_data.h"
using namespace Data;

// Blizzard's own spells, none of which does damage: a burst of light, the camera shaking with a rumble, the red and
// the green firework, and the priest's Silence (refreshed while the player is in the ogre's body).
constexpr uint32 SpellBurst = 46225, SpellRumble = 33271, SpellRedFirework = 6668, SpellGreenFirework = 11541, SpellSilence = 15487;
constexpr uint32 FireBig = 190797, FireMedium = 190795, PlagueFog = 191371;
constexpr uint32 OgreFaction = 45;
constexpr uint32 TickMs = 1000;

bool Open(Player* p, uint32 q) { return p->GetQuestStatus(q) == QUEST_STATUS_INCOMPLETE; }
bool Held(Player* p, uint32 q) { QuestStatus s = p->GetQuestStatus(q); return s == QUEST_STATUS_INCOMPLETE || s == QUEST_STATUS_COMPLETE; }
bool Done(Player* p, uint32 q) { return p->GetQuestRewardStatus(q); }
uint16 Count(Player* p, uint32 q, uint32 credit) { return Held(p, q) ? p->GetReqKillOrCastCurrentCount(q, int32(credit)) : 0; }
float Dist(Player* p, Pos const& a) { return p->GetDistance(a.x, a.y, a.z); }
float Dist2(WorldObject const* w, Pos const& a) { return std::hypot(w->GetPositionX() - a.x, w->GetPositionY() - a.y); }
float Ground(Player* p, float x, float y, float z)
{
    float g = p->GetMap()->GetHeight(p->GetPhaseMask(), x, y, z + 3.0f, true, 8.0f);
    return std::isfinite(g) && std::abs(g - z) < 3.0f ? g : z;
}
Creature* Get(Player* p, ObjectGuid const& g) { return g && p->IsInWorld() ? ObjectAccessor::GetCreature(*p, g) : nullptr; }
void Drop(Player* p, ObjectGuid& g) { if (Creature* c = Get(p, g)) c->DespawnOrUnsummon(); g.Clear(); }
Creature* Summon(Player* p, uint32 entry, Pos const& a, uint32 ttl = 0)
{
    Creature* c = p->SummonCreature(entry, a.x, a.y, Ground(p, a.x, a.y, a.z), a.o, ttl ? TEMPSUMMON_TIMED_DESPAWN : TEMPSUMMON_MANUAL_DESPAWN, ttl, nullptr, true);
    if (c) c->SetImmuneToNPC(true);
    return c;
}
// 3.2: one who fights: a soldier, a companion, an ogre who follows his chief. Players cannot touch him; other creatures can.
Creature* Fighter(Player* p, uint32 entry, Pos const& a)
{
    Creature* c = p->SummonCreature(entry, a.x, a.y, Ground(p, a.x, a.y, a.z), a.o, TEMPSUMMON_MANUAL_DESPAWN, 0, nullptr, true);
    if (c) { c->SetImmuneToNPC(false); c->SetImmuneToPC(true); c->SetReactState(REACT_DEFENSIVE); }
    return c;
}
// Sends a fighter at a foe; the foe answers if nobody else has his attention.
void Engage(Creature* c, Creature* foe)
{
    if (!c || !foe || !foe->IsAlive() || c->GetVictim() == foe) return;
    c->SetImmuneToNPC(false);
    if (foe->IsImmuneToNPC()) foe->SetImmuneToNPC(false);
    if (c->AI()) c->AI()->AttackStart(foe);
    if (!foe->IsInCombat()) foe->EngageWithTarget(c);
}
void Speak(Player* p, Creature* c, std::string t)
{
    for (std::size_t n = t.find("$n"); n != std::string::npos; n = t.find("$n", n + p->GetName().size())) t.replace(n, 2, p->GetName());
    if (p->GetDistance(c) < 25.0f) { c->Say(t, LANG_UNIVERSAL); return; }
    WorldPacket data; ChatHandler::BuildChatPacket(data, CHAT_MSG_MONSTER_SAY, LANG_UNIVERSAL, c, p, t); p->SendDirectMessage(&data);
}
// A voice the player hears inside his own head (Melisara, while he is in the ogre's body).
void Whisper(Player* p, char const* from, std::string const& t)
{
    WorldPacket data;
    ChatHandler::BuildChatPacket(data, CHAT_MSG_MONSTER_WHISPER, LANG_UNIVERSAL, p->GetGUID(), p->GetGUID(), t, 0, from, p->GetName());
    p->SendDirectMessage(&data);
}
void RunTo(Creature* c, Pos const& a, bool run)
{
    c->SetWalk(!run);
    c->GetMotionMaster()->MovePoint(0, a.x, a.y, a.z, FORCED_MOVEMENT_NONE, 0.0f, a.o, true, true);
}
Pos Beside(Pos const& at, float o, float left, float back)
{
    return { at.x + left * std::cos(o + float(M_PI) / 2) - back * std::cos(o), at.y + left * std::sin(o + float(M_PI) / 2) - back * std::sin(o), at.z, o };
}
bool IsSyndicate(uint32 e) { return std::find(std::begin(SyndicateEntries), std::end(SyndicateEntries), e) != std::end(SyndicateEntries); }

// ------------------------------------------------------------------------------------------------ the player's state
enum class SceneId : uint8 { None, Orkalar, Plague, Erland, Hideout, Ruins, Elenora, Strahnbrad };
struct State : DataMap::Base
{
    uint32 tick = 0;
    std::vector<ObjectGuid> men; uint32 menQuest = 0;   // 3.4: the soldiers at their posts in the city
    std::vector<ObjectGuid> posts;
    // Melisara's walk and the ogre's body
    ObjectGuid meli, ogre; uint32 escortStep = 0; bool escorting = false;
    bool possessed = false, real = false, horn = false; uint32 hornWait = 0, wake = 0, brumn = 0; std::set<ObjectGuid> rallied;
    std::vector<ObjectGuid> runners;
    // the marks and the censers
    uint32 censers = 0, flares = 0, plague = 0;
    ObjectGuid okLeft; bool plagueShown = false;
    // the wagons
    std::vector<ObjectGuid> wagons, ambushers; std::vector<Pos> legs; uint32 leg = 0, pause = 0; bool ambushed = false;
    std::vector<uint32> ambushAt;   // 3.4: the legs where the road is ambushed this time, chosen at random
    // a companion at the player's side
    ObjectGuid companion; uint32 companionQuest = 0;
    // Strahnbrad
    ObjectGuid nan; bool strahnbradBegun = false, strahnbradDone = false;
    // the scene that is running
    SceneId scene = SceneId::None; Scene const* def = nullptr; std::vector<ObjectGuid> cast; std::vector<ObjectGuid> own; uint32 next = 0, remaining = 0;
    bool erlandSaid = false;
    ObjectGuid lastSpeaker;
    // 3.2: the ogres who follow their chief, the fires
    std::vector<ObjectGuid> followers; bool followersCalled = false;
    std::vector<bool> slow;
    uint32 fireReady = 0; std::array<ObjectGuid, 4> fires;
};
State* Of(Player* p) { return p->CustomData.GetDefault<State>("ashes_arathi"); }

// ------------------------------------------------------------------------------------------------ scenes
Creature* Find(Player* p, uint32 entry, float range = 60.0f) { return p->FindNearestCreature(entry, range, true); }
void StartScene(Player* /*p*/, State& s, SceneId id, Scene const& d, std::vector<Creature*> const& cast)
{
    s.scene = id; s.def = &d; s.next = 0; s.remaining = 600; s.cast.clear(); s.lastSpeaker.Clear();
    for (Creature* c : cast) s.cast.push_back(c ? c->GetGUID() : ObjectGuid::Empty);
}
void EndScene(Player* p, State& s);
void SceneEvent(Player* p, State& s, Line const& l, Creature* c)
{
    switch (l.event)
    {
        case 5: c->SetVisible(true); c->CastSpell(c, SpellBurst, true); break;
        case 1: c->SetStandState(UNIT_STAND_STATE_STAND); c->SetWalk(true); c->GetMotionMaster()->MovePoint(0, l.at.x, l.at.y, l.at.z, FORCED_MOVEMENT_NONE, 0.0f, l.at.o, true, true); break;
        case 2:
            c->CastSpell(c, SpellBurst, true);
            c->m_Events.AddEventAtOffset([c] { c->SetVisible(false); }, 700ms);
            break;
        case 3: c->SetStandState(UNIT_STAND_STATE_KNEEL); break;
        case 4:
            if (c->IsAlive()) { c->SetCorpseDelay(3600); c->SetHealth(0); c->setDeathState(DeathState::JustDied); }
            break;
        case 6:
            RunTo(c, l.at, true);
            c->m_Events.AddEventAtOffset([c] { c->SetVisible(false); }, 7s);
            break;
        case 7: c->HandleEmoteCommand(EMOTE_ONESHOT_APPLAUD); break;
        case 8:
            if (s.cast.size() > 1)
                if (Creature* t = Get(p, s.cast[s.cast[0] == c->GetGUID() ? 1 : 0]))
                {
                    float const o = t->GetAngle(c);
                    c->SetWalk(false);
                    c->GetMotionMaster()->MovePoint(0, t->GetPositionX() + 1.6f * std::cos(o), t->GetPositionY() + 1.6f * std::sin(o), t->GetPositionZ(), FORCED_MOVEMENT_NONE, 0.0f, 0.0f, true, true);
                    c->m_Events.AddEventAtOffset([c, t] { c->SetFacingToObject(t); c->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK1H); }, 1100ms);
                }
            break;
        default: break;
    }
}
void UpdateScene(Player* p, State& s, uint32 diff)
{
    if (s.scene == SceneId::None || !s.def) return;
    if (!p->IsAlive()) { EndScene(p, s); s.scene = SceneId::None; return; }
    if (s.remaining > diff) { s.remaining -= diff; return; }
    if (s.next >= s.def->lines.size()) { EndScene(p, s); return; }
    Line const& l = s.def->lines[s.next++];
    s.remaining = l.delay;
    if (l.speaker < 0) { if (l.emote) p->HandleEmoteCommand(l.emote); return; }
    Creature* c = std::size_t(l.speaker) < s.cast.size() ? Get(p, s.cast[l.speaker]) : nullptr;
    if (!c) return;
    if (l.event) { SceneEvent(p, s, l, c); return; }
    for (ObjectGuid const& g : s.cast)   // the others turn to whoever speaks
        if (Creature* o = Get(p, g)) if (o != c && o->IsAlive() && !o->isMoving()) o->SetFacingToObject(c);
    // 3.2: he turns to the player only when he names him; otherwise to whoever spoke before him
    if (!c->isMoving())
    {
        Creature* before = Get(p, s.lastSpeaker);
        if (l.text && std::strstr(l.text, "$n")) c->SetFacingToObject(p);
        else if (before && before != c && before->IsAlive()) c->SetFacingToObject(before);
    }
    s.lastSpeaker = c->GetGUID();
    if (l.text && *l.text) Speak(p, c, l.text);
    if (l.emote) c->HandleEmoteCommand(l.emote);
}

// ------------------------------------------------------------------------------------------------ the soldiers in the city
// 3.4 (director): no waves and no marching. While the Lower Quarter (98152) is held, a few soldiers stand among its
// Syndicate and fight them; while the Upper Quarter (98154) is held, the same up there; while the Barracks (98155) is
// held, they wait at the point where the lower street ends and the upper begins, and do not go in. When the quest
// moves on they are gone at once. They fight for real, but the killing is left to the player.
struct PostDef { uint32 quest; Pos const* at; uint32 count; bool waits; };
PostDef const Posts[] = {
    { QLower, LowerPosts, uint32(std::size(LowerPosts)), false },
    { QUpper, UpperPosts, uint32(std::size(UpperPosts)), false },
    { QBarracks, BarracksWait, uint32(std::size(BarracksWait)), true },
};
std::list<Creature*> Foes(Player* p, float range)
{
    std::list<Creature*> all;
    for (uint32 e : SyndicateEntries) { std::list<Creature*> l; p->GetCreatureListWithEntryInGrid(l, e, range); for (Creature* c : l) if (c->IsAlive() && c->IsVisible()) all.push_back(c); }
    return all;
}
// A soldier at his post: he takes on the nearest enemy close to it, and goes back to it between fights.
void Fight(Creature* man, std::list<Creature*> const& foes, Pos const& station)
{
    if (!man->IsAlive()) return;
    if (man->IsInCombat() && man->GetVictim())
    {
        if (man->GetDistance2d(station.x, station.y) > 30.0f) { man->CombatStop(true); RunTo(man, station, true); }   // not chased off his post
        return;
    }
    Creature* best = nullptr; float bd = 18.0f;
    for (Creature* f : foes) { float d = man->GetDistance(f); if (d < bd && Dist2(f, station) < 22.0f) { bd = d; best = f; } }
    if (best) { Engage(man, best); return; }
    if (man->GetDistance2d(station.x, station.y) > 2.5f) { if (!man->isMoving()) RunTo(man, station, true); return; }
    if (!man->isMoving() && std::abs(man->GetOrientation() - station.o) > 0.2f) man->SetFacingTo(station.o);
}
void Disband(Player* p, State& s) { for (auto& g : s.men) Drop(p, g); s.men.clear(); s.menQuest = 0; }
bool Near(Player* p, std::vector<ObjectGuid> const& men, float r) { for (auto& g : men) if (Creature* m = Get(p, g)) if (p->GetDistance(m) < r) return true; return false; }
void UpdateSoldiers(Player* p, State& s)
{
    PostDef const* a = nullptr;
    for (PostDef const& d : Posts) if (Held(p, d.quest)) { a = &d; break; }
    uint32 const want = a ? a->quest : 0;
    if (s.menQuest != want) Disband(p, s);                       // the stage moved on: at once
    if (!a) return;
    s.menQuest = want;
    bool const near = Dist(p, a->at[0]) < 170.0f;
    if (!near) { if (!s.men.empty() && Dist(p, a->at[0]) > 230.0f) Disband(p, s); s.menQuest = want; return; }
    if (s.men.empty())
        for (uint32 k = 0; k < a->count; ++k)
            if (Creature* m = Fighter(p, Soldier, a->at[k]))
            {
                if (a->waits) m->SetUInt32Value(UNIT_NPC_EMOTESTATE, 333);   // ready, waiting for the barracks
                s.men.push_back(m->GetGUID());
            }
    if (a->waits) return;
    std::list<Creature*> const foes = Foes(p, 90.0f);
    for (uint32 k = 0; k < s.men.size() && k < a->count; ++k) if (Creature* m = Get(p, s.men[k])) Fight(m, foes, a->at[k]);
}

// ------------------------------------------------------------------------------------------------ Northfold (98137)
void UpdatePosts(Player* p, State& s)
{
    bool const want = Open(p, QNorthfold) && std::hypot(p->GetPositionX() - NorthfoldPosts[0].x, p->GetPositionY() - NorthfoldPosts[0].y) < 160.0f;
    if (!want)
    {
        if (!Near(p, s.posts, 60.0f)) { for (auto& g : s.posts) Drop(p, g); s.posts.clear(); }   // the patrol stays where it stood until the player has gone
        return;
    }
    if (s.posts.empty())
        for (Pos const& at : NorthfoldPosts) if (Creature* m = Fighter(p, Soldier, at)) { m->SetUInt32Value(UNIT_NPC_EMOTESTATE, 333); s.posts.push_back(m->GetGUID()); }
    std::list<Creature*> const foes = Foes(p, 90.0f);
    for (std::size_t i = 0; i < s.posts.size(); ++i) if (Creature* m = Get(p, s.posts[i])) { if (m->IsInCombat()) m->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0); Fight(m, foes, NorthfoldPosts[i]); }
}

// ------------------------------------------------------------------------------------------------ the fires of the marks (98151)
// 3.2: where the catapults landed it keeps burning: in the lower quarter until it is handed in, before the barracks
// until they have fallen.
void UpdateFires(Player* p, State& s)
{
    bool const all = p->GetQuestStatus(QFlares) == QUEST_STATUS_COMPLETE || Done(p, QFlares);
    for (uint32 i = 0; i < 4; ++i)
    {
        bool const lit = all || (s.fireReady & (1u << i));
        bool const burns = lit && (i == 0 ? !Done(p, QBarracks) : !Done(p, QLower)) && Dist(p, Flares[i]) < 150.0f;
        GameObject* go = s.fires[i] ? ObjectAccessor::GetGameObject(*p, s.fires[i]) : nullptr;
        if (!burns) { if (go) { go->SetRespawnTime(0); go->Delete(); } s.fires[i].Clear(); continue; }
        if (go) continue;
        if (GameObject* f = p->SummonGameObject(i == 0 ? FireBig : FireMedium, Flares[i].x, Flares[i].y, Flares[i].z, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 3600)) s.fires[i] = f->GetGUID();
    }
}
void DropFires(Player* p, State& s) { for (auto& g : s.fires) { if (GameObject* go = g ? ObjectAccessor::GetGameObject(*p, g) : nullptr) { go->SetRespawnTime(0); go->Delete(); } g.Clear(); } }

// ------------------------------------------------------------------------------------------------ Melisara and the ogre's body
bool RealPossession() { return sConfigMgr->GetOption<bool>("Ashes.Arathi.Possession", false, false); }
void EndPossession(Player* p, State& s, bool wake)
{
    if (!s.possessed) return;
    s.possessed = false;
    for (auto& g : s.followers) Drop(p, g);
    s.followers.clear(); s.followersCalled = false;
    p->DestroyItemCount(ItemHorn, 1, true);                               // the horn belongs to the chief, not to the player
    if (s.real) { if (Creature* o = Get(p, s.ogre)) o->RemoveCharmedBy(p); }
    else { p->RestoreDisplayId(); p->SetFactionForRace(p->getRace(true)); p->RemoveAurasDueToSpell(SpellSilence); }
    Drop(p, s.ogre);
    if (wake)
    {
        p->NearTeleportTo(Wake[0].x, Wake[0].y, Wake[0].z, Wake[0].o);
        s.wake = 2;
    }
}
void BeginPossession(Player* p, State& s)
{
    if (s.possessed) return;
    Creature* ok = Get(p, s.ogre);
    if (!ok) ok = Summon(p, OkScene, OrkalarAt[0]);
    if (!ok) return;
    s.ogre = ok->GetGUID(); s.horn = false; s.rallied.clear(); s.followersCalled = false;
    if (p->IsMounted()) p->Dismount();
    p->SetStandState(UNIT_STAND_STATE_STAND);
    if (!Count(p, QEscort, CrPossess) && Held(p, QEscort)) p->KilledMonsterCredit(CrPossess);
    if (Quest const* q = sObjectMgr->GetQuestTemplate(QEscort)) if (p->GetQuestStatus(QEscort) == QUEST_STATUS_COMPLETE) p->RewardQuest(q, 0, p, false);
    if (Quest const* q = sObjectMgr->GetQuestTemplate(QVoice)) if (p->GetQuestStatus(QVoice) == QUEST_STATUS_NONE && !Done(p, QVoice) && p->CanTakeQuest(q, false)) p->AddQuestAndCheckCompletion(q, p);
    s.real = RealPossession();
    s.possessed = true;
    if (s.real)
    {
        ok->SetImmuneToNPC(false);
        ok->SetCharmedBy(p, CHARM_TYPE_POSSESS);
        ok->SetFaction(OgreFaction);                                       // the ogres still know their chief
    }
    else
    {
        p->NearTeleportTo(OrkalarAt[0].x, OrkalarAt[0].y, OrkalarAt[0].z, OrkalarAt[0].o);
        p->SetDisplayId(ok->GetDisplayId());
        p->SetFaction(OgreFaction);
        p->AddAura(SpellSilence, p);
        ok->SetVisible(false);
    }
    if (!p->HasItemCount(ItemHorn, 1)) p->AddItem(ItemHorn, 1);
    Whisper(p, "Melisara", VoiceStart);
}
// 3.2: the horn, blown in the middle of the town once the lords answer and the hunters are dead. Three crowds come.
void BlowHorn(Player* p, State& s, Unit* body)
{
    s.horn = true;
    body->HandleEmoteCommand(EMOTE_ONESHOT_BATTLE_ROAR);
    p->CastSpell(p, SpellRumble, true);
    for (uint32 i = 0; i < std::size(RunFrom); ++i)
        for (uint32 k = 0; k < 4; ++k)
        {
            float const a = float(k) * 1.57f + 0.3f * float(i);
            Pos const from{ RunFrom[i].x + 3.0f * std::cos(a), RunFrom[i].y + 3.0f * std::sin(a), RunFrom[i].z, RunFrom[i].o };
            if (Creature* r = Summon(p, OgreCalm, from, 26000))
            {
                Pos const to{ RunDest[i].x + 4.0f * std::cos(a * 1.3f), RunDest[i].y + 4.0f * std::sin(a * 1.3f), RunDest[i].z, RunDest[i].o };
                r->m_Events.AddEventAtOffset([r, to] { RunTo(r, to, true); r->HandleEmoteCommand(EMOTE_ONESHOT_BATTLE_ROAR); }, std::chrono::milliseconds(200 + 350 * k + 150 * i));
                s.runners.push_back(r->GetGUID());
            }
        }
    for (auto& g : s.followers) if (Creature* f = Get(p, g)) { f->CombatStop(true); f->GetMotionMaster()->Clear(); RunTo(f, RunDest[1], true); }
    p->KilledMonsterCredit(CrHorn);
    Whisper(p, "Melisara", MelisaraHorn);
    s.hornWait = 3;   // they are running as the dark comes
}
// 3.2: the ogres who join their chief on the road, and fight what he fights
void UpdateFollowers(Player* p, State& s, Unit* body)
{
    if (!s.followersCalled && body->GetDistance2d(Escort[0].x, Escort[0].y) < 15.0f)
    {
        s.followersCalled = true;
        float const o = body->GetOrientation();
        Pos const here{ body->GetPositionX(), body->GetPositionY(), body->GetPositionZ(), o };
        for (uint32 k = 0; k < std::size(FollowerLines); ++k)
            if (Creature* f = Fighter(p, OgreFollower, Beside(here, o, (float(k) - 1.0f) * 3.0f, 9.0f + 2.0f * float(k))))
            {
                f->SetFaction(OgreFaction);
                f->GetMotionMaster()->MoveFollow(body, 2.5f + float(k), float(M_PI) * (0.6f + 0.4f * float(k)));
                char const* line = FollowerLines[k];
                f->m_Events.AddEventAtOffset([p, f, line] { if (p->IsInWorld() && f->IsAlive()) { Speak(p, f, line); f->HandleEmoteCommand(EMOTE_ONESHOT_BATTLE_ROAR); } }, std::chrono::milliseconds(700 + 1500 * k));
                s.followers.push_back(f->GetGUID());
            }
    }
    Unit* v = body->GetVictim();
    Creature* t = v ? v->ToCreature() : nullptr;
    for (auto& g : s.followers)
        if (Creature* f = Get(p, g))
        {
            if (t && t->IsAlive() && f->GetDistance(t) < 35.0f) { Engage(f, t); continue; }
            if (f->IsInCombat() && f->GetDistance(body) > 30.0f) f->CombatStop(true);
            if (!f->IsInCombat() && f->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE)
                f->GetMotionMaster()->MoveFollow(body, 3.0f, float(M_PI) * 0.8f);
            if (p->GetDistance(f) > 60.0f) f->NearTeleportTo(body->GetPositionX(), body->GetPositionY(), body->GetPositionZ(), body->GetOrientation());
        }
}
void UpdatePossession(Player* p, State& s)
{
    if (s.wake && --s.wake == 0)
    {
        p->SetStandState(UNIT_STAND_STATE_SLEEP);
        s.brumn = 4;
    }
    if (s.brumn && --s.brumn == 0)
    {
        p->SetStandState(UNIT_STAND_STATE_STAND);
        if (Creature* b = p->FindNearestCreature(7869, 25.0f, true)) { b->SetFacingToObject(p); Speak(p, b, BrumnLine); b->HandleEmoteCommand(1); }
    }
    for (auto it = s.runners.begin(); it != s.runners.end();) { if (!Get(p, *it)) it = s.runners.erase(it); else ++it; }
    if (!s.possessed)
    {
        if (p->HasItemCount(ItemHorn, 1)) p->DestroyItemCount(ItemHorn, 1, true);
        if (Open(p, QVoice) && Dist(p, OrkalarAt[0]) < 12.0f && p->IsAlive() && !p->IsInCombat()) BeginPossession(p, s);   // back into the body after a break
        return;
    }
    Unit* body = s.real ? static_cast<Unit*>(Get(p, s.ogre)) : static_cast<Unit*>(p);
    if (!body || !p->IsAlive() || !body->IsAlive() || Dist(p, OrkalarAt[0]) > 260.0f || !Held(p, QVoice)) { EndPossession(p, s, false); return; }
    if (!s.real && !p->HasAura(SpellSilence)) p->AddAura(SpellSilence, p);
    // the lords answer their chief
    if (Count(p, QVoice, CrRally) < 6)
    {
        std::list<Creature*> lords; body->GetCreatureListWithEntryInGrid(lords, Lord, 9.0f);
        for (Creature* l : lords)
        {
            if (!l->IsAlive() || s.rallied.count(l->GetGUID()) || Count(p, QVoice, CrRally) >= 6) continue;
            uint32 const n = Count(p, QVoice, CrRally);
            s.rallied.insert(l->GetGUID());
            l->SetFacingToObject(body); l->HandleEmoteCommand(EMOTE_ONESHOT_BATTLE_ROAR); Speak(p, l, LordLines[n % std::size(LordLines)]);
            p->KilledMonsterCredit(CrRally);
        }
    }
    UpdateFollowers(p, s, body);
    if (s.horn && s.hornWait && --s.hornWait == 0) EndPossession(p, s, true);
}
void UpdateEscort(Player* p, State& s)
{
    if (!Open(p, QEscort) || Count(p, QEscort, CrEscort))
    {
        if (s.meli && s.scene != SceneId::Orkalar && Dist(p, Escort[0]) > 80.0f) Drop(p, s.meli);
        return;
    }
    Creature* m = Get(p, s.meli);
    if (!m)
    {
        if (Dist(p, Escort[0]) > 40.0f) return;
        Pos const at{ Escort[0].x, Escort[0].y, Escort[0].z, 6.004848f };
        m = Summon(p, Meli, at);
        if (!m) return;
        s.meli = m->GetGUID(); s.escortStep = 0; s.escorting = false;
    }
    if (!s.escorting)
    {
        if (p->GetDistance(m) < 8.0f) { s.escorting = true; s.escortStep = 1; m->SetFacingToObject(p); Speak(p, m, "Stay close, and keep them off me."); m->HandleEmoteCommand(1); RunTo(m, Escort[1], false); }
        return;
    }
    if (p->GetDistance(m) > 120.0f || !p->IsAlive()) { Drop(p, s.meli); s.escorting = false; return; }   // lost: she goes back to the cart
    if (p->GetDistance(m) > 30.0f) { if (m->isMoving()) m->GetMotionMaster()->MoveIdle(); return; }      // she waits for him
    Pos const& at = Escort[s.escortStep];
    if (m->GetDistance2d(at.x, at.y) < 2.0f)
    {
        if (s.escortStep + 1 < std::size(Escort)) { ++s.escortStep; RunTo(m, Escort[s.escortStep], false); }
        else
        {
            p->KilledMonsterCredit(CrEscort);
            Creature* ok = Summon(p, OkScene, OrkalarAt[0]);
            if (ok) { s.ogre = ok->GetGUID(); m->SetFacingToObject(ok); StartScene(p, s, SceneId::Orkalar, Scene_orkalar, { ok, m }); }
        }
    }
    else if (!m->isMoving()) RunTo(m, at, false);
}

// ------------------------------------------------------------------------------------------------ the wagons (98159)
// 3.2: they keep to the road (the director's twenty points, rounded off between them), slow to a crawl where the
// ogres come at them, and end standing in a row at the camp.
constexpr float WagonSpeed = 5.5f, WagonCrawl = 1.8f, LegLength = 8.0f;
void BuildLegs(Player* p, State& s)
{
    s.legs.clear(); s.slow.clear();
    std::vector<Pos> pts{ WagonStart[0] };
    for (Pos const& w : WagonRoute) pts.push_back(w);
    for (std::size_t i = 0; i + 1 < pts.size(); ++i)
    {
        Pos const& p0 = pts[i ? i - 1 : 0]; Pos const& p1 = pts[i]; Pos const& p2 = pts[i + 1]; Pos const& p3 = pts[std::min(i + 2, pts.size() - 1)];
        uint32 const n = std::max<uint32>(1, uint32(std::hypot(p2.x - p1.x, p2.y - p1.y) / LegLength));
        // pts[k + 1] is the director's point k: the crawl runs from his point WagonSlowFrom to WagonSlowTo
        bool const crawl = i >= WagonSlowFrom + 1 && i < WagonSlowTo + 1;
        for (uint32 j = 1; j <= n; ++j)
        {
            float const t = float(j) / float(n), t2 = t * t, t3 = t2 * t;
            auto cr = [&](float a0, float a1, float a2, float a3) { return 0.5f * (2 * a1 + (a2 - a0) * t + (2 * a0 - 5 * a1 + 4 * a2 - a3) * t2 + (3 * a1 - a0 - 3 * a2 + a3) * t3); };
            float const x = cr(p0.x, p1.x, p2.x, p3.x), y = cr(p0.y, p1.y, p2.y, p3.y), z = p1.z + (p2.z - p1.z) * t;
            s.legs.push_back({ x, y, Ground(p, x, y, z), 0.0f }); s.slow.push_back(crawl);
        }
    }
    s.leg = 0;
    // 3.4: a few ambushes, somewhere else every time, never on the first or the last stretch of the road
    s.ambushAt.clear();
    uint32 const n = uint32(s.legs.size()), lo = n / 8, hi = n - n / 8, gap = std::max<uint32>(1, n / 8);
    for (uint32 tries = 0; s.ambushAt.size() < WagonAmbushes && tries < 200 && hi > lo; ++tries)
    {
        uint32 const at = urand(lo, hi - 1);
        if (std::all_of(s.ambushAt.begin(), s.ambushAt.end(), [&](uint32 o) { return (at > o ? at - o : o - at) >= gap; })) s.ambushAt.push_back(at);
    }
}
void DriveTo(Creature* lead, State& s)
{
    Pos const& at = s.legs[s.leg];
    lead->GetMotionMaster()->MovePoint(0, at.x, at.y, at.z, FORCED_MOVEMENT_NONE, s.slow[s.leg] ? WagonCrawl : WagonSpeed, 0.0f, false, true);
}
void DropWagons(Player* p, State& s) { for (auto& g : s.wagons) Drop(p, g); s.wagons.clear(); for (auto& g : s.ambushers) Drop(p, g); s.ambushers.clear(); s.ambushed = false; s.pause = 0; }
void UpdateWagons(Player* p, State& s)
{
    if (!Open(p, QWagons) || Count(p, QWagons, CrWagons)) { if (!s.wagons.empty()) { bool near = false; for (auto& g : s.wagons) if (Creature* w = Get(p, g)) if (p->GetDistance(w) < 50.0f) near = true; if (!near || !Held(p, QWagons)) DropWagons(p, s); } return; }
    if (s.wagons.empty())
    {
        if (Dist(p, WagonStart[0]) > 30.0f) return;
        for (Pos const& at : WagonStart) if (Creature* w = Summon(p, Wagon, at)) s.wagons.push_back(w->GetGUID());
        for (std::size_t i = 1; i < s.wagons.size(); ++i) if (Creature* w = Get(p, s.wagons[i])) if (Creature* f = Get(p, s.wagons[i - 1])) w->GetMotionMaster()->MoveFollow(f, 5.5f, float(M_PI), MOTION_SLOT_ACTIVE, false, true);
        BuildLegs(p, s);
        if (Creature* l = Get(p, s.wagons[0])) DriveTo(l, s);
        return;
    }
    Creature* lead = Get(p, s.wagons[0]);
    if (!lead) { DropWagons(p, s); return; }
    float const away = p->GetDistance(lead);
    if (away > 220.0f || !p->IsAlive()) { DropWagons(p, s); return; }   // lost on the road: they start again from the farm
    // the ogres know what wagons mean: they come at the road, and the wagons crawl through
    // 3.4: one to three of them at each ambush, coming at the road from the side
    for (auto it = s.ambushAt.begin(); it != s.ambushAt.end(); )
    {
        if (s.leg < *it) { ++it; continue; }
        Pos const& trap = s.legs[std::min<std::size_t>(*it, s.legs.size() - 1)];
        uint32 const many = urand(1, WagonAmbushMost);
        float const side = frand(0.0f, 2.0f * float(M_PI));
        for (uint32 k = 0; k < many; ++k)
        {
            float const a = side + (float(k) - float(many - 1) / 2.0f) * 0.5f;
            Pos const at{ trap.x + 16.0f * std::cos(a), trap.y + 16.0f * std::sin(a), trap.z, a + float(M_PI) };
            uint32 const entry = AmbushEntries[urand(0, uint32(std::size(AmbushEntries)) - 1)];
            if (Creature* o = p->SummonCreature(entry, at.x, at.y, Ground(p, at.x, at.y, at.z), at.o, TEMPSUMMON_TIMED_DESPAWN_OUT_OF_COMBAT, 120000, nullptr, true))
            { o->AI()->AttackStart(p); s.ambushers.push_back(o->GetGUID()); }
        }
        it = s.ambushAt.erase(it);
    }
    if (away > 45.0f) { if (lead->isMoving()) lead->GetMotionMaster()->MoveIdle(); return; }    // they wait for their escort
    bool const last = s.leg + 1 >= s.legs.size();
    if (lead->GetDistance2d(s.legs[s.leg].x, s.legs[s.leg].y) < (last ? 2.5f : 3.5f))
    {
        if (last)
        {
            p->KilledMonsterCredit(CrWagons);
            // each to its place in the row at the camp, and they stand there a while
            for (std::size_t i = 0; i < s.wagons.size(); ++i)
                if (Creature* w = Get(p, s.wagons[i]))
                {
                    Pos const& at = WagonsAtCamp[std::min(i, std::size(WagonsAtCamp) - 1)];
                    w->GetMotionMaster()->Clear();
                    w->m_Events.AddEventAtOffset([w, at] { w->GetMotionMaster()->MovePoint(0, at.x, at.y, at.z, FORCED_MOVEMENT_NONE, 2.5f, at.o, true, true); }, std::chrono::milliseconds(400 + 1600 * i));
                    w->DespawnOrUnsummon(45000ms);
                }
            s.wagons.clear();
            return;
        }
        ++s.leg;   // the next leg begins before the wagon stops, so the line never halts between them
        DriveTo(lead, s);
        return;
    }
    if (!lead->isMoving()) DriveTo(lead, s);
}

// ------------------------------------------------------------------------------------------------ a companion (Quinn in Strahnbrad, Rane to Northfold)
void UpdateCompanion(Player* p, State& s)
{
    uint32 want = 0, entry = 0;
    if (Open(p, QErrand) && (Get(p, s.companion) || Dist(p, Cave[0]) < 40.0f)) { want = QErrand; entry = RaneComp; }
    else if (Open(p, QStrahnbrad) && s.strahnbradDone) { want = QStrahnbrad; entry = QuinnComp; }
    if (!want || (s.companionQuest && s.companionQuest != want))
    {
        if (Creature* c = Get(p, s.companion)) { c->GetMotionMaster()->MoveIdle(); c->SetFacingToObject(p); c->DespawnOrUnsummon(6000ms); }
        s.companion.Clear(); s.companionQuest = 0;
        if (!want) return;
    }
    Creature* c = Get(p, s.companion);
    if (!c)
    {
        Pos const at{ p->GetPositionX() - 2.0f * std::cos(p->GetOrientation()), p->GetPositionY() - 2.0f * std::sin(p->GetOrientation()), p->GetPositionZ(), p->GetOrientation() };
        c = Fighter(p, entry, at);
        if (!c) return;
        s.companion = c->GetGUID(); s.companionQuest = want;
        c->GetMotionMaster()->MoveFollow(p, 2.5f, float(M_PI) * 0.75f);
        return;
    }
    if (p->GetDistance(c) > 70.0f && !p->IsInCombat() && !p->IsInFlight())   // never left behind on the road
    {
        c->NearTeleportTo(p->GetPositionX() - 2.0f * std::cos(p->GetOrientation()), p->GetPositionY() - 2.0f * std::sin(p->GetOrientation()), p->GetPositionZ(), p->GetOrientation());
        c->GetMotionMaster()->MoveFollow(p, 2.5f, float(M_PI) * 0.75f);
    }
    // 3.2: at the player's side in the fight, for real; the kill is still left to the player
    if (c->IsInCombat() && p->GetDistance(c) > 20.0f) { c->CombatStop(true); c->GetMotionMaster()->MoveFollow(p, 2.5f, float(M_PI) * 0.75f); return; }
    Creature* t = nullptr;
    if (want == QErrand)
    {
        Unit* v = p->GetVictim();
        t = v && v->ToCreature() && IsSyndicate(v->GetEntry()) && p->GetDistance(v) < 30.0f ? v->ToCreature() : nullptr;
    }
    else   // Quinn in Strahnbrad goes at whoever is nearest him
    {
        float best = 14.0f;
        for (uint32 e : { Villager, VillagerF })
        {
            std::list<Creature*> l; c->GetCreatureListWithEntryInGrid(l, e, best);
            for (Creature* v : l) if (v->IsAlive() && v->IsVisible() && c->GetDistance(v) < best) { best = c->GetDistance(v); t = v; }
        }
        if (!t) { Unit* v = p->GetVictim(); if (v && v->ToCreature() && (v->GetEntry() == Villager || v->GetEntry() == VillagerF)) t = v->ToCreature(); }
    }
    if (t && t->IsAlive()) { Engage(c, t); return; }
    if (!c->IsInCombat() && c->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE) c->GetMotionMaster()->MoveFollow(p, 2.5f, float(M_PI) * 0.75f);
}

// ------------------------------------------------------------------------------------------------ Strahnbrad (98162)
void Cower(Player* p);
void UpdateStrahnbrad(Player* p, State& s)
{
    if (!Held(p, QStrahnbrad)) { if (s.nan && Dist(p, NanAt[0]) > 100.0f) Drop(p, s.nan); return; }
    if (p->GetQuestStatus(QStrahnbrad) == QUEST_STATUS_COMPLETE) return;
    if (!s.strahnbradDone && Count(p, QStrahnbrad, Villager)) { s.strahnbradDone = true; Cower(p); }   // back after a break: it already happened
    if (s.strahnbradDone || s.scene != SceneId::None) return;
    if (Dist(p, QuinnStrahn[0]) > 25.0f) return;
    Creature* nan = Get(p, s.nan); if (!nan) { nan = Summon(p, Nan, NanAt[0]); if (!nan) return; s.nan = nan->GetGUID(); }
    Creature* q = Summon(p, QuinnComp, QuinnStrahn[0]);
    if (!q) return;
    s.own.push_back(q->GetGUID());
    StartScene(p, s, SceneId::Strahnbrad, Scene_strahnbrad, { nan, q });
}
// Once Nan Weller has fallen the others know what has come for them.
void Cower(Player* p)
{
    for (uint32 e : { Villager, VillagerF })
    {
        std::list<Creature*> l; p->GetCreatureListWithEntryInGrid(l, e, 140.0f);
        for (Creature* c : l) if (c->IsAlive()) c->SetUInt32Value(UNIT_NPC_EMOTESTATE, EMOTE_STATE_COWER);
    }
}

// ------------------------------------------------------------------------------------------------ the green rain: Melisara leaves Or'Kalar
void UpdatePlagueOgre(Player* p, State& s)
{
    // 98163: what is left of him, where Melisara left him, and this time he fights
    if (Open(p, QLast))
    {
        Creature* ok = Get(p, s.okLeft);
        if (ok && ok->GetEntry() != OkLast) { Drop(p, s.okLeft); ok = nullptr; }
        if (!ok && Dist(p, OkEnd[0]) < 90.0f)
            if (Creature* last = p->SummonCreature(OkLast, OkEnd[0].x, OkEnd[0].y, Ground(p, OkEnd[0].x, OkEnd[0].y, OkEnd[0].z), OkEnd[0].o, TEMPSUMMON_MANUAL_DESPAWN, 0, nullptr, true))
                s.okLeft = last->GetGUID();
        if (ok && Dist(p, OkEnd[0]) > 150.0f && !ok->IsInCombat()) Drop(p, s.okLeft);
        return;
    }
    bool const after = Held(p, QPlague) ? Count(p, QPlague, CrPlague) >= 3 : Done(p, QPlague);
    if (!after || Held(p, QLast) || Done(p, QLast)) { if (s.okLeft && (Held(p, QLast) || Done(p, QLast) || Dist(p, OkEnd[0]) > 120.0f)) Drop(p, s.okLeft); return; }
    if (s.scene == SceneId::Plague || Get(p, s.okLeft)) return;
    if (Dist(p, OkEnd[0]) > 90.0f) return;
    if (!s.plagueShown && Held(p, QPlague))
    {
        Creature* ok = Summon(p, OkScene, OkLeft[0]); Creature* m = Summon(p, Meli, Beside(OkLeft[0], OkLeft[0].o, 1.2f, 0.0f));
        if (!ok || !m) return;
        m->SetVisible(false);   // 3.2: she is still inside him; she comes out of him in the scene
        s.okLeft = ok->GetGUID(); s.own.push_back(m->GetGUID()); s.plagueShown = true;
        StartScene(p, s, SceneId::Plague, Scene_plague, { ok, m });
        return;
    }
    if (Creature* ok = Summon(p, OkScene, OkEnd[0])) { s.okLeft = ok->GetGUID(); ok->SetStandState(UNIT_STAND_STATE_KNEEL); }
}

// ------------------------------------------------------------------------------------------------ the spoken scenes that start on their own
void WatchScenes(Player* p, State& s)
{
    if (s.scene != SceneId::None || !p->IsAlive() || p->IsInCombat()) return;
    if (Open(p, QStock) && !s.erlandSaid)
        if (Creature* e = Find(p, Erland, 18.0f)) { s.erlandSaid = true; StartScene(p, s, SceneId::Erland, Scene_erland, { e }); return; }
    if (Open(p, QHideout) && !Count(p, QHideout, CrHideout) && Dist(p, Cave[0]) < 14.0f)
    {
        std::vector<Creature*> cast;
        for (uint32 e : Scene_hideout.cast) cast.push_back(Find(p, e, 40.0f));
        if (std::all_of(cast.begin(), cast.end(), [](Creature* c) { return c; })) { StartScene(p, s, SceneId::Hideout, Scene_hideout, cast); return; }
    }
    if (Open(p, QGather) && !Count(p, QGather, CrGather) && Dist(p, RuinsTrigger[0]) < 18.0f)
    {
        std::vector<Creature*> cast;
        for (uint32 e : Scene_ruins.cast) cast.push_back(Find(p, e, 60.0f));
        if (std::all_of(cast.begin(), cast.end(), [](Creature* c) { return c; })) { StartScene(p, s, SceneId::Ruins, Scene_ruins, cast); return; }
    }
    if (Open(p, QFind) && !Count(p, QFind, CrElenora) && Dist(p, ElenoraSits[0]) < 8.0f)
        if (Creature* e = Find(p, Scene_elenora.cast[0], 15.0f)) { StartScene(p, s, SceneId::Elenora, Scene_elenora, { e }); return; }
}
void EndScene(Player* p, State& s)
{
    SceneId const id = s.scene;
    s.scene = SceneId::None; s.def = nullptr;
    switch (id)
    {
        case SceneId::Orkalar: Drop(p, s.meli); s.escorting = false; BeginPossession(p, s); break;
        case SceneId::Plague: { for (auto& g : s.own) Drop(p, g); } s.own.clear(); if (Creature* ok = Get(p, s.okLeft)) ok->SetStandState(UNIT_STAND_STATE_STAND); break;
        case SceneId::Hideout: p->KilledMonsterCredit(CrHideout); break;
        case SceneId::Ruins: p->KilledMonsterCredit(CrGather); break;
        case SceneId::Elenora: p->KilledMonsterCredit(CrElenora); break;
        case SceneId::Strahnbrad:
            s.strahnbradDone = true; Cower(p);
            { for (auto& g : s.own) Drop(p, g); } s.own.clear();            // the Quinn of the scene becomes the Quinn at the player's side
            break;
        default: break;
    }
    s.cast.clear();
}

// ------------------------------------------------------------------------------------------------ the player
class ashes_arathi_player final : public PlayerScript
{
public:
    ashes_arathi_player() : PlayerScript("ashes_arathi_player") { }
    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        if (!p->IsInWorld() || p->GetMapId() != 0 || p->IsGameMaster()) return;
        State& s = *Of(p);
        UpdateScene(p, s, diff);
        if ((s.tick += diff) < TickMs) return;
        s.tick = 0;
        UpdateSoldiers(p, s); UpdateFires(p, s); UpdatePosts(p, s); UpdateEscort(p, s); UpdatePossession(p, s); UpdateWagons(p, s);
        UpdateStrahnbrad(p, s); UpdateCompanion(p, s); UpdatePlagueOgre(p, s); WatchScenes(p, s);
        // 3.4: Stromgarde's soldiers die in the green rain; whoever still needs their insignia has lost his chance
        if (Open(p, QInsignia) && (Done(p, QPlague) || Count(p, QPlague, CrPlague) >= 3)) p->FailQuest(QInsignia);
    }
    void OnPlayerBeforeLogout(Player* p) override
    {
        State& s = *Of(p);
        EndPossession(p, s, false);
        Disband(p, s); for (auto& g : s.posts) Drop(p, g); s.posts.clear();
        DropFires(p, s); s.fireReady = 0;
        Drop(p, s.meli); Drop(p, s.ogre); Drop(p, s.okLeft); Drop(p, s.companion); Drop(p, s.nan); DropWagons(p, s);
        { for (auto& g : s.own) Drop(p, g); } s.own.clear();
        s.scene = SceneId::None;
    }
};

// ------------------------------------------------------------------------------------------------ the things the player uses
struct Mark { Pos const* at; uint32 count, quest, credit, item, firework; uint32 State::*done; float reach; };
bool UseMark(Player* p, Item* item, Mark const& m)
{
    p->SendEquipError(EQUIP_ERR_NONE, item);
    if (!Open(p, m.quest)) return true;
    State& s = *Of(p);
    for (uint32 i = 0; i < m.count; ++i)
    {
        if ((s.*m.done) & (1u << i) || Dist(p, m.at[i]) > m.reach) continue;
        s.*m.done |= 1u << i;
        p->HandleEmoteCommand(EMOTE_ONESHOT_POINT);
        p->CastSpell(p, m.firework, true);
        p->KilledMonsterCredit(m.credit);
        return true;
    }
    p->GetSession()->SendAreaTriggerMessage("Not here.");
    return true;
}
Mark const CenserMark{ Censers, 4, QCenser, CrCenser, ItemCenser, SpellGreenFirework, &State::censers, 10.0f };
Mark const FlareMark{ Flares, 4, QFlares, CrFlare, ItemFlares, SpellRedFirework, &State::flares, 12.0f };
Mark const PlagueMark{ PlagueMarks, 3, QPlague, CrPlague, ItemPlague, SpellGreenFirework, &State::plague, 12.0f };
void Effect(Player* p, Pos const& at, uint32 fire, uint32 secs)
{
    p->SummonGameObject(fire, at.x, at.y, at.z, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, secs);
}
class ashes_arathi_censer final : public ItemScript
{
public:
    ashes_arathi_censer() : ItemScript("ashes_arathi_censer") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const&) override
    {
        uint32 const before = Of(p)->censers;
        UseMark(p, item, CenserMark);
        uint32 const lit = Of(p)->censers & ~before;
        for (uint32 i = 0; i < 4; ++i)
            if (lit & (1u << i))
            {
                Effect(p, Censers[i], PlagueFog, 240);
                // the cloud kills whoever is in it, and goes no further
                for (uint32 e : Witherbark)
                {
                    std::list<Creature*> l; p->GetCreatureListWithEntryInGrid(l, e, 60.0f);
                    for (Creature* c : l) if (c->IsAlive() && !c->IsInCombat() && Dist2(c, Censers[i]) < 13.0f) { c->SetCorpseDelay(300); c->SetHealth(0); c->setDeathState(DeathState::JustDied); }
                }
            }
        return true;
    }
};
class ashes_arathi_flares final : public ItemScript
{
public:
    ashes_arathi_flares() : ItemScript("ashes_arathi_flares") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const&) override
    {
        uint32 const before = Of(p)->flares;
        UseMark(p, item, FlareMark);
        uint32 const lit = Of(p)->flares & ~before;
        for (uint32 i = 0; i < 4; ++i)
            if (lit & (1u << i))
            {
                Pos const at = Flares[i];
                // the catapults answer the mark: three volleys, the ground shaking, and fire where they land
                for (uint32 k = 0; k < 3; ++k)
                    p->m_Events.AddEventAtOffset([p, at, k] { if (p->IsInWorld()) { p->CastSpell(p, SpellRumble, true); if (k != 1) Effect(p, { at.x + 2.0f * float(k) - 2.0f, at.y + 1.5f * float(k) - 1.5f, at.z, 0.0f }, k % 2 ? FireMedium : FireBig, 40); } }, std::chrono::milliseconds(2600 + 1400 * k));
                // 3.2: and then it keeps burning there (UpdateFires)
                p->m_Events.AddEventAtOffset([p, i] { if (p->IsInWorld()) Of(p)->fireReady |= 1u << i; }, 4500ms);
            }
        return true;
    }
};
class ashes_arathi_plague_flares final : public ItemScript
{
public:
    ashes_arathi_plague_flares() : ItemScript("ashes_arathi_plague_flares") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const&) override
    {
        uint32 const before = Of(p)->plague;
        UseMark(p, item, PlagueMark);
        uint32 const lit = Of(p)->plague & ~before;
        for (uint32 i = 0; i < 3; ++i)
            if (lit & (1u << i))
            {
                Pos const at = PlagueMarks[i];
                for (uint32 k = 0; k < 3; ++k)
                    p->m_Events.AddEventAtOffset([p, at, k] { if (p->IsInWorld()) { p->CastSpell(p, SpellRumble, true); Effect(p, { at.x + 3.0f * float(k) - 3.0f, at.y - 2.0f * float(k) + 2.0f, at.z, 0.0f }, PlagueFog, 300); } }, std::chrono::milliseconds(2400 + 1500 * k));
            }
        return true;
    }
};

// 3.2: Or'Kalar's horn, in the ogre's hands
class ashes_arathi_horn final : public ItemScript
{
public:
    ashes_arathi_horn() : ItemScript("ashes_arathi_horn") { }
    bool OnUse(Player* p, Item* item, SpellCastTargets const&) override
    {
        p->SendEquipError(EQUIP_ERR_NONE, item);
        State& s = *Of(p);
        if (!s.possessed || s.horn || !Held(p, QVoice)) return true;
        Unit* body = s.real ? static_cast<Unit*>(Get(p, s.ogre)) : static_cast<Unit*>(p);
        if (!body) return true;
        if (Count(p, QVoice, CrRally) < 6 || Count(p, QVoice, 2583) < 6) { p->GetSession()->SendAreaTriggerMessage("Not yet."); return true; }
        if (body->GetDistance(HornAt[0].x, HornAt[0].y, HornAt[0].z) > 9.0f) { p->GetSession()->SendAreaTriggerMessage("Not here. The middle of the town."); return true; }
        BlowHorn(p, s, body);
        return true;
    }
};

// ------------------------------------------------------------------------------------------------ the people
// The captives of the yard (98153): cut loose, they run for the well and drop out of sight.
class ashes_arathi_captive final : public CreatureScript
{
public:
    ashes_arathi_captive() : CreatureScript("ashes_arathi_captive") { }
    bool OnGossipHello(Player* p, Creature* c) override
    {
        CloseGossipMenuFor(p);
        if (!Open(p, QYard) || !c->IsVisible() || c->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE)) return true;
        static char const* const Thanks[] = { "Gods... thank you.", "Which way? The well? Go, go!", "You're one of them. Why would you..." };
        p->KilledMonsterCredit(Captive);
        c->SetUInt32Value(UNIT_NPC_EMOTESTATE, 0); c->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
        c->Say(Thanks[urand(0, 2)], LANG_UNIVERSAL);
        RunTo(c, Well[0], true);
        c->m_Events.AddEventAtOffset([c] { c->SetVisible(false); }, 9s);
        return true;
    }
};
// A Syndicate body in the lower quarter (98160): marked for the wagons, and taken away.
class ashes_arathi_corpse final : public CreatureScript
{
public:
    ashes_arathi_corpse() : CreatureScript("ashes_arathi_corpse") { }
    bool OnGossipHello(Player* p, Creature* c) override
    {
        CloseGossipMenuFor(p);
        if (!Open(p, QCorpses) || !c->IsVisible()) return true;
        p->HandleEmoteCommand(EMOTE_ONESHOT_POINT);
        p->KilledMonsterCredit(CrCorpse);
        c->m_Events.AddEventAtOffset([c] { c->SetVisible(false); }, 1500ms);
        return true;
    }
};
// The people who are killed and do not fight back: the villagers of Strahnbrad, the last captives, Erland.
class ashes_arathi_victim final : public CreatureScript
{
public:
    ashes_arathi_victim() : CreatureScript("ashes_arathi_victim") { }
    struct AI : public ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { me->SetReactState(REACT_PASSIVE); }
        void AttackStart(Unit*) override { }
        void JustEngagedWith(Unit*) override { if (me->GetEntry() != Erland) me->SetUInt32Value(UNIT_NPC_EMOTESTATE, EMOTE_STATE_COWER); }
        void UpdateAI(uint32) override { }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};
// 3.2: those who fight beside the player: the soldiers of the Defilers, Quinn and Rane, the ogres who follow their
// chief. They fight for real, but they leave the last blow to the player and they do not fall.
uint32 Clamp(Unit* victim, uint32 damage, uint32 pct)
{
    uint32 const floor = std::max<uint32>(1, victim->CountPctFromMaxHealth(int32(pct)));
    if (victim->GetHealth() <= floor) return 0;
    return std::min(damage, victim->GetHealth() - floor);
}
struct HelperAI : public ScriptedAI
{
    HelperAI(Creature* c) : ScriptedAI(c) { me->SetReactState(REACT_DEFENSIVE); }
    uint32 rest = 0;
    void DamageDealt(Unit* victim, uint32& damage, DamageEffectType, SpellSchoolMask) override
    {
        if (victim && !victim->IsControlledByPlayer()) damage = Clamp(victim, damage, 12);
    }
    void DamageTaken(Unit*, uint32& damage, DamageEffectType, SpellSchoolMask) override { damage = Clamp(me, damage, 30); }
    void EnterEvadeMode(EvadeReason) override { me->CombatStop(true); me->GetThreatMgr().ClearAllThreat(); }   // the script sends him back
    void UpdateAI(uint32 diff) override
    {
        if (!UpdateVictim())
        {
            if ((rest += diff) >= 2000) { rest = 0; if (!me->IsInCombat() && me->GetHealth() < me->GetMaxHealth()) me->ModifyHealth(int32(me->CountPctFromMaxHealth(8))); }
            return;
        }
        DoMeleeAttackIfReady();
    }
};
class ashes_defiler final : public CreatureScript
{
public:
    ashes_defiler() : CreatureScript("ashes_defiler") { }
    CreatureAI* GetAI(Creature* c) const override { return new HelperAI(c); }
};
// 3.2: the war in the town: Boulderfist and Stromgarde at each other's throats. They hurt each other but nobody falls to
// the other side; the player can still kill either.
class ashes_arathi_brawler final : public CreatureScript
{
public:
    ashes_arathi_brawler() : CreatureScript("ashes_arathi_brawler") { }
    struct AI : public ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { }
        uint32 look = urand(500, 2500);
        bool Ogre() const { return std::find(std::begin(OgreEntries), std::end(OgreEntries), me->GetEntry()) != std::end(OgreEntries); }
        void DamageDealt(Unit* victim, uint32& damage, DamageEffectType, SpellSchoolMask) override { if (victim && !victim->IsControlledByPlayer()) damage = Clamp(victim, damage, 20); }
        void DamageTaken(Unit* by, uint32& damage, DamageEffectType, SpellSchoolMask) override { if (by && !by->IsControlledByPlayer()) damage = Clamp(me, damage, 20); }
        void UpdateAI(uint32 diff) override
        {
            if (UpdateVictim()) { DoMeleeAttackIfReady(); return; }
            if (look > diff) { look -= diff; return; }
            look = 2000;
            if (me->IsInEvadeMode() || !me->IsAlive()) return;
            Creature* best = nullptr; float bd = 18.0f;
            auto scan = [&](uint32 const* b, uint32 const* e) {
                for (; b != e; ++b) { std::list<Creature*> l; me->GetCreatureListWithEntryInGrid(l, *b, bd); for (Creature* c : l) if (c->IsAlive() && c->IsVisible() && me->GetDistance(c) < bd && me->IsWithinLOSInMap(c)) { bd = me->GetDistance(c); best = c; } }
            };
            if (Ogre()) scan(std::begin(HumanEntries), std::end(HumanEntries)); else scan(std::begin(OgreEntries), std::end(OgreEntries));
            if (best) Engage(me, best);
        }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};
// 3.2: Quinn's way back to Northfold, once Old Sins is behind them, and Rane's to the cave once Northfold is done.
void Travel(Player* p, Creature* c, char const* line, Pos const& to)
{
    CloseGossipMenuFor(p);
    if (line && *line) Speak(p, c, line);
    c->HandleEmoteCommand(EMOTE_ONESHOT_POINT);
    p->m_Events.AddEventAtOffset([p, to] { if (p->IsInWorld() && p->GetMapId() == 0 && p->IsAlive() && !p->IsInCombat()) p->NearTeleportTo(to.x, to.y, to.z, to.o); }, 1800ms);
}
class ashes_arathi_quinn final : public CreatureScript
{
public:
    ashes_arathi_quinn() : CreatureScript("ashes_arathi_quinn") { }
    bool OnGossipHello(Player* p, Creature* c) override
    {
        if (c->IsQuestGiver()) p->PrepareQuestMenu(c->GetGUID());
        if (Done(p, QStrahnbrad) && !Done(p, QErrand) && c->GetDistance2d(QuinnTp[0].x, QuinnTp[0].y) > 80.0f)
            AddGossipItemFor(p, GOSSIP_ICON_CHAT, "Take me to Northfold.", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
        SendGossipMenuFor(p, p->GetGossipTextId(c), c->GetGUID());
        return true;
    }
    bool OnGossipSelect(Player* p, Creature* c, uint32, uint32 action) override
    {
        if (action == GOSSIP_ACTION_INFO_DEF + 1) Travel(p, c, "I'll buy you time. Go.", QuinnTp[0]); else CloseGossipMenuFor(p);
        return true;
    }
};
class ashes_arathi_rane final : public CreatureScript
{
public:
    ashes_arathi_rane() : CreatureScript("ashes_arathi_rane") { }
    bool OnGossipHello(Player* p, Creature* c) override
    {
        if (c->IsQuestGiver()) p->PrepareQuestMenu(c->GetGUID());
        if (Done(p, QErrand) && !Done(p, QHideout) && c->GetDistance2d(RaneTp[0].x, RaneTp[0].y) > 80.0f)
            AddGossipItemFor(p, GOSSIP_ICON_CHAT, "Let's go.", GOSSIP_SENDER_MAIN, GOSSIP_ACTION_INFO_DEF + 1);
        SendGossipMenuFor(p, p->GetGossipTextId(c), c->GetGUID());
        return true;
    }
    bool OnGossipSelect(Player* p, Creature* c, uint32, uint32 action) override
    {
        if (action == GOSSIP_ACTION_INFO_DEF + 1) Travel(p, c, "", RaneTp[0]); else CloseGossipMenuFor(p);
        return true;
    }
    CreatureAI* GetAI(Creature* c) const override { return new HelperAI(c); }   // the same Rane walks at the player's side
};
// Or'Kalar's last stand (98163): he curses them all, and the last of it as he falls.
class ashes_arathi_orkalar final : public CreatureScript
{
public:
    ashes_arathi_orkalar() : CreatureScript("ashes_arathi_orkalar") { }
    struct AI : public ScriptedAI
    {
        AI(Creature* c) : ScriptedAI(c) { }
        bool cursed = false;
        void Reset() override { cursed = false; }
        void JustEngagedWith(Unit*) override { me->Yell(OrkalarLast[0], LANG_UNIVERSAL); }
        void DamageTaken(Unit*, uint32& damage, DamageEffectType, SpellSchoolMask) override
        {
            if (!cursed && me->GetHealth() > damage && me->HealthBelowPctDamaged(35, damage)) { cursed = true; me->Yell(OrkalarLast[1], LANG_UNIVERSAL); }
        }
        void JustDied(Unit*) override { me->Say(OrkalarLast[2], LANG_UNIVERSAL); }
        void UpdateAI(uint32) override { if (!UpdateVictim()) return; DoMeleeAttackIfReady(); }
    };
    CreatureAI* GetAI(Creature* c) const override { return new AI(c); }
};
// Kept so that a world that still names the old witness script finds one (it did nothing in 3.1).
class ashes_arathi_witness final : public CreatureScript
{
public:
    ashes_arathi_witness() : CreatureScript("ashes_arathi_witness") { }
};
}  // namespace

void AddSC_ashes_arathi()
{
    new ashes_arathi_player();
    new ashes_arathi_censer(); new ashes_arathi_flares(); new ashes_arathi_plague_flares();
    new ashes_arathi_captive(); new ashes_arathi_corpse(); new ashes_arathi_victim(); new ashes_defiler(); new ashes_arathi_orkalar();
    new ashes_arathi_horn(); new ashes_arathi_brawler(); new ashes_arathi_quinn(); new ashes_arathi_rane();
    new ashes_arathi_witness();
}
