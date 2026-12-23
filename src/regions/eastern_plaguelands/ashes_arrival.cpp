// Ashes of Lordaeron 4.0: Naxxramas over the Plaguelands, and Acherus. Neither is spawned: this file tells single
// clients about them, the way ashes_world_stage.cpp tells them about Dalaran's city, so each player sees his own sky.
//
// Naxxramas hangs over Plaguewood for whoever has opened its stage of Individual Progression, until the Burning Crusade.
// Its arrival is a flight along a table of the client (content/r400.py): in from the sea, over the chapel of Light's Hope,
// away to Plaguewood. Acherus stands where Blizzard's map had it, for Death Knights and once Northrend is open.
#include "Chat.h"
#include "CommandScript.h"
#include "CellImpl.h"
#include "Creature.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Opcodes.h"
#include "Player.h"
#include "QuestDef.h"
#include "ScriptMgr.h"
#include "UpdateData.h"
#include "UpdateMask.h"
#include "WorldPacket.h"
#include "ashes_arrival_data.h"
#include "../../shared/ashes_helper.h"
#include <cmath>
#include <algorithm>
#include <list>
#include <vector>
namespace
{
using namespace Ashes::Arrival;
// Hidden finished quests are how Individual Progression keeps a character's stage: 66000 + stage.
constexpr uint32 StageQuest = 66000, LastStage = 18, StageNaxxramas = 6, StageOutland = 8, StageNorthrend = 13;
constexpr uint32 ArrivalQuest = 99680;
constexpr float HoldAt[] = { 2460.4f, -5593.6f, 352.45f };
constexpr float HoldFacing = 0.5934f;                       // the map square's turn of -146 degrees, plus 180
constexpr float Sight = 2400.0f, Lost = 2500.0f;            // more than the client draws, so it never pops up
constexpr float YardReach = 115.0f, StartReach = 250.0f;
constexpr uint32 ArgentGuardM = 9601698, ArgentGuardF = 9601699;      // our own (content/r420.py)
constexpr ObjectGuid::LowType Counter = 0x00F5E1B0;         // 0 the flight, 1 its copy under the ground, 2 the one that stands, 3 Acherus, 4 the small one over Andorhal
constexpr uint32 Loading = 5000;                            // the client reads the model before the bell
constexpr uint32 BellSound = 6594, BellEvery = 4500, GroundShakes = 33271;
constexpr uint32 WeatherLight = 2556, LightAt = 6000, LightIn = 14000, LightOut = 15000;
constexpr uint32 ArrivalLight = 1778;                       // 4.1: the burning sky of the Death Knights (the director's choice)

struct Sky : DataMap::Base
{
    uint32 timer = 0;
    bool stands = false, hold = false;          // on this client now
    bool showStands = false, showHold = false;  // switched on by the command
    uint8 flight = 0;                           // 1 + index of the flight on this client
    int32 clock = 0;                            // below 0 while the client loads
    uint32 bell = 0, shake = 0;
    uint8 step = 0;
    std::size_t cry = 0;                        // the next voice in the yard
};
Sky* Of(Player* p) { return p->CustomData.GetDefault<Sky>("ashes_arrival"); }
bool Passed(Player* p, uint32 stage)
{
    for (uint32 n = stage; n <= LastStage; ++n)
        if (p->GetQuestRewardStatus(StageQuest + n))
            return true;
    return false;
}
float Off(Player* p, float const* at) { return std::hypot(p->GetPositionX() - at[0], p->GetPositionY() - at[1]); }

ObjectGuid GuidOf(uint32 which, uint32 entry) { return ObjectGuid(which ? HighGuid::GameObject : HighGuid::Transport, which ? entry : 0, ObjectGuid::LowType(Counter + which)); }
void Send(Player* p, ByteBuffer const& block)
{
    UpdateData update;
    update.AddUpdateBlock(block);
    WorldPacket packet;
    if (update.BuildPacket(packet))
        p->SendDirectMessage(&packet);
}
int64 Packed(float facing)
{
    int64 const z = int64(int32(std::sin(facing / 2) * (1 << 20)) * (std::cos(facing / 2) >= 0 ? 1 : -1));
    return z & ((1 << 21) - 1);
}
void Tell(Player* p, uint32 which, uint32 entry, uint32 display, float const* at, float z, float facing, uint32 rest, float size = 1.0f)
{
    bool const lift = which == 0;
    ObjectGuid const guid = GuidOf(which, entry);
    ByteBuffer block(200);
    block << uint8(UPDATETYPE_CREATE_OBJECT) << guid.WriteAsPacked() << uint8(TYPEID_GAMEOBJECT);
    block << uint16((lift ? UPDATEFLAG_TRANSPORT : 0) | UPDATEFLAG_LOWGUID | UPDATEFLAG_STATIONARY_POSITION | UPDATEFLAG_ROTATION);
    block << float(at[0]) << float(at[1]) << float(z) << float(facing);
    block << uint32(Counter + which);
    if (lift)
        block << uint32(0);
    block << int64(Packed(facing));

    UpdateMask mask;
    mask.SetCount(GAMEOBJECT_END);
    ByteBuffer values(64);
    auto set = [&](uint32 field, auto value) { mask.SetBit(field); values << value; };   // in the order of the fields
    uint64 const raw = guid.GetRawValue();
    set(OBJECT_FIELD_GUID, uint32(raw & 0xFFFFFFFF));
    set(OBJECT_FIELD_GUID + 1, uint32(raw >> 32));
    set(OBJECT_FIELD_TYPE, uint32(TYPEMASK_OBJECT | TYPEMASK_GAMEOBJECT));
    set(OBJECT_FIELD_ENTRY, uint32(entry));
    set(OBJECT_FIELD_SCALE_X, float(size));
    set(GAMEOBJECT_DISPLAYID, uint32(display));
    set(GAMEOBJECT_FLAGS, uint32(lift ? GO_FLAG_TRANSPORT | GO_FLAG_NODESPAWN : GO_FLAG_NOT_SELECTABLE | GO_FLAG_NODESPAWN));
    set(GAMEOBJECT_PARENTROTATION + 3, float(1.0f));
    set(GAMEOBJECT_DYNAMIC, uint32(lift ? 0xFFFF0000 : 0));   // at rest, at the end of its way back
    set(GAMEOBJECT_LEVEL, uint32(rest));
    set(GAMEOBJECT_BYTES_1, uint32(GO_STATE_READY) | (uint32(lift ? GAMEOBJECT_TYPE_TRANSPORT : GAMEOBJECT_TYPE_GENERIC) << 8) | (100u << 24));
    block << uint8(mask.GetBlockCount());
    mask.AppendToPacket(&block);
    block.append(values);
    Send(p, block);
}
void Forget(Player* p, uint32 which, uint32 entry)
{
    WorldPacket data(SMSG_DESTROY_OBJECT, 8 + 1);
    data << GuidOf(which, entry) << uint8(0);
    p->SendDirectMessage(&data);
}
void Go(Player* p)
{
    ByteBuffer block(40);
    block << uint8(UPDATETYPE_VALUES) << GuidOf(0, 0).WriteAsPacked();
    UpdateMask mask;
    mask.SetCount(GAMEOBJECT_END);
    mask.SetBit(GAMEOBJECT_DYNAMIC);
    mask.SetBit(GAMEOBJECT_BYTES_1);
    block << uint8(mask.GetBlockCount());
    mask.AppendToPacket(&block);
    block << uint32(0) << uint32(uint32(GO_STATE_ACTIVE) | (uint32(GAMEOBJECT_TYPE_TRANSPORT) << 8) | (100u << 24));
    Send(p, block);
}
void Light(Player* p, uint32 light, uint32 fade)
{
    WorldPacket data(SMSG_OVERRIDE_LIGHT, 4 + 4 + 4);
    data << uint32(WeatherLight) << uint32(light) << uint32(fade);
    p->SendDirectMessage(&data);
}

// ---------------------------------------------------------------- the yard (5.0.2: who does what, and where, is the director's)
struct Anybody
{
    WorldObject const* from;
    bool operator()(Unit* u) const { return from->IsWithinDist(u, YardReach, false); }
};
constexpr uint32 EmoteReady = 333, EmoteCower = 431, Leonid = 11036, Maxwell = 11034, Sentry = 16378;
enum Part : uint8 { Cower, Flee };
struct Role { uint32 entry; Part part; uint32 at; float speed; std::vector<Position> way; };      // at: milliseconds of the flight
std::vector<Role> const Roles = {
    { 16283, Cower, 47500, 0.0f, {} },                                                             // Stonebruiser
    { 16135, Cower, 51500, 0.0f, {} },                                                             // Rayne, once she has shouted after Rimblat
    { 12941, Cower, 45500, 0.0f, { { 2317.8237f, -5308.1830f, 81.9970f, 5.5990f } } },             // Jase Farlane
    { 11063, Cower, 48500, 0.0f, { { 2257.6920f, -5347.3867f, 86.9399f, 1.5388f } } },             // Carlin Redpath
    { 17069, Flee, 47000, 0.0f, { { 2252.6514f, -5334.5654f, 85.1172f, 3.2530f }, { 2238.6462f, -5310.2876f, 82.1678f, 2.0940f }, { 2219.5725f, -5261.9624f, 77.1809f, 1.9448f } } },
    { 16134, Flee, 46500, 0.0f, { { 2279.7786f, -5283.2935f, 82.5113f, 1.4979f }, { 2287.5605f, -5254.0356f, 81.2604f, 1.4060f }, { 2279.4270f, -5215.0415f, 82.2125f, 1.7909f } } },
    { 11033, Flee, 44500, 0.0f, { { 2294.4377f, -5290.2036f, 81.9961f, 2.0862f }, { 2287.3855f, -5275.4040f, 81.9763f, 2.0155f }, { 2274.5483f, -5265.3936f, 80.8174f, 2.4867f },
        { 2243.2004f, -5251.9770f, 74.9948f, 2.7498f }, { 2213.0735f, -5238.8364f, 80.1725f, 2.7223f } } },
    { 16212, Flee, 45000, 10.5f, { { 2311.4690f, -5317.5815f, 81.9968f, 2.0155f }, { 2311.0264f, -5309.6700f, 81.9968f, 1.6267f }, { 2307.0916f, -5306.1523f, 81.9968f, 2.4121f },
        { 2308.6930f, -5271.5083f, 82.0847f, 1.5246f }, { 2320.1326f, -5246.3750f, 84.5927f, 1.1437f }, { 2331.3796f, -5214.2530f, 83.9838f, 1.2340f } } },      // Metz, on horseback
};
// What is called out in the yard, beside the words of the two who came out of the chapel (content/r502.py keeps time with it).
struct Cry { uint32 at, entry, spawn; bool loud; uint32 emote; char const* text; };
Cry const Cries[] = {
    { 20500, Sentry, 53896, true, EMOTE_ONESHOT_POINT, "There's something in the sky! Over the mountains!" },
    { 25500, 16135, 0, false, EMOTE_ONESHOT_QUESTION, "That isn't a mountain. It's moving!" },
    { 48800, 16135, 0, true, EMOTE_ONESHOT_EXCLAMATION, "You coward!" },
    { 53000, 12941, 0, true, EMOTE_ONESHOT_EXCLAMATION, "It's right on top of us!" },
    { 57000, 16283, 0, true, EMOTE_ONESHOT_BEG, "Light, save us!" },
    { 61500, Sentry, 69679, true, EMOTE_ONESHOT_EXCLAMATION, "Get down! Get down!" },
    { 66000, 11063, 0, false, EMOTE_ONESHOT_NO, "Don't look at it. Don't look at it." },
    { 120000, 12941, 0, false, EMOTE_ONESHOT_QUESTION, "Is it gone? Tell me that it's gone." },
    { 123500, Sentry, 69679, false, EMOTE_ONESHOT_TALK, "I dropped my sword. I didn't even hear it fall." },
    { 127000, 16283, 0, false, EMOTE_ONESHOT_EXCLAMATION, "We can't stay here. You saw it! We can't stay here!" },
    { 130500, Sentry, 53896, false, EMOTE_ONESHOT_NO, "Where would you go? It flies." },
    { 134000, 16135, 0, false, EMOTE_ONESHOT_TALK, "Did you see Leonid's face? I've never seen him frightened before." },
};
void CallOut(Player* p, Cry const& c)
{
    std::list<Creature*> all; p->GetCreatureListWithEntryInGrid(all, c.entry, 110.0f);
    Creature* who = nullptr;
    for (Creature* x : all) if (x->IsAlive() && x->IsVisible() && (!c.spawn || x->GetSpawnId() == c.spawn) && (!who || p->GetDistance(x) < p->GetDistance(who))) who = x;
    if (!who) return;
    WorldPacket data;      // the whole yard is further across than a voice carries on the server
    ChatHandler::BuildChatPacket(data, c.loud ? CHAT_MSG_MONSTER_YELL : CHAT_MSG_MONSTER_SAY, LANG_UNIVERSAL, who, p, c.text);
    p->SendDirectMessage(&data);
    who->HandleEmoteCommand(c.emote);
}
bool Free(Creature* c) { return c->IsAlive() && !c->IsInCombat(); }
void Face(Creature* c, float o) { if (Free(c) && !c->isMoving()) c->SetFacingTo(o); }
void Pose(Creature* c, uint32 emote) { c->SetUInt32Value(UNIT_NPC_EMOTESTATE, emote); }
Position HomeOf(Creature* c)
{
    if (CreatureData const* d = c->GetCreatureData()) return Position(d->posX, d->posY, d->posZ, d->orientation);
    return c->GetHomePosition();
}
// Whoever has run away is out of sight until nobody stands in the yard any more, or for five minutes at the most.
void ComeBack(Creature* c, uint32 turns)
{
    c->m_Events.AddEventAtOffset([c, turns]
    {
        Position const h = HomeOf(c);
        bool watched = false;
        for (auto const& ref : c->GetMap()->GetPlayers()) if (Player* p = ref.GetSource()) if (p->GetDistance2d(h.GetPositionX(), h.GetPositionY()) < (turns > 30 ? 45.0f : 110.0f)) watched = true;
        if (watched && turns < 90) { ComeBack(c, turns + 1); return; }
        c->NearTeleportTo(h.GetPositionX(), h.GetPositionY(), h.GetPositionZ(), h.GetOrientation());
        c->SetVisible(true);
        c->IsAIEnabled = c->AI() != nullptr;
    }, 10s);
}
void Play(Creature* c, Role const& r, Flight const& f)
{
    uint32 const before = c->GetUInt32Value(UNIT_NPC_EMOTESTATE);
    Role const* role = &r;
    c->m_Events.AddEventAtOffset([c] { Face(c, Sea); }, Milliseconds(urand(19000, 24000)));
    if (r.part == Flee)
    {
        c->m_Events.AddEventAtOffset([c, role]
        {
            if (!Free(c)) return;
            Pose(c, 0);
            c->IsAIEnabled = false;     // nobody answers a neighbour who has run away
            Ashes::Route::Go(c, role->way, true, [](Creature* x) { x->SetVisible(false); ComeBack(x, 0); }, role->speed);
        }, Milliseconds(r.at));
        return;
    }
    c->m_Events.AddEventAtOffset([c, role]
    {
        if (!Free(c)) return;
        if (role->way.empty()) { Pose(c, EmoteCower); return; }
        Pose(c, 0);
        Ashes::Route::Go(c, role->way, true, [](Creature* x) { Pose(x, EmoteCower); });
    }, Milliseconds(r.at));
    c->m_Events.AddEventAtOffset([c, before] { Pose(c, before); }, Milliseconds(f.over + 51000));
    c->m_Events.AddEventAtOffset([c, role]
    {
        if (!Free(c)) return;
        Position const h = HomeOf(c);
        if (role->way.empty()) c->SetFacingTo(h.GetOrientation()); else Ashes::Route::Go(c, { h }, false);
    }, Milliseconds(f.rest + 6000));
}
void Yard(Player* p, Flight const& f)
{
    std::list<Creature*> all;
    Anybody check{ p };
    Acore::CreatureListSearcher<Anybody> searcher(p, all, check);
    Cell::VisitObjects(p, searcher, YardReach);
    uint32 n = 0;
    for (Creature* c : all)
    {
        uint32 const e = c->GetEntry();
        if (e == Leonid || e == Maxwell || !c->IsAlive() || !c->IsVisible() || c->IsInCombat() || c->IsHostileTo(p)) continue;
        if (auto r = std::find_if(Roles.begin(), Roles.end(), [e](Role const& x) { return x.entry == e; }); r != Roles.end()) { Play(c, *r, f); continue; }
        uint32 const before = c->GetUInt32Value(UNIT_NPC_EMOTESTATE), late = urand(300, 2600);
        bool const guard = e == Sentry || e == ArgentGuardM || e == ArgentGuardF;
        if (guard)
        {
            float const back = c->GetOrientation(); bool const walks = c->GetMotionMaster()->GetCurrentMovementGeneratorType() != IDLE_MOTION_TYPE;
            c->m_Events.AddEventAtOffset([c, walks]
            {
                if (!Free(c) || c->getStandState() != UNIT_STAND_STATE_STAND) return;
                if (walks) { c->PauseMovement(118000); c->StopMoving(); }
                c->SetFacingTo(Sea); Pose(c, EmoteReady);
            }, Milliseconds(18500 + 2 * late));
            c->m_Events.AddEventAtOffset([c] { if (Free(c) && !c->isMoving()) c->SetFacingTo(c->GetAngle(Rest[0], Rest[1])); }, Milliseconds(f.over + 6000 + 2 * late));
            c->m_Events.AddEventAtOffset([c, before, back, walks] { Pose(c, before); if (!walks) Face(c, back); }, Milliseconds(f.rest + 3000 + 2 * late));
            continue;
        }
        if (c->IsSummon() || c->isMoving() || c->GetCreatureTemplate()->type != CREATURE_TYPE_HUMANOID || c->GetMotionMaster()->GetCurrentMovementGeneratorType() != IDLE_MOTION_TYPE)
            continue;
        uint32 const kind = c->getStandState() == UNIT_STAND_STATE_STAND ? n++ % 3 : 2;      // one cowers, one kneels, one only stands and looks
        float const back = c->GetOrientation(), away = c->GetAngle(Rest[0], Rest[1]);
        c->m_Events.AddEventAtOffset([c] { Face(c, Sea); }, Milliseconds(19000 + 2 * late));
        if (kind < 2)
        {
            c->m_Events.AddEventAtOffset([c, kind] { if (!Free(c)) return; if (kind) c->SetStandState(UNIT_STAND_STATE_KNEEL); else Pose(c, EmoteCower); }, Milliseconds(f.over - 17000 + 3 * late));
            c->m_Events.AddEventAtOffset([c, kind, before] { if (!kind) Pose(c, before); else if (c->getStandState() == UNIT_STAND_STATE_KNEEL) c->SetStandState(UNIT_STAND_STATE_STAND); }, Milliseconds(f.over + 40000 + 3 * late));
        }
        c->m_Events.AddEventAtOffset([c, away] { Face(c, away); }, Milliseconds(f.over + 6000 + 2 * late));
        c->m_Events.AddEventAtOffset([c, back] { Face(c, back); }, Milliseconds(f.rest + 3 * late));
    }
}
// ---------------------------------------------------------------- the way out of the chapel, the director's points
std::vector<Position> const Way = {
    { 2303.5986f, -5348.5825f, 91.5752f, 2.1812f }, { 2301.4983f, -5344.1885f, 90.8802f, 1.9063f }, { 2303.8904f, -5340.3470f, 90.8802f, 1.2034f },
    { 2299.7146f, -5334.7305f, 90.8802f, 2.2283f }, { 2294.1897f, -5334.4900f, 90.8802f, 2.6406f }, { 2287.9053f, -5325.1730f, 90.8990f, 2.1655f },
    { 2283.1138f, -5316.9697f, 88.5306f, 2.0791f }, { 2280.7190f, -5297.8833f, 84.6609f, 1.6942f }, { 2268.2622f, -5291.9260f, 82.3586f, 2.7074f } };
Position const LeonidAt = { 2258.3330f, -5287.6943f, 81.9374f, 5.4838f }, MaxwellAt = { 2256.0188f, -5291.4473f, 82.0995f, 5.8686f };

void EndFlight(Player* p, Sky* s)
{
    if (!s->flight)
        return;
    Forget(p, 0, 0);
    Forget(p, 1, Stands);
    if (s->step >= 2)
        Light(p, 0, LightOut);
    s->flight = s->step = 0;
}
void UpdateFlight(Player* p, Sky* s, uint32 diff)
{
    if (!s->flight)
        return;
    Flight const& f = Flights[s->flight - 1];
    s->clock += int32(diff);
    if (s->clock < 0)
        return;
    if (!s->step)
    {
        s->step = 1;
        s->bell = 0;
        s->shake = 1;
        s->cry = 0;
        Go(p);
        Yard(p, f);
    }
    while (s->cry < std::size(Cries) && s->clock >= int32(Cries[s->cry].at)) CallOut(p, Cries[s->cry++]);
    if (s->step == 1 && s->clock >= int32(LightAt))
    {
        s->step = 2;
        Light(p, ArrivalLight, LightIn);
    }
    if (s->step == 2 && s->clock >= int32(f.rest) + 2000)
    {
        // The one that stands takes its place exactly, then the one that flew goes.
        s->showStands = true;
        s->step = 3;
        s->timer = 0;
    }
    if (s->step == 3 && s->clock >= int32(f.rest) + 5000)
    {
        EndFlight(p, s);
        return;
    }
    if (s->step < 3)
    {
        s->bell = s->bell > diff ? s->bell - diff : 0;
        if (!s->bell)
        {
            p->PlayDirectSound(BellSound, p);
            s->bell = BellEvery;
        }
        // The ground hums while it is near: from ten seconds before the chapel until ten seconds after.
        if (s->clock > int32(f.over) - 10000 && s->clock < int32(f.over) + 10000)
        {
            s->shake = s->shake > diff ? s->shake - diff : 0;
            if (!s->shake)
            {
                p->CastSpell(p, GroundShakes, true);
                s->shake = 4000;
            }
        }
    }
}
void UpdateSky(Player* p, Sky* s)
{
    bool const map = p->GetMapId() == 0;
    // It hangs there from the night when its bells rang for this player (99680), and not a day sooner, whatever his stage (5.0.1).
    bool const seen = p->GetQuestStatus(ArrivalQuest) == QUEST_STATUS_COMPLETE || p->GetQuestRewardStatus(ArrivalQuest);
    bool const naxx = map && (s->showStands || (seen && Passed(p, StageNaxxramas) && !Passed(p, StageOutland))) && (!s->flight || s->step == 3)
        && Off(p, Rest) < (s->stands ? Lost : Sight);
    if (naxx != s->stands)
    {
        if (naxx)
            Tell(p, 2, Stands, NaxxDisplay, Rest, Rest[2], 0.0f, 0);
        else
            Forget(p, 2, Stands);
        s->stands = naxx;
    }
    bool const hold = map && (s->showHold || p->getClass() == CLASS_DEATH_KNIGHT || Passed(p, StageNorthrend)) && Off(p, HoldAt) < (s->hold ? Lost : Sight);
    if (hold != s->hold)
    {
        if (hold)
            Tell(p, 3, Hold, HoldDisplay, HoldAt, HoldAt[2], HoldFacing, 0);
        else
            Forget(p, 3, Hold);
        s->hold = hold;
    }
}

bool Start(Player* p, Sky* s)
{
    if (p->GetMapId() != 0 || Off(p, Chapel) > StartReach || s->flight)
        return false;
    if (s->stands)
    {
        Forget(p, 2, Stands);
        s->stands = false;
    }
    s->showStands = false;
    s->flight = 1;
    s->step = 0;
    s->clock = -int32(Loading);
    float const under[] = { Chapel[0], Chapel[1] };
    Tell(p, 1, Stands, NaxxDisplay, under, -1300.0f, 0.0f, 0);   // the client reads the model, out of sight
    Tell(p, 0, Flights[0].entry, NaxxDisplay, Chapel, Chapel[2], 0.0f, Flights[0].rest);
    return true;
}

class ashes_arrival final : public PlayerScript
{
public:
    ashes_arrival() : PlayerScript("ashes_arrival", { PLAYERHOOK_ON_SEND_INITIAL_PACKETS_BEFORE_ADD_TO_MAP, PLAYERHOOK_ON_UPDATE }) { }
    // A client forgets every object with the map it leaves, and its lights too.
    void OnPlayerSendInitialPacketsBeforeAddToMap(Player* p, WorldPacket& /*data*/) override
    {
        Sky* s = Of(p);
        s->stands = s->hold = false;
        s->flight = s->step = 0;
        s->timer = 1000;
    }
    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        if (!p->IsInWorld())
            return;
        Sky* s = Of(p);
        UpdateFlight(p, s, diff);
        if (s->timer > diff)
        {
            s->timer -= diff;
            return;
        }
        s->timer = 1000;
        UpdateSky(p, s);
    }
};

using namespace Acore::ChatCommands;
class ashes_arrival_commands final : public CommandScript
{
public:
    ashes_arrival_commands() : CommandScript("ashes_arrival_commands") { }
    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable ashes =
        {
            { "arrival", HandleArrival, SEC_GAMEMASTER, Console::No },
            { "naxxramas", HandleNaxxramas, SEC_GAMEMASTER, Console::No },
            { "acherus", HandleAcherus, SEC_GAMEMASTER, Console::No },
            { "allies", HandleAllies, SEC_GAMEMASTER, Console::No }
        };
        static ChatCommandTable root = { { "ashes", ashes } };
        return root;
    }
    // ".ashes arrival": the director chose the speed and the light (4.1)
    static bool HandleArrival(ChatHandler* handler)
    {
        Player* p = handler->GetPlayer();
        Sky* s = Of(p);
        if (!Start(p, s))
        {
            handler->SendSysMessage("Not now. Stand at Light's Hope, and wait until the last run is over.");
            return true;
        }
        handler->SendSysMessage("The bell starts in five seconds.");
        return true;
    }
    static bool HandleNaxxramas(ChatHandler* handler)
    {
        Sky* s = Of(handler->GetPlayer());
        s->showStands = !s->showStands;
        s->timer = 0;
        handler->SendSysMessage(s->showStands ? "Naxxramas hangs over Plaguewood, for you alone, until you use this again or log out." : "Naxxramas is gone, unless your stage shows it.");
        return true;
    }
    // 5.0.1: ".ashes allies": what those who fight beside the player, and those who fight them, are doing at this moment
    static bool HandleAllies(ChatHandler* handler)
    {
        Player* p = handler->GetPlayer();
        std::list<Creature*> all; Anybody check{ p };
        Acore::CreatureListSearcher<Anybody> searcher(p, all, check);
        Cell::VisitObjects(p, searcher, YardReach);
        uint32 n = 0;
        for (Creature* c : all)
        {
            auto* b = dynamic_cast<Ashes::Helper::Brawler*>(c->AI());
            if (!b || !c->IsAlive()) continue;
            Unit* v = c->GetVictim();
            handler->PSendSysMessage("{} {}: after {}, {:.1f} yd, reach {}, blows {}, combat {}, threat {}, may attack {}, faction {}, phase {}", c->GetName(), c->GetGUID().GetCounter(), v ? v->GetName() : "nobody", v ? c->GetDistance(v) : 0.0f,
                v && c->IsWithinMeleeRange(v) ? "yes" : "no", b->swings, c->IsInCombat() ? "yes" : "no", c->GetThreatMgr().GetThreatListSize(), v ? (c->CanCreatureAttack(v) ? "yes" : "no") : "-", c->GetFaction(), c->GetPhaseMask());
            if (++n >= 20) break;
        }
        if (!n) handler->SendSysMessage("Nobody of ours is fighting here.");
        return true;
    }
    static bool HandleAcherus(ChatHandler* handler)
    {
        Sky* s = Of(handler->GetPlayer());
        s->showHold = !s->showHold;
        s->timer = 0;
        handler->SendSysMessage(s->showHold ? "Acherus hangs over Light's Hope, for you alone, until you use this again or log out." : "Acherus is gone, unless your class or stage shows it.");
        return true;
    }
};
}
// 4.1: the small necropolis over Andorhal, shown the same way (regions/western_plaguelands/ashes_wpl.cpp)
namespace Ashes::Arrival
{
void ShowNecropolis(Player* p, float x, float y, float z, float size)
{
    float const at[] = { x, y };
    Tell(p, 4, Necropolis, NecropolisDisplay, at, z, 0.0f, 0, size);
}
void HideNecropolis(Player* p) { Forget(p, 4, Necropolis); }
bool Begin(Player* p) { return Start(p, Of(p)); }
void WalkOut(Creature* leonid, Creature* maxwell)
{
    auto go = [](Creature* c, Position const& end) { std::vector<Position> w = Way; w.push_back(end); Ashes::Route::Go(c, w, false); };
    if (leonid) go(leonid, LeonidAt);
    if (maxwell)
    {
        Ashes::Route::Hold(maxwell);      // he is already on his way for whoever waits for both
        maxwell->m_Events.AddEventAtOffset([maxwell, go] { go(maxwell, MaxwellAt); }, 1900ms);
    }
}
void WalkHome(Creature* leonid, Creature* maxwell)
{
    auto go = [](Creature* c)
    {
        if (!c || !c->IsAlive() || c->IsInCombat()) return;
        Position const h = HomeOf(c);
        if (c->GetDistance2d(h.GetPositionX(), h.GetPositionY()) < 1.0f) { Pose(c, 0); return; }
        // back along the same way, from the point he is nearest to
        std::size_t from = 0; float best = 9999.0f;
        for (std::size_t i = 0; i < Way.size(); ++i) if (float const d = c->GetDistance(Way[i]); d < best) { best = d; from = i; }
        std::vector<Position> w; for (std::size_t i = from + 1; i-- > 0;) w.push_back(Way[i]);
        w.push_back(h);
        Ashes::Route::Go(c, w, false, [](Creature* x) { Pose(x, 0); });      // Maxwell puts his weapon down once he is inside again
    };
    go(leonid);
    if (maxwell) maxwell->m_Events.AddEventAtOffset([maxwell, go] { go(maxwell); }, 1900ms);
}
void Watch(Creature* leonid, Creature* maxwell, bool coming)
{
    for (Creature* c : { leonid, maxwell }) if (c) c->SetFacingTo(coming ? Sea : c->GetAngle(Rest[0], Rest[1]));
    if (coming && maxwell) Pose(maxwell, EmoteReady);
}
}
void AddSC_ashes_arrival() { new ashes_arrival(); new ashes_arrival_commands(); }
