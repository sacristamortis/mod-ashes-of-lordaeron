// Ashes of Lordaeron 2.9: world stages. A place is spawned once for each stage in its own phase bits, and each
// player carries the bits of the stages his own quests have reached. Bit 1 (the ordinary world) is never taken away,
// so everything outside the staged places stays exactly as it was.
#include "ScriptMgr.h"
#include "Player.h"
#include "GameObject.h"
#include "Map.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "Opcodes.h"
#include "WorldStage.h"
#include "Chat.h"
#include "CommandScript.h"
#include "UpdateData.h"
#include "UpdateMask.h"
#include <algorithm>
#include <atomic>
#include <iterator>
#include <list>
namespace
{
// Nine phase bits that no spawn on any map and no module of this server uses. A region owns them inside its own
// box only, so the next region can use the same nine again.
constexpr uint32 Bit[] = { 0,
    0x02000000,   // Hillsbrad: before the war                         Alterac: Strahnbrad held by the Syndicate
    0x04000000,   // the farms                                         Strahnbrad free
    0x00400000,   // the orchards                                      the ogres in the old capital
    0x00800000,   // the smithy                                        the old capital empty
    0x01000000,   // the town hall                                     the lone house as it was
    0x08000000,   // the dwarven keep                                  the lone house lived in
    0x80000000,   // the mine taken, only the last townsfolk in it     the camp of the two fires
    0x20000000,   // the mine after the barrels                        the farm by the water
    0x40000000 }; // after the war                                     the night wagon
constexpr uint32 BoxBits = Bit[1] | Bit[2] | Bit[3] | Bit[4] | Bit[5] | Bit[6] | Bit[7] | Bit[8] | Bit[9];

// Bits carried anywhere on the Eastern Kingdoms' map: Dalaran lies across two boxes and is seen from far away.
enum Wide : uint32
{
    AnchorsStand = 1u << 11,   // the first three anchors, until they are broken
    KeganHeld    = 1u << 12,   // Kegan Darkmar as a prisoner like the others
    BoatWaits    = 1u << 14,   // a boat on the shore of Lordamere Lake
    WatchStands  = 1u << 15,   // the archmage on his walk and the guards nearest to the last anchor
    CityStands   = 1u << 19,   // Dalaran under its dome, its people outside it
    CityGone     = 1u << 20,
    CampStands   = 1u << 21,   // the camp above the ruins
    StrahnbradBurned = 1u << 10   // 3.1: Strahnbrad after 98162. No spawn on map 0 uses bit 10 (bit 28 is the hidden phase of silverpine.py: never use it)
};
constexpr uint32 WideBits = AnchorsStand | KeganHeld | BoatWaits | WatchStands | CityStands | CityGone | CampStands | StrahnbradBurned;
constexpr uint32 StageBits = BoxBits | WideBits;

// Hillsbrad Foothills. The box holds the town, the mine, Tarren Mill, Durnholde and Dun Garok.
constexpr float BoxX1 = -1600.0f, BoxX2 = 130.0f, BoxY1 = -1500.0f, BoxY2 = 520.0f;
// Alterac Mountains, from where the other box ends.
constexpr float AltX1 = 130.0f, AltX2 = 1400.0f, AltY1 = -1600.0f, AltY2 = 600.0f;
constexpr uint32 MineQuest = 97144;
// 3.1: the Arathi Highlands, the third box. Stromgarde in its stages: the people of the city alive (1), the Syndicate in
// its quarter (2), ogres and humans at war in the streets (3), the quarter taken (4), the green rain (5), and Blizzard's
// own Or'Kalar for whoever has not joined the Defilers (6).
constexpr float AraX1 = -2500.0f, AraX2 = -400.0f, AraY1 = -3950.0f, AraY2 = -1500.0f;
constexpr uint32 QDraft2 = 98147, QLastOgre = 98163;   // 3.4: the camp's objects
constexpr uint32 QDraft = 98137, QVoice = 98150, QBarracks = 98155, QGreenRain = 98161, QOldSins = 98162, CrPlague = 9601553;
constexpr float StromX = -1680.0f, StromY = -1780.0f, StromIn = 330.0f, StromOut = 400.0f;
// 4.1: the Western Plaguelands, the fourth box. The bits: the Scarlet camp between the farms (1), their posts south of
// Hearthglen (2), the Scourge of Andorhal (3), our road post before the town (4), the Champions on Sorrow Hill (5), their
// plate in the ashes (6), our dead who walk in Andorhal (7), the grain at the silos (8), the banner in the north gate (9).
constexpr uint32 QCamp = 99142, QPosts = 99145, QNames = 99147, QAraj = 105, QGrain = 99149, QHour = 99150;
constexpr uint32 QKnights = 101053, QGateHill = 101057, QBallador = 101066, QPlate = 101067, QRoll = 101068;
constexpr float NorthGateX = 1541.0f, NorthGateY = -1437.8f;
// The burning sky stands over the town and the mine from the orchards until the war is over.
constexpr float SkyX = -560.0f, SkyY = 60.0f, SkyIn = 430.0f, SkyOut = 510.0f;
// The Death Knight starting area's light (1778) laid over the player's own sky. Light 2700 is a record of the shared
// client patch (mod-cornerstone) that reaches every place at nine tenths of its strength and has no colours of its own.
// A client without that record ignores the packet. Light 0 takes the sky away again.
constexpr uint32 SkyWeight = 2700, SkyFire = 1778, SkyFadeIn = 12000, SkyFadeOut = 8000;
// The brightest light record of the client, for the moment the city breaks loose.
constexpr uint32 FlashLight = 893, FlashHold = 450, FlashFade = 2600;
// "Internal Shake Camera w/ rumble sound": the camera of the caster, no damage and no other effect.
constexpr uint32 Quake = 33271;
// The dome is spawned in a phase bit that nobody carries, so the core itself never shows it: it would only do so
// within a few hundred yards. This file sends it to every client that should have it, from as far as a client draws.
constexpr ObjectGuid::LowType DomeSpawn = 9600900;
constexpr uint32 LastAnchor = 9600318;
constexpr float DomeSight = 1600.0f, DomeLost = 1700.0f;
// The city itself, for the few seconds between the break and its going (2.9.2). It is never spawned: this file tells
// the one client about it. Its way is a table of the client (TransportAnimation in patch-X, made by the installer from
// the model's own size): far below the ground at 0, over the crater at once when it starts, then up. The server only
// says where the middle of its underside belongs, and when to start: the way Blizzard's battleground ships wait.
// The client draws a building at its own size whatever an object says, so this is a smaller copy of it (2.9.3, a third).
// It moves as a lift with a stop (2.9.4, the way the director chose): it waits far below the ground and runs its path
// when its state changes. A plain object far below keeps the model loaded.
constexpr uint32 CityDisplay = 9703, CityLift = 9600330, CityThing = 9600332, CityWay = 17000;
constexpr ObjectGuid::LowType CityCounter = 0x00F5E1A0;      // 0 the lift, 1 the copy that keeps the model loaded
constexpr float CityHeight = 110.0f, CityDeep = -1300.0f;    // where its own middle hangs, the height the director chose
constexpr uint32 CityDelay = 150;                            // behind the flash, so that nothing pops up or vanishes in plain sight
constexpr uint32 ShowLoad = 4000, ShowRise = 15900, ShowEnd = 2600;   // the test command: wait, flight, and the old sky again

struct ClientStage : DataMap::Base
{
    uint32 timer = 500, busy = 0, quake = 0, wait = 0, flash = 0;
    bool sky = false;
    bool working = false;   // seen inside the mine with the barrels not yet all set
    bool holding = false;   // all barrels set, the player has not left the mine yet
    bool dome = false;      // the dome is on this client
    bool risen = false;     // the city broke loose in front of this player, the objective is not credited yet
    uint8 city = 0;         // 0 not on this client, 1 waiting out of sight, 2 on its way
    uint32 start = 0, end = 0;   // milliseconds until it starts and until it goes
    uint8 show = 0;         // step of the test command
    uint32 showWait = 0;
};
ClientStage* Of(Player* p) { return p->CustomData.GetDefault<ClientStage>("ashes_world_stage"); }

bool Done(Player* p, uint32 q) { return p->GetQuestRewardStatus(q); }
bool Ready(Player* p, uint32 q) { return p->GetQuestStatus(q) == QUEST_STATUS_COMPLETE; }
bool Held(Player* p, uint32 q) { QuestStatus const s = p->GetQuestStatus(q); return s == QUEST_STATUS_INCOMPLETE || s == QUEST_STATUS_COMPLETE; }
bool Begun(Player* p, uint32 q) { return Held(p, q) || Done(p, q); }
bool Within(Player* p, float x, float y, float r)
{
    float const dx = p->GetPositionX() - x, dy = p->GetPositionY() - y;
    return dx * dx + dy * dy <= r * r;
}
bool InBox(Player* p, float x1, float x2, float y1, float y2)
{
    return p->GetMapId() == 0 && p->GetPositionX() > x1 && p->GetPositionX() < x2
        && p->GetPositionY() > y1 && p->GetPositionY() < y2;
}
bool InHillsbrad(Player* p) { return InBox(p, BoxX1, BoxX2, BoxY1, BoxY2); }
bool InAlterac(Player* p) { return InBox(p, AltX1, AltX2, AltY1, AltY2); }
bool InArathi(Player* p) { return InBox(p, AraX1, AraX2, AraY1, AraY2); }
bool Plagued(Player* p) { return Done(p, QGreenRain) || (Held(p, QGreenRain) && p->GetReqKillOrCastCurrentCount(QGreenRain, int32(CrPlague)) >= 3); }
uint32 ArathiStages(Player* p)
{
    bool const plague = Plagued(p), taken = Done(p, QBarracks);
    uint32 want = 0;
    if (!plague) want |= Bit[1];
    if (!taken) want |= Bit[2];
    if (Done(p, QVoice) && !plague) want |= Bit[3];
    if (taken) want |= Bit[4];
    if (plague) want |= Bit[5];
    if (!Begun(p, QDraft)) want |= Bit[6];
    if (!plague && !Done(p, QVoice)) want |= Bit[7];   // 3.2: Stromgarde before the ogres are turned on it
    if (Begun(p, QDraft2) && !Done(p, QLastOgre)) want |= Bit[9];   // 3.4: the director's camp outside the walls, from 98147 until 98163
    return want;
}
bool InWest(Player* p)
{
    float const x = p->GetPositionX(), y = p->GetPositionY();
    return p->GetMapId() == 0 && ((x > 1180.0f && y < -1050.0f) || (x > 800.0f && y < -1620.0f)) && x < 3000.0f && y > -2700.0f;
}
uint32 WestStages(Player* p, uint32 have)
{
    // Kirsta Deepshadow (6004, 6023, 6025) needs the Crusade's soldiers where Blizzard put them.
    bool const kirsta = Held(p, 6004) || Held(p, 6023);
    uint32 want = 0;
    if (!Done(p, QCamp) || kirsta || Held(p, 6025)) want |= Bit[1];
    if (!Done(p, QPosts) || kirsta || Held(p, QGateHill)) want |= Bit[2];
    // Araj dead, the town is ours for an hour. The Scourge comes back behind the player, not in front of him.
    bool const ours = Done(p, QAraj) && !Done(p, QHour)
        && !(Ready(p, QHour) && ((have & Bit[3]) || !Within(p, NorthGateX, NorthGateY, 170.0f)));
    if (!ours) want |= Bit[3];
    if (Done(p, QNames) && !Done(p, QHour)) want |= Bit[4];
    if (Begun(p, QKnights) && !Done(p, QBallador)) want |= Bit[5];
    if (Held(p, QPlate)) want |= Bit[6];
    if (Done(p, QHour)) want |= Bit[7];
    if (Held(p, QGrain)) want |= Bit[8];
    if (Done(p, QHour) && !Done(p, QRoll)) want |= Bit[9];
    return want;
}
// Inside the galleries, short of either mouth: the lower at (-860, 225), the upper at (-868, 182).
bool InMine(Player* p)
{
    float const x = p->GetPositionX(), y = p->GetPositionY(), z = p->GetPositionZ();
    if (p->GetMapId() != 0 || x < -878.0f || x > -675.0f || y < 12.0f || y > 226.0f || z > 34.0f)
        return false;
    return !(x < -857.0f && y > 130.0f);
}
uint8 HillsbradStage(Player* p, ClientStage* c)
{
    auto done = [p](uint32 q) { return Done(p, q); };
    if (done(550))
        return 9;
    if (done(MineQuest) || (Ready(p, MineQuest) && !c->holding))
        return 8;
    if (done(539) && done(97143))
        return 7;
    if (done(541) && done(547))
        return 6;
    if (done(532) && done(97142))
        return 5;
    if (done(529))
        return 4;
    if (done(528) && done(97140))
        return 3;
    return done(527) ? 2 : 1;
}
// Several places in Alterac change on their own, so a player there carries several bits at once.
uint32 AlteracStages(Player* p, uint32 have)
{
    // 3.4: someone who skipped Alterac finds Strahnbrad as Old Sins (98162) expects it
    bool const free = (Done(p, 97661) && Done(p, 508)) || Held(p, QOldSins);
    uint32 want = Done(p, QOldSins) ? 0 : free ? Bit[2] : Bit[1];   // 3.1: after 98162 neither, the wide bit instead
    // 3.4: the chains are apart, so the trio's first quest (97625, Crushridge Ogres) can come after the ruins are cleared:
    // whoever holds it still finds the ogres
    want |= (Done(p, 97667) && !Held(p, 97625)) ? Bit[4] : Bit[3];
    if (Begun(p, 97625) && !Begun(p, 97662))
        want |= Bit[6];
    else if (!free)
        want |= Bit[5];
    if (Begun(p, 97633) && !(Done(p, 97667) && Begun(p, 521)))
        want |= Bit[7];
    if (Held(p, 97656))
        want |= Bit[8];
    if (Held(p, 97626))
        want |= Bit[9];
    // What has had its time goes when the player has gone, not before his eyes.
    if ((have & Bit[7]) && Within(p, 1025.0f, -463.0f, 90.0f)) want |= Bit[7];
    if ((have & Bit[8]) && Within(p, 1045.0f, -250.0f, 90.0f)) want |= Bit[8];
    if ((have & Bit[9]) && Within(p, 932.0f, -651.0f, 90.0f)) want |= Bit[9];
    return want;
}
uint32 WideStages(Player* p, uint32 have)
{
    bool const gone = Done(p, 97652) || Ready(p, 97652);
    uint32 want = gone ? CityGone : CityStands;
    if (!gone)
    {
        if (!Done(p, 97650) && !Ready(p, 97650))
            want |= AnchorsStand;
        if (!Held(p, 97645))
            want |= KeganHeld;
        if (!Begun(p, 97651))
            want |= WatchStands;
    }
    if (Begun(p, 97641))
        want |= CampStands;
    if (Done(p, QOldSins))
        want |= StrahnbradBurned;
    if (Begun(p, 97647) && (!Done(p, 97654) || ((have & BoatWaits) && Within(p, 664.8f, 111.0f, 60.0f))))
        want |= BoatWaits;
    return want;
}

// The barrels work once the player has left. A player who logs in with the work done finds it done.
void UpdateMine(Player* p, ClientStage* c)
{
    QuestStatus const s = p->GetQuestStatus(MineQuest);
    if (s == QUEST_STATUS_INCOMPLETE)
    {
        c->working = true;
        c->holding = false;
        return;
    }
    if (s == QUEST_STATUS_COMPLETE && c->working)
    {
        c->working = false;
        c->holding = InMine(p);
        if (!c->holding)
            c->quake = 3;
    }
    if (c->holding && !InMine(p))
    {
        c->holding = false;
        c->quake = 3;
    }
    if (s != QUEST_STATUS_COMPLETE)
        c->working = c->holding = false;
}
void UpdateQuake(Player* p, ClientStage* c, uint32 passed)
{
    if (!c->quake)
        return;
    c->wait = c->wait > passed ? c->wait - passed : 0;
    if (c->wait)
        return;
    p->CastSpell(p, Quake, true);
    c->wait = 2500;
    --c->quake;
}
void UpdatePhase(Player* p, ClientStage* c)
{
    if (p->IsGameMaster())   // sees every phase at once; the core sets that mask itself
        return;
    uint32 const have = p->GetPhaseMask();
    uint32 want = 0;
    if (InWest(p))   // before Alterac: Andorhal lies in a corner of that box
        want = WestStages(p, have);
    else if (InHillsbrad(p))
        want = Bit[HillsbradStage(p, c)];
    else if (InAlterac(p))
        want = AlteracStages(p, have);
    else if (InArathi(p))
        want = ArathiStages(p);
    if (p->GetMapId() == 0)
        want |= WideStages(p, have);
    uint32 const next = (have & ~StageBits) | want;
    if (next != have && next)
        p->SetPhaseMask(next, true);
}
void SendLight(Player* p, uint32 light, uint32 fade)
{
    WorldPacket data(SMSG_OVERRIDE_LIGHT, 4 + 4 + 4);
    data << uint32(SkyWeight) << uint32(light) << uint32(fade);
    p->SendDirectMessage(&data);
}
void UpdateSky(Player* p, ClientStage* c, uint32 passed)
{
    c->busy = c->busy > passed ? c->busy - passed : 0;
    if (c->busy || !p->IsAlive())   // one fade at a time, and the spirit world keeps its own light
        return;
    bool want = false;
    if (p->GetMapId() == 0)
    {
        uint8 const stage = HillsbradStage(p, c);
        want = stage >= 3 && stage <= 8 && Within(p, SkyX, SkyY, c->sky ? SkyOut : SkyIn);
        // 3.1: the burning sky over Stromgarde from the day the ogres are turned on the city
        want = want || (Done(p, QVoice) && Within(p, StromX, StromY, c->sky ? StromOut : StromIn));
    }
    if (want == c->sky)
        return;
    uint32 const fade = want ? SkyFadeIn : SkyFadeOut;
    SendLight(p, want ? SkyFire : 0, fade);
    c->sky = want;
    c->busy = fade + 500;
}
void UpdateDome(Player* p, ClientStage* c)
{
    if (p->IsGameMaster())   // a game master sees every phase, so the core handles the dome for him
    {
        c->dome = false;
        return;
    }
    bool const gone = Done(p, 97652) || Ready(p, 97652);
    if (gone)
        c->risen = false;
    bool const want = p->GetMapId() == 0 && !gone && !c->risen
        && Within(p, Ashes::Stage::DalaranX, Ashes::Stage::DalaranY, c->dome ? DomeLost : DomeSight);
    if (want == c->dome)
        return;
    if (p->GetMapId() != 0)   // a client forgets its objects with the map it leaves
    {
        c->dome = false;
        return;
    }
    Map* map = p->GetMap();
    if (!map->IsGridLoaded(Ashes::Stage::DalaranX, Ashes::Stage::DalaranY))
        map->LoadGrid(Ashes::Stage::DalaranX, Ashes::Stage::DalaranY);
    auto const it = map->GetGameObjectBySpawnIdStore().find(DomeSpawn);
    if (it == map->GetGameObjectBySpawnIdStore().end() || !it->second)
        return;
    if (want)
        it->second->SendUpdateToPlayer(p);
    else
        it->second->DestroyForPlayer(p);
    c->dome = want;
}

ObjectGuid CityGuid(uint32 which) { return ObjectGuid(which ? HighGuid::GameObject : HighGuid::Transport, which ? CityThing : 0, ObjectGuid::LowType(CityCounter + which)); }
void SendCity(Player* p, ByteBuffer const& block)
{
    UpdateData update;
    update.AddUpdateBlock(block);
    WorldPacket packet;
    if (update.BuildPacket(packet))
        p->SendDirectMessage(&packet);
}
void TellCity(Player* p, uint32 which, uint32 entry, float z, GOState state, uint32 stop)
{
    bool const lift = which == 0;
    uint32 const bytes = uint32(state) | (uint32(lift ? GAMEOBJECT_TYPE_TRANSPORT : GAMEOBJECT_TYPE_GENERIC) << 8) | (100u << 24);
    ByteBuffer block(200);
    block << uint8(UPDATETYPE_CREATE_OBJECT) << CityGuid(which).WriteAsPacked() << uint8(TYPEID_GAMEOBJECT);
    block << uint16((lift ? UPDATEFLAG_TRANSPORT : 0) | UPDATEFLAG_LOWGUID | UPDATEFLAG_STATIONARY_POSITION | UPDATEFLAG_ROTATION);
    block << float(Ashes::Stage::DalaranX) << float(Ashes::Stage::DalaranY) << float(z) << float(0.0f);
    block << uint32(CityCounter + which);
    if (lift)
        block << uint32(0);   // its clock: nothing of the path behind it
    block << int64(0);

    UpdateMask mask;
    mask.SetCount(GAMEOBJECT_END);
    ByteBuffer values(64);
    auto set = [&](uint32 field, auto value) { mask.SetBit(field); values << value; };   // in the order of the fields
    uint64 const raw = CityGuid(which).GetRawValue();
    set(OBJECT_FIELD_GUID, uint32(raw & 0xFFFFFFFF));
    set(OBJECT_FIELD_GUID + 1, uint32(raw >> 32));
    set(OBJECT_FIELD_TYPE, uint32(TYPEMASK_OBJECT | TYPEMASK_GAMEOBJECT));
    set(OBJECT_FIELD_ENTRY, uint32(entry));
    set(OBJECT_FIELD_SCALE_X, float(1.0f));
    set(GAMEOBJECT_DISPLAYID, uint32(CityDisplay));
    set(GAMEOBJECT_FLAGS, uint32(lift ? GO_FLAG_TRANSPORT | GO_FLAG_NODESPAWN : GO_FLAG_NOT_SELECTABLE | GO_FLAG_NODESPAWN));   // 40 is what Blizzard's lifts have
    set(GAMEOBJECT_PARENTROTATION + 3, float(1.0f));
    set(GAMEOBJECT_DYNAMIC, uint32(lift && state == GO_STATE_READY ? 0xFFFF0000 : 0));   // at rest, at the end of its way back
    set(GAMEOBJECT_LEVEL, uint32(stop));
    set(GAMEOBJECT_BYTES_1, uint32(bytes));
    block << uint8(mask.GetBlockCount());
    mask.AppendToPacket(&block);
    block.append(values);
    SendCity(p, block);
}
void ForgetCity(Player* p, uint32 which)
{
    WorldPacket data(SMSG_DESTROY_OBJECT, 8 + 1);
    data << CityGuid(which) << uint8(0);
    p->SendDirectMessage(&data);
}
void CityWaits(Player* p, ClientStage* c)
{
    if (c->city)
        return;
    c->city = 1;
    TellCity(p, 1, CityThing, CityDeep, GO_STATE_READY, 0);   // the client loads the model, out of sight
    TellCity(p, 0, CityLift, CityHeight, GO_STATE_READY, CityWay);
}
void CityStarts(Player* p, ClientStage* c)
{
    if (c->city != 1)
        return;
    c->city = 2;
    uint32 const bytes = uint32(GO_STATE_ACTIVE) | (uint32(GAMEOBJECT_TYPE_TRANSPORT) << 8) | (100u << 24);
    ByteBuffer block(40);
    block << uint8(UPDATETYPE_VALUES) << CityGuid(0).WriteAsPacked();
    UpdateMask mask;
    mask.SetCount(GAMEOBJECT_END);
    mask.SetBit(GAMEOBJECT_DYNAMIC);
    mask.SetBit(GAMEOBJECT_BYTES_1);
    block << uint8(mask.GetBlockCount());
    mask.AppendToPacket(&block);
    block << uint32(0) << uint32(bytes);
    SendCity(p, block);
}
void CityGoes(Player* p, ClientStage* c)
{
    c->start = c->end = 0;
    if (!c->city)
        return;
    for (uint32 which = 0; which < 2; ++which)
        ForgetCity(p, which);
    c->city = 0;
}
void Flash(Player* p, ClientStage* c)
{
    if (c->sky || c->busy)
        return;
    SendLight(p, FlashLight, 60);
    c->flash = FlashHold;
    c->busy = FlashHold + FlashFade + 500;
}
void UpdateCity(Player* p, ClientStage* c, uint32 passed)
{
    auto due = [passed](uint32& wait)
    {
        if (!wait)
            return false;
        wait = wait > passed ? wait - passed : 0;
        return !wait;
    };
    if (due(c->start))
        CityStarts(p, c);
    if (due(c->end))
        CityGoes(p, c);
    if (c->show && due(c->showWait))
    {
        switch (c->show++)
        {
            case 1: Ashes::Stage::Rise(p); c->showWait = ShowRise; break;
            case 2: Ashes::Stage::Vanish(p); c->showWait = ShowEnd; break;
            default: c->show = 0; Ashes::Stage::Settle(p); break;
        }
    }
}

class ashes_world_stage final : public PlayerScript
{
public:
    ashes_world_stage() : PlayerScript("ashes_world_stage",
        { PLAYERHOOK_ON_SEND_INITIAL_PACKETS_BEFORE_ADD_TO_MAP, PLAYERHOOK_ON_UPDATE }) { }

    // A client forgets its light swaps with the map it leaves. The right phase is set before the world is shown.
    void OnPlayerSendInitialPacketsBeforeAddToMap(Player* p, WorldPacket& /*data*/) override
    {
        ClientStage* c = Of(p);
        c->timer = 500; c->busy = 2000; c->sky = false; c->flash = 0;
        c->quake = c->wait = 0; c->working = c->holding = false;
        c->dome = c->risen = false;
        c->city = c->show = 0; c->start = c->end = c->showWait = 0;
        UpdatePhase(p, c);
    }
    void OnPlayerUpdate(Player* p, uint32 diff) override
    {
        if (!p->IsInWorld())
            return;
        ClientStage* c = Of(p);
        if (c->flash)
        {
            c->flash = c->flash > diff ? c->flash - diff : 0;
            if (!c->flash)
                SendLight(p, 0, FlashFade);
        }
        UpdateCity(p, c, diff);
        if (c->timer > diff)
        {
            c->timer -= diff;
            c->busy = c->busy > diff ? c->busy - diff : 0;
            c->wait = c->wait > diff ? c->wait - diff : 0;
            return;
        }
        c->timer = 500;
        UpdateMine(p, c);
        UpdateQuake(p, c, diff);
        UpdatePhase(p, c);
        UpdateSky(p, c, diff);
        UpdateDome(p, c);
    }
};
}
namespace Ashes::Stage
{
void Rise(Player* p)
{
    ClientStage* c = Of(p);
    c->risen = true;
    UpdateDome(p, c);
    std::list<GameObject*> anchors;
    p->GetGameObjectListWithEntryInGrid(anchors, LastAnchor, 60.0f);
    for (GameObject* go : anchors)
        go->DestroyForPlayer(p);
    Flash(p, c);
    CityWaits(p, c);   // a player whose client already has it keeps it
    c->start = CityDelay;
}
void Ready(Player* p) { CityWaits(p, Of(p)); }
void Vanish(Player* p)
{
    ClientStage* c = Of(p);
    Flash(p, c);
    c->end = CityDelay;
}
void Drop(Player* p)
{
    ClientStage* c = Of(p);
    CityGoes(p, c);
    if (!c->show)
        return;
    c->show = 0;
    c->showWait = 0;
    Settle(p);
}
bool Show(Player* p)
{
    ClientStage* c = Of(p);
    if (c->city || c->show || c->risen || p->GetMapId() != 0 || !Within(p, DalaranX, DalaranY, 700.0f))
        return false;
    CityWaits(p, c);
    c->show = 1;
    c->showWait = ShowLoad;
    return true;
}
void Settle(Player* p)
{
    ClientStage* c = Of(p);
    c->risen = false;
    std::list<GameObject*> anchors;
    p->GetGameObjectListWithEntryInGrid(anchors, LastAnchor, 100.0f);
    for (GameObject* go : anchors)
        if (p->HaveAtClient(go))
            go->SendUpdateToPlayer(p);
}
}
namespace
{
using namespace Acore::ChatCommands;
// ".ashes city [way 1-4] [height]": the city over the crater once more, for the one who asks. Changes no quest.
class ashes_commands final : public CommandScript
{
public:
    ashes_commands() : CommandScript("ashes_commands") { }
    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable ashes = { { "city", HandleCity, SEC_GAMEMASTER, Console::No } };
        static ChatCommandTable root = { { "ashes", ashes } };
        return root;
    }
    static bool HandleCity(ChatHandler* handler)
    {
        if (Ashes::Stage::Show(handler->GetPlayer()))
            handler->SendSysMessage("The city starts in a few seconds.");
        else
            handler->SendSysMessage("Not now. Stand near the crater of Dalaran, and wait until the last run is over.");
        return true;
    }
};
}
void AddSC_ashes_world_stage() { new ashes_world_stage(); new ashes_commands(); }
