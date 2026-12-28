// Ashes of Lordaeron 2.9.1: quest-driven personal actors, exploration credit and gossip-started scenes.
// Data is generated from the campaign content source into ashes_field_data.h.
#include "ashes_helper.h"
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedGossip.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "QuestDef.h"
#include "TemporarySummon.h"
#include "Map.h"
#include "PersonalActors.h"
#include "WorldStage.h"
#include "Chat.h"
#include "MotionMaster.h"
#include "ScriptedCreature.h"
#include "Mail.h"
#include "DatabaseEnv.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <array>
#include <cmath>
#include <map>
#include <cstring>
#include <list>
#include <set>
#include <mutex>
#include <string>
#include <vector>
namespace Ashes::Arrival      // regions/eastern_plaguelands/ashes_arrival.cpp
{
bool Begin(Player* p);
void WalkOut(Creature* leonid, Creature* maxwell);
void WalkHome(Creature* leonid, Creature* maxwell);
void Watch(Creature* leonid, Creature* maxwell, bool coming);
}
namespace
{
using namespace Ashes::PersonalActors;
// anchor==0: fixed position (map,x,y,z,o) instead of a place relative to an anchor NPC.
struct FieldActor { uint32 entry, anchor; float dist, angle; uint32 needRewarded, untilRewarded, needTaken, healthPct, stand, map; float x, y, z, o; uint32 weapon, hideWhileTaken;
    // 2.8: a second rewarded quest, objectives done but not handed in, a second quest to be away for, a lasting gesture,
    // exact height (no snapping to the ground), and the world stages (phase bits) the actor belongs to.
    uint32 needRewarded2, needComplete, hideWhileTaken2, emote, exact, phase;
    // 2.9: present from the moment a quest is taken (and ever after), gone from the moment another is taken, present only
    // while a quest is taken and its objectives are still open, and: does not leave before the player's eyes.
    uint32 begun, gone, open, linger;
    // 2.9.1: away while a quest's objectives are open; and how he arrives when the story brings him before the player's
    // eyes: StepsOut walks the last yards, any other number is the spell that shows him coming, a few seconds later.
    uint32 shut, enter;
    // 2.9.5: how far off he is already standing there (0: as far as the player can see), the place he walks in from and
    // back to when the story brings him or takes him away before the player's eyes (Points, counted from 1), and a
    // gesture he repeats while he stands.
    float range; uint32 from, beat;
    // 2.9.6: how far he walks about his place while nobody needs him (0: he stands); he stops and turns to a player who comes near.
    float pace;
    // 3.3.1: the lowest player level he is there for (0: any), so a zone's people stand ready for someone who skipped the zone before
    uint32 level; };
struct Point { float x, y, z, o; };
constexpr uint32 StepsOut = 1;
constexpr float SeeFar = 120.0f;  // 3.2: placed before the client's own sight (90-100 yards) reaches them, so nobody appears close up
constexpr float SeeHigh = 45.0f;   // 3.2: hills: the player above or below them still sees them
// A permanent world spawn of `entry` that this player no longer sees once the story has moved it.
// spawn: only this spawn id; delay: milliseconds between the moment the story moves it and its disappearance, or
// WhenAway: it goes once the player has left its side. begun: from the moment a quest is taken, and ever after.
constexpr uint32 WhenAway = 1;
constexpr float AwayFrom = 35.0f;
struct StaticHide { uint32 entry, needRewarded, untilRewarded, needTaken, needComplete, spawn, delay, begun, home;
    // 2.9.5: a second quest handed in, a quest that keeps it while it is in the log, and the only place it goes from
    // (radius 0: wherever it stands).
    uint32 need2, unless, map; float x, y, radius; };
// home: he stays for a player who still has something to do with him there. Works lists every quest on offer that he
// gives or takes at home.
struct HomeWork { uint32 entry, quest; };
struct HealTarget { uint32 entry, quest, credit; };
struct ExplorePoint { uint32 quest, credit, map; float x, y, z, radius; };
// speaker: 0 the host, 1.. the cast, -1 the player, -2 an event of the scene (its number stands in `emote`).
struct SceneLine { int32 speaker; uint32 delay; uint32 emote; char const* text; };
struct SceneDef { uint32 quest, credit, host; char const* option; std::vector<uint32> cast; std::vector<SceneLine> lines; uint32 after; };
// 2.9.5: what happens after a quest is handed in (quest: the one handed in; credit, option and after unused).
// A talk in the gossip window inside a scene: one page after another, the player's answer under each.
struct DialoguePage { uint32 quest, text; char const* answer; };
// A permanent spawn going about its day: steps it walks to, stands at, and what it does there.
struct RoutineStep { float x, y, z, o; uint32 wait, state, stand, beat; };
struct Routine { uint32 spawn, first, count, every, line, lines, gesture; };
// A Paladin quest that has just become available calls the player: a letter, or a courier who finds him (2.9.5).
struct Alert { uint32 quest, kind, sender; char const* subject; char const* body; char const* line; };
// 3.0: a story figure says one line, where he stands, when a player who has taken the quest comes near.
struct Remark { uint32 entry, quest; float range; uint32 emote; char const* line; };
// 3.2: people standing together talk among themselves now and then (entry, or a second entry for the same person)
struct ChatLine { uint32 entry, entry2, emote; char const* text; };
struct Chatter { uint32 begun, until, first, count; };
constexpr uint32 AlertLetter = 1, AlertCourier = 2, AlertOffer = 3 /* 3.2: the courier offers the quest himself, and comes again until it is taken */, Courier = 9600501;
#include "ashes_field_data.h"

bool Taken(Player* p,uint32 q){auto s=p->GetQuestStatus(q);return s==QUEST_STATUS_INCOMPLETE||s==QUEST_STATUS_COMPLETE;}
bool Begun(Player* p,uint32 q){return Taken(p,q)||p->GetQuestRewardStatus(q);}
bool Wanted(Player* p,FieldActor const& f)
{
    if(f.needRewarded && !p->GetQuestRewardStatus(f.needRewarded))return false;
    if(f.untilRewarded && p->GetQuestRewardStatus(f.untilRewarded))return false;
    if(f.needTaken && !Taken(p,f.needTaken))return false;
    if(f.hideWhileTaken && Taken(p,f.hideWhileTaken))return false;
    if(f.needRewarded2 && !p->GetQuestRewardStatus(f.needRewarded2))return false;
    if(f.needComplete && p->GetQuestStatus(f.needComplete)!=QUEST_STATUS_COMPLETE)return false;
    if(f.hideWhileTaken2 && Taken(p,f.hideWhileTaken2))return false;
    if(f.phase && !(p->GetPhaseMask()&f.phase))return false;
    if(f.begun && !Begun(p,f.begun))return false;
    if(f.gone && Begun(p,f.gone))return false;
    if(f.open && p->GetQuestStatus(f.open)!=QUEST_STATUS_INCOMPLETE)return false;
    if(f.level && p->GetLevel()<f.level)return false;
    if(f.shut && p->GetQuestStatus(f.shut)==QUEST_STATUS_INCOMPLETE)return false;
    return true;
}
bool NeededAtHome(Player* p,uint32 entry)
{
    for(HomeWork const& w:Works)
    {
        if(w.entry!=entry || p->GetQuestRewardStatus(w.quest))continue;
        Quest const* q=sObjectMgr->GetQuestTemplate(w.quest);
        if(q && p->GetLevel()>=q->GetMinLevel() && p->SatisfyQuestRace(q,false) && p->SatisfyQuestClass(q,false))return true;
    }
    // An older quest that is no longer offered may still be in somebody's log.
    QuestRelationBounds const ends=sObjectMgr->GetCreatureQuestInvolvedRelationBounds(entry);
    for(auto it=ends.first;it!=ends.second;++it)if(Taken(p,it->second))return true;
    return false;
}
bool Hidden(Player* p,StaticHide const& h)
{
    if(!h.entry)return false;
    if(h.needRewarded && !p->GetQuestRewardStatus(h.needRewarded))return false;
    if(h.untilRewarded && p->GetQuestRewardStatus(h.untilRewarded))return false;
    if(h.needTaken && !Taken(p,h.needTaken))return false;
    if(h.needComplete && p->GetQuestStatus(h.needComplete)!=QUEST_STATUS_COMPLETE)return false;
    if(h.begun && !Begun(p,h.begun))return false;
    if(h.need2 && !p->GetQuestRewardStatus(h.need2))return false;
    if(h.unless && Taken(p,h.unless))return false;
    if(h.home && NeededAtHome(p,h.entry))return false;
    return true;
}
bool InPlace(Creature* c,StaticHide const& h)
{
    return !h.radius || (c->GetMapId()==h.map && c->GetDistance2d(h.x,h.y)<=h.radius);
}
struct PlayerState
{
    std::array<ObjectGuid,std::size(Actors)> actors{};
    std::array<uint32,std::size(Actors)> missed{}, coming{};   // seconds the player has stood there without him, and since he is due
    std::set<ObjectGuid> hidden;   // permanent spawns already removed from this client
    std::array<uint32,std::size(Hides)> held{};   // how long each hide has applied, in milliseconds
    bool fresh=true;                              // first look after login or a teleport: nothing waits
    uint32 poll=0, phase=0;
    // scene
    int32 scene=-1; uint32 next=0, remaining=0;
    ObjectGuid caster;   // holds a spell while he speaks
    bool shaken=false;   // the ground has gone from under this scene: nobody needs to stand where he stood
    uint32 waited=0, alone=0;                     // 5.0.1: time spent waiting for somebody to arrive; seconds beside the host of a scene that begins by itself
    bool talking=false; uint32 page=0;            // a talk in the gossip window holds the scene
    bool wide=false;                              // 5.0.2: this scene fills a whole yard: nobody is lost from sight in it
    bool gaze=false;                              // 5.0.2: they are looking at the sky and do not turn to each other
    std::array<uint32,std::size(Actors)> leaving{}, beats{};   // seconds on the way out; seconds since the last gesture
    std::array<bool,std::size(Remarks)> remarked{};             // 3.0: said once while the player is near
    // 3.2: the exchange being spoken, its next line, and the quiet before the next one
    int32 chat=-1; uint32 chatLine=0, chatWait=25, chatGap=0; std::vector<ObjectGuid> chatWho; std::array<uint32,4> chatLast{{9999,9999,9999,9999}};
    ObjectGuid lastSpeaker;
    // after a quest is handed in
    int32 epi=-1; uint32 epiNext=0, epiRemaining=0; ObjectGuid extra, epiCaster;
    std::array<bool,std::size(Epilogues)> handed{};
    bool known=false;                              // what was already handed in has been looked at once
    uint32 alertWait=15, alertTries=0;              // seconds before the next message; how often the courier could not come
    ObjectGuid courier; uint32 courierAlert=0, courierStep=0, courierTime=0; Position courierFrom;
    uint32 offerWait=0;   // 3.2: ticks before an offering courier comes again
};
std::map<ObjectGuid,PlayerState> states;
std::mutex guard;

Creature* ActorFor(Player* p,PlayerState& s,uint32 entry)
{
    if(s.extra)if(Creature* c=Find(p,s.extra))if(c->GetEntry()==entry)return c;
    for(std::size_t i=0;i<std::size(Actors);++i)
        if(Actors[i].entry==entry)if(Creature* c=Find(p,s.actors[i]))return c;
    // A permanent world NPC may also take part in a scene.
    if(Creature* c=p->FindNearestCreature(entry,s.wide?120.0f:40.0f,true))
        if(!c->ToTempSummon())return c;
    return nullptr;
}
void EndCast(Player* p,PlayerState& s){if(Creature* c=Find(p,s.caster))c->SetUInt32Value(UNIT_NPC_EMOTESTATE,0);s.caster.Clear();}
void WalkTo(Creature* c,float x,float y,float z,float o)
{
    c->SetWalk(true);
    c->GetMotionMaster()->MovePoint(0,x,y,z,FORCED_MOVEMENT_WALK,0.f,o,true,true);
}
void WalkWay(Creature* c,char const* text)
{
    std::vector<Position> way;
    for(char const* t=text;t && *t;)
    {
        float x,y,z,o;
        if(std::sscanf(t,"%f %f %f %f",&x,&y,&z,&o)!=4)break;
        way.emplace_back(x,y,z,o);
        t=std::strchr(t,';');if(t)++t;
    }
    Ashes::Route::Go(c,way,false);
}
// 5.0.1: Blizzard's own people who have walked somewhere in a scene go home when it is over, however it ended.
void SendHome(Player* p,PlayerState& s,SceneDef const& d)
{
    auto home=[](Creature* c)
    {
        if(!c || c->IsSummon() || !c->GetSpawnId() || !c->IsAlive() || c->IsInCombat())return;
        CreatureData const* at=c->GetCreatureData();
        if(!at || at->movementType || c->GetDistance2d(at->posX,at->posY)<1.5f || c->GetDistance2d(at->posX,at->posY)>120.0f)return;
        WalkTo(c,at->posX,at->posY,at->posZ,at->orientation);
    };
    bool walks=false;
    for(SceneLine const& l:d.lines)
    {
        if(l.speaker==-2 && l.emote==28){Ashes::Arrival::WalkHome(ActorFor(p,s,d.host),d.cast.empty()?nullptr:ActorFor(p,s,d.cast[0]));return;}
        if(l.speaker==-2 && l.emote==31 && s.next<d.lines.size())
        {
            // 5.0.3: broken off on the way: everybody begins again from his first place
            for(auto& g:s.actors)if(Creature* c=Find(p,g))if(c->GetEntry()==d.host || std::find(d.cast.begin(),d.cast.end(),c->GetEntry())!=d.cast.end())Remove(p,g);
            return;
        }
        if(l.speaker==-2 && (l.emote==26 || l.emote==27))walks=true;
    }
    if(!walks)return;
    home(ActorFor(p,s,d.host));for(uint32 e:d.cast)home(ActorFor(p,s,e));
}
void StopScene(Player* p,PlayerState& s){if(s.scene>=0)SendHome(p,s,Scenes[s.scene]);s.scene=-1;s.waited=s.alone=0;s.talking=s.gaze=s.wide=false;s.lastSpeaker.Clear();EndCast(p,s);if(s.epi<0)Remove(p,s.extra);if(s.shaken){s.shaken=false;Ashes::Stage::Settle(p);}Ashes::Stage::Drop(p);}
void StopEpilogue(Player* p,PlayerState& s)
{
    s.epi=-1;Remove(p,s.extra);s.lastSpeaker.Clear();
    if(Creature* c=Find(p,s.epiCaster))c->SetUInt32Value(UNIT_NPC_EMOTESTATE,0);
    s.epiCaster.Clear();
}
void ClearActors(Player* p,PlayerState& s){for(auto& g:s.actors)Remove(p,g);StopScene(p,s);StopEpilogue(p,s);Remove(p,s.courier);s.courierStep=0;}
void ClearAll(Player* p,PlayerState& s){ClearActors(p,s);s.hidden.clear();}
// Whoever is in the scene or the aftermath that is running stays until it is over.
bool Held(PlayerState const& s,uint32 entry)
{
    auto in=[entry](SceneDef const& d){return d.host==entry || std::find(d.cast.begin(),d.cast.end(),entry)!=d.cast.end();};
    return (s.epi>=0 && in(Epilogues[s.epi])) || (s.scene>=0 && in(Scenes[s.scene]));
}
bool Place(Player* p,Creature* anchor,FieldActor const& f,Position& out)
{
    static float const tries[]={0.f,0.6f,-0.6f,1.2f,-1.2f};
    for(float t:tries)
    {
        float o=anchor->GetOrientation()+f.angle+t;
        float x=anchor->GetPositionX()+f.dist*std::cos(o), y=anchor->GetPositionY()+f.dist*std::sin(o);
        float z=anchor->GetMap()->GetHeight(p->GetPhaseMask(),x,y,anchor->GetPositionZ()+2.0f,true,5.0f);
        if(!std::isfinite(z) || std::abs(z-anchor->GetPositionZ())>1.5f)continue;
        if(!anchor->IsWithinLOS(x,y,z+1.0f))continue;
        out.Relocate(x,y,z,std::atan2(anchor->GetPositionY()-y,anchor->GetPositionX()-x));
        return true;
    }
    return false;
}
float Ground(Player* p,float x,float y,float z){float g=p->GetMap()->GetHeight(p->GetPhaseMask(),x,y,z+2.0f,true,5.0f);return std::isfinite(g) && std::abs(g-z)<1.5f?g:z;}
bool SameTerms(FieldActor const& a,FieldActor const& b)
{
    return a.needRewarded==b.needRewarded && a.untilRewarded==b.untilRewarded && a.needTaken==b.needTaken && a.hideWhileTaken==b.hideWhileTaken
        && a.needRewarded2==b.needRewarded2 && a.needComplete==b.needComplete && a.hideWhileTaken2==b.hideWhileTaken2 && a.phase==b.phase
        && a.begun==b.begun && a.gone==b.gone && a.open==b.open && a.anchor==b.anchor && a.level==b.level;
}
void UpdateActors(Player* p,PlayerState& s)
{
    std::size_t const n=std::size(Actors);
    std::vector<bool> want(n,false), near(n,false), entrance(n,false);
    std::vector<Creature*> anchors(n,nullptr);
    std::set<uint32> busy;   // entries still standing somewhere: their next place waits until they have gone
    std::map<uint32,std::size_t> placed;   // 3.2: entries placed in this look, and by which line
    for(std::size_t i=0;i<n;++i)
    {
        FieldActor const& f=Actors[i];
        if(f.anchor){anchors[i]=p->FindNearestCreature(f.anchor,60.0f,true);near[i]=anchors[i];want[i]=anchors[i] && Wanted(p,f) && !anchors[i]->IsInCombat();}
        else{
            float const r=f.range>0?f.range:SeeFar;
            float dx=p->GetPositionX()-f.x, dy=p->GetPositionY()-f.y;
            near[i]=p->GetMapId()==f.map && dx*dx+dy*dy<=r*r && std::abs(p->GetPositionZ()-f.z)<(f.range>0?12.0f:SeeHigh);
            want[i]=near[i] && Wanted(p,f);
            if(f.enter || f.from)
            {
                if(!near[i])s.missed[i]=s.coming[i]=0;
                else if(!want[i]){s.missed[i]=std::min<uint32>(s.missed[i]+1,60);s.coming[i]=0;}
                else entrance[i]=s.missed[i]>0;
            }
        }
        Creature* have=Find(p,s.actors[i]);
        if(want[i]){s.leaving[i]=0;continue;}
        if(!have){if(s.actors[i])Remove(p,s.actors[i]);s.leaving[i]=0;continue;}
        if(Held(s,f.entry)){busy.insert(f.entry);continue;}
        float const away=f.range>0?f.range:AwayFrom;
        if(f.linger && near[i] && p->GetDistance2d(have)<away){busy.insert(f.entry);continue;}
        if(f.from && near[i] && have->IsAlive() && s.leaving[i]<25)
        {
            Point const& b=Points[f.from-1];
            if(!s.leaving[i])WalkTo(have,b.x,b.y,Ground(p,b.x,b.y,b.z),b.o);
            ++s.leaving[i];
            if(have->GetDistance2d(b.x,b.y)>1.5f){busy.insert(f.entry);continue;}
        }
        Remove(p,s.actors[i]);s.leaving[i]=0;
    }
    for(std::size_t i=0;i<n;++i)
    {
        FieldActor const& f=Actors[i];
        if(!want[i])continue;
        Creature* have=Find(p,s.actors[i]);
        if(have)
        {
            if(f.beat && have->IsAlive() && !have->isMoving() && ++s.beats[i]>=4+i%3){have->HandleEmoteCommand(f.beat);s.beats[i]=0;}
            continue;
        }
        if(busy.count(f.entry))continue;
        // 3.2: one character goes to one place at a time; a crowd of the same kind, on the same terms, comes all at once
        if(auto pl=placed.find(f.entry);pl!=placed.end() && !SameTerms(Actors[pl->second],f))continue;
        s.actors[i].Clear();
        bool walkIn=entrance[i] && (f.from || f.enter==StepsOut);
        if(entrance[i] && !walkIn && ++s.coming[i]<5)continue;   // on his way
        Position pos;
        if(f.anchor){if(!Place(p,anchors[i],f,pos))continue;}
        else{
            float z=p->GetMap()->GetHeight(p->GetPhaseMask(),f.x,f.y,f.z+2.0f,true,5.0f);
            if(f.exact || !std::isfinite(z) || std::abs(z-f.z)>1.5f)z=f.z;
            pos.Relocate(f.x,f.y,z,f.o);
            if(walkIn && f.from)
            {
                Point const& b=Points[f.from-1];
                pos.Relocate(b.x,b.y,Ground(p,b.x,b.y,b.z),b.o);
            }
            else if(walkIn)
            {
                // He comes from behind his place, so that he ends the walk looking the right way.
                float const bx=f.x-7.0f*std::cos(f.o), by=f.y-7.0f*std::sin(f.o);
                float const bz=p->GetMap()->GetHeight(p->GetPhaseMask(),bx,by,z+4.0f,true,10.0f);
                if(std::isfinite(bz) && std::abs(bz-z)<4.0f)pos.Relocate(bx,by,bz,f.o);else walkIn=false;
            }
        }
        if(Creature* c=p->SummonCreature(f.entry,pos.GetPositionX(),pos.GetPositionY(),pos.GetPositionZ(),pos.GetOrientation(),TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true))
        {
            s.actors[i]=c->GetGUID();placed.emplace(f.entry,i);
            c->SetImmuneToNPC(true);   // a story figure is no part of whatever fight happens around him
            if(f.healthPct && f.healthPct<100)c->SetHealth(std::max<uint32>(1,c->GetMaxHealth()*f.healthPct/100));
            if(f.weapon)c->SetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID,f.weapon);
            if(f.exact)c->SetDisableGravity(true);
            s.missed[i]=s.coming[i]=0;s.beats[i]=i%4;
            if(walkIn)
            {
                // The gesture and the stance wait until he has arrived.
                uint32 const stand=f.stand, emote=f.emote;
                WalkTo(c,f.x,f.y,Ground(p,f.x,f.y,f.z),f.o);
                if(stand || emote)
                    c->m_Events.AddEventAtOffset([c,stand,emote]{if(c->isMoving())return;if(stand)c->SetStandState(stand);if(emote)c->SetUInt32Value(UNIT_NPC_EMOTESTATE,emote);},12s);
            }
            else
            {
                if(f.stand)c->SetStandState(f.stand);
                if(f.emote)c->SetUInt32Value(UNIT_NPC_EMOTESTATE,f.emote);
                if(entrance[i])
                {
                    uint32 const spell=f.enter;
                    c->m_Events.AddEventAtOffset([c,spell]{c->CastSpell(c,spell,true);},300ms);
                }
            }
        }
    }
}
// The core has no per-player visibility hook, so a moved permanent spawn is destroyed on this client only. The
// server keeps it in the client's visible set, so it is not sent again until the player leaves visibility range; when
// it is sent again it is destroyed again on the next poll. When the story brings it back it is sent anew.
void UpdateHides(Player* p,PlayerState& s)
{
    for(std::size_t i=0;i<std::size(Hides);++i)
    {
        if(!Hidden(p,Hides[i]))s.held[i]=0;
        else s.held[i]=s.fresh?3600000:std::min<uint32>(s.held[i]+1000,3600000);
    }
    s.fresh=false;
    std::set<ObjectGuid> seen;
    for(std::size_t i=0;i<std::size(Hides);++i)
    {
        uint32 const entry=Hides[i].entry;
        bool first=entry!=0, any=false;
        for(std::size_t j=0;j<std::size(Hides);++j)
            if(Hides[j].entry==entry){if(j<i)first=false;if(s.held[j]>(Hides[j].delay==WhenAway?0:Hides[j].delay))any=true;}
        if(!first)continue;
        if(!any)
        {
            any=std::any_of(s.hidden.begin(),s.hidden.end(),[entry](ObjectGuid const& g){return g.GetEntry()==entry;});
            if(!any)continue;
        }
        std::list<Creature*> found;p->GetCreatureListWithEntryInGrid(found,entry,150.0f);
        for(Creature* c:found)
        {
            if(c->ToTempSummon() || !p->HaveAtClient(c))continue;   // our own personal actors are never hidden
            bool gone=false;
            for(std::size_t j=0;j<std::size(Hides);++j)
            {
                if(Hides[j].entry!=entry || !s.held[j] || (Hides[j].spawn && Hides[j].spawn!=c->GetSpawnId()) || !InPlace(c,Hides[j]))continue;
                if(Hides[j].delay==WhenAway ? s.held[j]>=3600000 || s.hidden.count(c->GetGUID()) || p->GetDistance2d(c)>AwayFrom : s.held[j]>Hides[j].delay)gone=true;
            }
            if(gone)
            {
                seen.insert(c->GetGUID());
                // Told again on every look: whatever sends this client news of the creature (the core does so for every
                // trainer and vendor in sight when a quest is taken or handed in) cannot bring it back for long.
                s.hidden.insert(c->GetGUID());c->DestroyForPlayer(p);
            }
            else if(s.hidden.erase(c->GetGUID()))
            {
                p->GetObjectVisibilityContainer().UnlinkWorldObjectVisibility(c);
                p->UpdateVisibilityOf(c);
            }
        }
    }
    for(auto it=s.hidden.begin();it!=s.hidden.end();)
        if(!seen.count(*it))it=s.hidden.erase(it);else ++it;
}
void UpdateExplore(Player* p)
{
    for(auto const& e:Explores)
    {
        if(p->GetQuestStatus(e.quest)!=QUEST_STATUS_INCOMPLETE || p->GetMapId()!=e.map)continue;
        if(p->GetReqKillOrCastCurrentCount(e.quest,e.credit))continue;
        float dx=p->GetPositionX()-e.x, dy=p->GetPositionY()-e.y, dz=p->GetPositionZ()-e.z;
        if(dx*dx+dy*dy<=e.radius*e.radius && std::abs(dz)<20.0f)p->KilledMonsterCredit(e.credit);
    }
}
Creature* Speaker(Player* p,PlayerState& s,SceneDef const& d,int32 who)
{
    if(who==0)return ActorFor(p,s,d.host);
    if(who>0 && std::size_t(who)<=d.cast.size())return ActorFor(p,s,d.cast[who-1]);
    return nullptr;
}
// The last of the cast of a scene with an appearance comes only when the scene calls him (event 12).
bool Called(SceneDef const& d,uint32 e)
{
    if(d.cast.empty() || e!=d.cast.back())return false;
    for(SceneLine const& l:d.lines)if(l.speaker==-2 && (l.emote==12 || l.emote==20 || l.emote==23))return true;
    return false;
}
// 4.1.1: a permanent inhabitant of the world who has a part (High Priest Thel'danis): he may be dead or away, and the scene
// goes on without his lines.
bool Guest(uint32 e)
{
    for(FieldActor const& f:Actors)if(f.entry==e)return false;
    return true;
}
bool SceneReady(Player* p,PlayerState& s,SceneDef const& d)
{
    if(p->GetQuestStatus(d.quest)!=QUEST_STATUS_INCOMPLETE || p->GetReqKillOrCastCurrentCount(d.quest,d.credit))return false;
    bool const running=s.scene>=0 && &Scenes[s.scene]==&d;
    if(running && s.shaken)return p->IsAlive() && p->FindNearestCreature(d.host,60.0f,true);
    if(p->IsInCombat())return false;
    if(running)
    {
        // People walk about while it runs: the player only has to stay with them.
        Creature* host=ActorFor(p,s,d.host);
        if(!host || p->GetDistance(host)>(s.wide?120.0f:40.0f))return false;
        for(uint32 e:d.cast)if(!Called(d,e) && !Guest(e) && !ActorFor(p,s,e))return false;
        return true;
    }
    if(d.after && !p->GetReqKillOrCastCurrentCount(d.quest,d.after))return false;
    Creature* host=ActorFor(p,s,d.host);
    if(!host || p->GetDistance(host)>12.0f || (p->GetDistance(host)>6.0f && !p->IsWithinLOSInMap(host)))return false;      // 4.1.1: at arm's length no statue or step is in the way
    for(uint32 e:d.cast)if(!Called(d,e) && !Guest(e) && !ActorFor(p,s,e))return false;
    return true;
}
// A line is spoken aloud. A speaker across the camp is beyond what the server carries, so the player is sent his words.
void Speak(Player* p,Creature* c,std::string const& t)
{
    if(p->GetDistance(c)<22.0f){c->Say(t,LANG_UNIVERSAL);return;}
    WorldPacket data;ChatHandler::BuildChatPacket(data,CHAT_MSG_MONSTER_SAY,LANG_UNIVERSAL,c,p,t);p->SendDirectMessage(&data);
}
// What happens in a scene besides words. All spells here are Blizzard's own: none does damage.
enum SceneEvent : uint32 { EventRumble=1, EventBreak=2, EventFall=3, EventCast=4, EventCityWaits=5, EventCityGoes=6,
    // 2.9.5
    EventPlayerLight=7,   // the player calls the Light: a cast and the glow of Holy Light
    EventPlayerSits=8, EventHostHeals=9 /* the host lays the Light on the first of the cast */, EventDies=10 /* the first of the cast */,
    EventSummon=11 /* the host's hands go up */, EventAppear=12 /* the last of the cast stands beside the host */, EventVanish=13,
    EventTalk=14 /* the gossip window opens on the first page of the scene's talk */, EventWalk=15 /* the host walks to x y z o */,
    EventHome=16 /* the host walks back to his place */, EventPlayerStands=17, EventHandsDown=18,
    EventHostGoes=19 /* 3.2: the host is gone from sight (out of a door, round a corner) */,
    EventComesIn=20 /* 4.1: the last of the cast walks in from one place to another (x y z o, twice) */, EventGoesOut=21 /* and out again */,
    EventPlayerKneels=22 /* 4.1.1: the player kneels until he is told to stand, or walks */,
    EventGetsUp=23 /* 5.0: the first of the cast, who has fallen, gets up as the last of them */, EventBells=24 /* the arrival over Light's Hope */,
    EventTaken=25 /* the host's spell closes on the first of the cast */,
    EventCastWalks=26 /* 5.0.1: the first of the cast walks to x y z o */, EventArrive=27 /* what follows waits until host and cast stand still */,
    // 5.0.2, all three for the arrival over Light's Hope (regions/eastern_plaguelands/ashes_arrival.cpp has the ways)
    EventYard=28 /* host and first of the cast walk out of the chapel into the yard */, EventReady=29 /* both look to the mountains, the first of the cast with his weapon up */,
    EventFollow=30 /* and after it, to Plaguewood */,
    // 5.0.3: ways of several points (x y z o; x y z o; ...), and where they end he stays
    EventHostWay=31, EventLastWay=32 /* the last of the cast */ };
enum SceneSpells : uint32 { SpellRumble=33271, SpellTremor=45849, SpellRubble=30632, SpellBurst=46225, SpellKnockdown=13360, SpellHolyLight=635 };
constexpr uint32 TalkAction=GOSSIP_ACTION_INFO_DEF+500;
DialoguePage const* Page(uint32 quest,uint32 n)
{
    uint32 k=0;
    for(DialoguePage const& d:Dialogues)if(d.quest==quest && d.text){if(k==n)return &d;++k;}
    return nullptr;
}
void ShowPage(Player* p,Creature* c,DialoguePage const& d,uint32 n)
{
    c->SetFacingToObject(p);c->HandleEmoteCommand(n%3==2?EMOTE_ONESHOT_QUESTION:EMOTE_ONESHOT_TALK);   // he talks while the player reads
    ClearGossipMenuFor(p);
    AddGossipItemFor(p,GOSSIP_ICON_CHAT,d.answer,GOSSIP_SENDER_MAIN,TalkAction+n);
    SendGossipMenuFor(p,d.text,c);
}
void RunEvent(Player* p,PlayerState& s,SceneDef const& d,SceneLine const& l,bool after)
{
    Creature* host=Speaker(p,s,d,0);
    Creature* first=d.cast.empty()?nullptr:Speaker(p,s,d,1);
    switch(l.emote)
    {
        case EventRumble:p->CastSpell(p,SpellRumble,true);break;
        case EventBreak:
            s.shaken=true;
            EndCast(p,s);
            if(p->IsMounted())p->Dismount();
            p->SetStandState(UNIT_STAND_STATE_STAND);
            if(host)host->CastSpell(host,SpellBurst,true);
            p->CastSpell(p,SpellTremor,true);p->CastSpell(p,SpellRumble,true);p->CastSpell(p,SpellRubble,true);
            Ashes::Stage::Rise(p);
            p->KnockbackFrom(Ashes::Stage::DalaranX,Ashes::Stage::DalaranY,11.0f,6.5f);
            if(host)host->GetMotionMaster()->MoveKnockbackFrom(Ashes::Stage::DalaranX,Ashes::Stage::DalaranY,10.0f,6.5f);
            break;
        case EventFall:
            p->CastSpell(p,SpellKnockdown,true);
            if(host)host->CastSpell(host,SpellKnockdown,true);
            break;
        case EventCast:   // his hands stay on the spell until the ground goes, or the scene ends
            if(host){host->SetUInt32Value(UNIT_NPC_EMOTESTATE,EMOTE_STATE_SPELL_CHANNEL_DIRECTED);(after?s.epiCaster:s.caster)=host->GetGUID();}
            break;
        case EventCityWaits:Ashes::Stage::Ready(p);break;
        case EventCityGoes:p->CastSpell(p,SpellRumble,true);Ashes::Stage::Vanish(p);break;
        case EventPlayerLight:
            if(p->IsMounted())p->Dismount();
            p->SetStandState(UNIT_STAND_STATE_STAND);
            p->HandleEmoteCommand(EMOTE_ONESHOT_SPELL_CAST_OMNI);
            p->CastSpell(p,SpellHolyLight,true);
            break;
        case EventPlayerSits:if(p->IsMounted())p->Dismount();p->SetStandState(UNIT_STAND_STATE_SIT);break;
        case EventPlayerKneels:if(p->IsMounted())p->Dismount();p->SetStandState(UNIT_STAND_STATE_KNEEL);break;
        case EventPlayerStands:p->SetStandState(UNIT_STAND_STATE_STAND);break;
        case EventHostHeals:
            if(host && first){host->SetFacingToObject(first);host->HandleEmoteCommand(EMOTE_ONESHOT_SPELL_CAST);host->CastSpell(first,SpellHolyLight,true);}
            break;
        case EventDies:
            if(first && first->IsAlive()){first->SetCorpseDelay(3600);first->SetHealth(0);first->setDeathState(DeathState::JustDied);}
            break;
        case EventSummon:
            if(host){host->HandleEmoteCommand(EMOTE_ONESHOT_SPELL_CAST_OMNI);host->SetUInt32Value(UNIT_NPC_EMOTESTATE,EMOTE_STATE_SPELL_CHANNEL_OMNI);(after?s.epiCaster:s.caster)=host->GetGUID();}
            break;
        case EventHandsDown:
            if(Creature* c=Find(p,after?s.epiCaster:s.caster))c->SetUInt32Value(UNIT_NPC_EMOTESTATE,0);
            (after?s.epiCaster:s.caster).Clear();
            break;
        case EventAppear:
            if(host && !d.cast.empty() && !Find(p,s.extra))
            {
                float const o=host->GetOrientation(), x=host->GetPositionX()+3.0f*std::cos(o+0.5f), y=host->GetPositionY()+3.0f*std::sin(o+0.5f);
                float const z=Ground(p,x,y,host->GetPositionZ());
                if(Creature* c=p->SummonCreature(d.cast.back(),x,y,z,std::atan2(host->GetPositionY()-y,host->GetPositionX()-x),TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true))
                    {c->SetImmuneToNPC(true);s.extra=c->GetGUID();}
            }
            break;
        case EventVanish:Remove(p,s.extra);break;
        case EventComesIn:
            if(!d.cast.empty() && l.text && !Find(p,s.extra))
            {
                float a[8];
                if(std::sscanf(l.text,"%f %f %f %f %f %f %f %f",&a[0],&a[1],&a[2],&a[3],&a[4],&a[5],&a[6],&a[7])!=8)break;
                if(Creature* c=p->SummonCreature(d.cast.back(),a[0],a[1],a[2],a[3],TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true))
                    {c->SetImmuneToNPC(true);s.extra=c->GetGUID();WalkTo(c,a[4],a[5],a[6],a[7]);}
            }
            break;
        case EventGoesOut:
            if(Creature* c=Find(p,s.extra))if(l.text)
            {
                float x,y,z,o;
                if(std::sscanf(l.text,"%f %f %f %f",&x,&y,&z,&o)==4)WalkTo(c,x,y,z,o);
            }
            break;
        case EventHostGoes:if(host)host->SetVisible(false);break;
        case EventGetsUp:
            if(!d.cast.empty() && !Find(p,s.extra))
            {
                Creature* old=nullptr;
                for(auto const& g:s.actors)if(Creature* c=Find(p,g))if(c->GetEntry()==d.cast.front()){old=c;break;}
                if(!old)break;
                float const x=old->GetPositionX(), y=old->GetPositionY(), z=old->GetPositionZ(), o=old->GetOrientation();
                old->SetVisible(false);
                if(Creature* c=p->SummonCreature(d.cast.back(),x,y,z,o,TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true))
                    {c->SetImmuneToNPC(true);s.extra=c->GetGUID();if(!old->IsAlive())c->HandleEmoteCommand(449);c->CastSpell(c,SpellHolyLight,true);c->CastSpell(c,SpellBurst,true);}
            }
            break;
        case EventBells:Ashes::Arrival::Begin(p);break;
        case EventCastWalks:
            if(first && l.text){float x,y,z,o;if(std::sscanf(l.text,"%f %f %f %f",&x,&y,&z,&o)==4)WalkTo(first,x,y,Ground(p,x,y,z),o);}
            break;
        case EventYard:s.wide=true;Ashes::Arrival::WalkOut(host,first);break;
        case EventReady:s.gaze=true;Ashes::Arrival::Watch(host,first,true);break;
        case EventFollow:s.gaze=true;Ashes::Arrival::Watch(host,first,false);break;
        case EventHostWay:if(host){host->SetUInt32Value(UNIT_NPC_EMOTESTATE,0);WalkWay(host,l.text);}break;
        case EventLastWay:if(Creature* c=Find(p,s.extra))WalkWay(c,l.text);break;
        case EventTaken:if(first)first->CastSpell(first,SpellBurst,true);break;
        case EventTalk:
            if(!after && host)if(DialoguePage const* pg=Page(d.quest,0)){s.talking=true;s.page=0;ShowPage(p,host,*pg,0);}
            break;
        case EventWalk:
            if(host && l.text)
            {
                float x,y,z,o;
                host->SetUInt32Value(UNIT_NPC_EMOTESTATE,0);   // whatever he was working at waits
                if(std::sscanf(l.text,"%f %f %f %f",&x,&y,&z,&o)==4)WalkTo(host,x,y,Ground(p,x,y,z),o);
            }
            break;
        case EventHome:
            if(host)
                for(std::size_t i=0;i<std::size(Actors);++i)
                    if(s.actors[i]==host->GetGUID())
                    {
                        FieldActor const& f=Actors[i];WalkTo(host,f.x,f.y,Ground(p,f.x,f.y,f.z),f.o);
                        if(f.emote){uint32 const e=f.emote;host->m_Events.AddEventAtOffset([host,e]{if(!host->isMoving())host->SetUInt32Value(UNIT_NPC_EMOTESTATE,e);},9s);}
                        break;
                    }
            break;
        default:break;
    }
}
// 5.0.3: whoever has a place for "objectives done" at the spot where the scene has left him stays there as he is.
void Settle(Player* p,PlayerState& s,SceneDef const& d)
{
    auto stay=[&](Creature* c)
    {
        if(!c || !c->IsAlive())return;
        for(std::size_t j=0;j<std::size(Actors);++j)
        {
            FieldActor const& f=Actors[j];
            if(f.entry!=c->GetEntry() || f.needComplete!=d.quest || !Wanted(p,f) || Find(p,s.actors[j]) || c->GetDistance2d(f.x,f.y)>3.0f)continue;
            for(auto& g:s.actors)if(g==c->GetGUID())g.Clear();
            if(s.extra==c->GetGUID())s.extra.Clear();
            s.actors[j]=c->GetGUID();s.leaving[j]=0;
            c->SetFacingTo(f.o);
            return;
        }
    };
    stay(ActorFor(p,s,d.host));if(s.extra)stay(Find(p,s.extra));
}
constexpr uint32 Shouted=1000;      // 5.0.2: added to the gesture of a line that is shouted
void SayLine(Player* p,PlayerState& s,SceneDef const& d,SceneLine const& l)
{
    if(l.speaker<0){if(l.emote)p->HandleEmoteCommand(l.emote);return;}
    if(Creature* c=Speaker(p,s,d,l.speaker))
    {
        // The others turn to whoever speaks; he turns to the one who spoke before him, or to the player.
        if(!s.gaze)for(int32 w=0;w<=int32(d.cast.size());++w)
            if(Creature* o=Speaker(p,s,d,w))if(o!=c && o->IsAlive() && !o->isMoving())o->SetFacingToObject(c);
        if(!s.gaze && !c->isMoving())
        {
            Creature* before=s.lastSpeaker?Find(p,s.lastSpeaker):nullptr;
            // 3.2: he turns to the player only when he speaks to him by name; otherwise to whoever spoke before him
            if(l.text && std::strstr(l.text,"$n"))c->SetFacingToObject(p);
            else if(before && before!=c && before->IsAlive())c->SetFacingToObject(before);
        }
        s.lastSpeaker=c->GetGUID();
        if(l.text && *l.text)
        {
            std::string t=l.text;
            for(std::size_t n=t.find("$n");n!=std::string::npos;n=t.find("$n",n+p->GetName().size()))t.replace(n,2,p->GetName());
            if(l.emote>=Shouted)c->Yell(t,LANG_UNIVERSAL);else Speak(p,c,t);
        }
        if(l.emote%Shouted)c->HandleEmoteCommand(l.emote%Shouted);
    }
}
void UpdateScene(Player* p,PlayerState& s,uint32 diff)
{
    if(s.scene<0)return;
    SceneDef const& d=Scenes[s.scene];
    if(!SceneReady(p,s,d)){StopScene(p,s);return;}
    if(s.talking)return;
    if(s.remaining>diff){s.remaining-=diff;return;}
    if(s.next>=d.lines.size()){s.shaken=false;EndCast(p,s);p->KilledMonsterCredit(d.credit);SendHome(p,s,d);Settle(p,s,d);s.scene=-1;s.gaze=s.wide=false;return;}
    if(d.lines[s.next].speaker==-2 && d.lines[s.next].emote==EventArrive && s.waited<60)
    {
        bool walking=false;
        if(Creature* c=ActorFor(p,s,d.host))walking=c->isMoving() || Ashes::Route::Busy(c);
        for(uint32 e:d.cast)if(Creature* c=ActorFor(p,s,e))if(c->isMoving() || Ashes::Route::Busy(c))walking=true;
        if(walking){++s.waited;s.remaining=1000;return;}
    }
    SceneLine const& l=d.lines[s.next++];
    s.remaining=l.delay;
    if(l.speaker==-2){RunEvent(p,s,d,l,false);return;}
    SayLine(p,s,d,l);
}
// 5.0.1: some scenes need nobody to ask for them: they begin when the player has stood beside the host for a few seconds.
void WatchAutoScenes(Player* p,PlayerState& s)
{
    if(s.scene>=0 || s.epi>=0){s.alone=0;return;}
    for(std::size_t i=0;i<std::size(Scenes);++i)
    {
        if(std::find(std::begin(AutoScenes),std::end(AutoScenes),Scenes[i].quest)==std::end(AutoScenes) || !SceneReady(p,s,Scenes[i]))continue;
        Creature* host=ActorFor(p,s,Scenes[i].host);
        if(!host || p->GetDistance(host)>9.0f || host->isMoving() || Ashes::Route::Busy(host))continue;
        if(++s.alone<4)return;
        s.alone=0;s.scene=int32(i);s.next=0;s.waited=0;s.remaining=500;s.shaken=false;s.talking=false;
        return;
    }
    s.alone=0;
}
// After a quest is handed in. It starts only for a player who is still with the one who took it.
void WatchEpilogues(Player* p,PlayerState& s)
{
    for(std::size_t i=0;i<std::size(Epilogues);++i)
    {
        bool const now=p->GetQuestRewardStatus(Epilogues[i].quest);
        if(!s.known || !now || s.handed[i]){s.handed[i]=now;continue;}
        s.handed[i]=true;
        if(s.epi>=0 || !p->IsAlive())continue;
        Creature* host=ActorFor(p,s,Epilogues[i].host);
        if(!host || p->GetDistance(host)>25.0f)continue;
        s.epi=int32(i);s.epiNext=0;s.epiRemaining=900;
    }
    s.known=true;
}
void UpdateEpilogue(Player* p,PlayerState& s,uint32 diff)
{
    if(s.epi<0)return;
    SceneDef const& d=Epilogues[s.epi];
    Creature* host=ActorFor(p,s,d.host);
    if(!p->IsAlive() || !host || p->GetDistance(host)>60.0f){StopEpilogue(p,s);return;}
    if(s.epiRemaining>diff){s.epiRemaining-=diff;return;}
    if(s.epiNext>=d.lines.size()){StopEpilogue(p,s);return;}
    SceneLine const& l=d.lines[s.epiNext++];
    s.epiRemaining=l.delay;
    if(l.speaker==-2){RunEvent(p,s,d,l,true);return;}
    SayLine(p,s,d,l);
}
std::string Named(Player* p,char const* text)
{
    std::string t=text?text:"";
    for(std::size_t n=t.find("$n");n!=std::string::npos;n=t.find("$n",n+p->GetName().size()))t.replace(n,2,p->GetName());
    return t;
}
void SendLetter(Player* p,Alert const& a)
{
    CharacterDatabaseTransaction trans=CharacterDatabase.BeginTransaction();
    MailDraft(a.subject,Named(p,a.body)).SendMailTo(trans,MailReceiver(p),MailSender(MAIL_CREATURE,a.sender),MAIL_CHECK_MASK_NONE);
    CharacterDatabase.CommitTransaction(trans);
}
bool CourierCan(Player* p)
{
    return p->IsAlive() && !p->IsInCombat() && !p->GetMap()->Instanceable() && !p->IsInFlight() && !p->IsInWater() && !p->IsFlying() && !p->GetTransport();
}
bool SendCourier(Player* p,PlayerState& s,uint32 alert)
{
    float const o=p->GetOrientation()+float(M_PI)*0.8f;
    float const x=p->GetPositionX()+11.0f*std::cos(o), y=p->GetPositionY()+11.0f*std::sin(o);
    float const z=p->GetMap()->GetHeight(p->GetPhaseMask(),x,y,p->GetPositionZ()+3.0f,true,8.0f);
    if(!std::isfinite(z) || std::abs(z-p->GetPositionZ())>4.0f || !p->IsWithinLOS(x,y,z+1.0f))return false;
    Creature* c=p->SummonCreature(Courier,x,y,z,std::atan2(p->GetPositionY()-y,p->GetPositionX()-x),TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true);
    if(!c)return false;
    c->SetImmuneToNPC(true);c->SetWalk(false);
    c->GetMotionMaster()->MovePoint(0,p->GetPositionX()-2.0f*std::cos(o),p->GetPositionY()-2.0f*std::sin(o),p->GetPositionZ(),FORCED_MOVEMENT_RUN,0.f,0.f,true,true);
    s.courier=c->GetGUID();s.courierAlert=alert;s.courierStep=1;s.courierTime=0;s.courierFrom.Relocate(x,y,z);
    return true;
}
void UpdateCourier(Player* p,PlayerState& s)
{
    if(!s.courierStep)return;
    Creature* c=Find(p,s.courier);
    if(!c){s.courier.Clear();s.courierStep=0;return;}
    ++s.courierTime;
    switch(s.courierStep)
    {
        case 1:
            if(p->GetDistance(c)>4.0f && s.courierTime<15)
            {
                if(!c->isMoving())c->GetMotionMaster()->MovePoint(0,p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),FORCED_MOVEMENT_RUN,0.f,0.f,true,true);
                break;
            }
            c->StopMoving();c->SetFacingToObject(p);
            Speak(p,c,Named(p,Alerts[s.courierAlert].line));c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
            if(Alerts[s.courierAlert].kind==AlertOffer)
                if(Quest const* q=sObjectMgr->GetQuestTemplate(Alerts[s.courierAlert].quest))p->PlayerTalkClass->SendQuestGiverQuestDetails(q,c->GetGUID(),true);
            s.courierStep=2;s.courierTime=0;
            break;
        case 2:
            if(s.courierTime==5)c->HandleEmoteCommand(EMOTE_ONESHOT_BOW);
            if(Alerts[s.courierAlert].kind==AlertOffer && s.courierTime<40)   // he waits while the player reads, and goes once it is taken
            {
                QuestStatus const st=p->GetQuestStatus(Alerts[s.courierAlert].quest);
                if(st==QUEST_STATUS_NONE && p->GetDistance(c)<25.0f)break;
            }
            if(s.courierTime<7)break;
            c->SetWalk(false);
            c->GetMotionMaster()->MovePoint(0,s.courierFrom.GetPositionX(),s.courierFrom.GetPositionY(),s.courierFrom.GetPositionZ(),FORCED_MOVEMENT_RUN,0.f,0.f,true,true);
            s.courierStep=3;s.courierTime=0;
            break;
        default:
            if(s.courierTime>=6){Remove(p,s.courier);s.courierStep=0;}
            break;
    }
}
void WatchRemarks(Player* p,PlayerState& s)
{
    for(std::size_t i=0;i<std::size(Remarks);++i)
    {
        Remark const& r=Remarks[i];
        if(!r.entry)continue;
        QuestStatus const q=p->GetQuestStatus(r.quest);
        Creature* c=(q==QUEST_STATUS_INCOMPLETE || q==QUEST_STATUS_COMPLETE)?ActorFor(p,s,r.entry):nullptr;
        if(!c || !c->IsAlive()){s.remarked[i]=false;continue;}
        float const d=p->GetDistance(c);
        if(d>r.range+15.0f){s.remarked[i]=false;continue;}     // he may say it again once the player has gone and come back
        if(s.remarked[i] || d>r.range || !p->IsWithinLOSInMap(c))continue;
        s.remarked[i]=true;
        Speak(p,c,Named(p,r.line));
        c->HandleEmoteCommand(r.emote?r.emote:uint32(EMOTE_ONESHOT_TALK));   // he says it where he stands; he does not turn
    }
}
constexpr float ChatReach=16.5f;      // 5.0.2: people further apart than this do not talk to each other
Creature* ChatSpeaker(Player* p,PlayerState const& s,ChatLine const& l)
{
    auto fit=[&](uint32 e)
    {
        Creature* c=e?p->FindNearestCreature(e,32.0f,true):nullptr;
        return c && c->IsVisible() && !c->IsInCombat() && !c->isMoving() && !s.hidden.count(c->GetGUID())?c:nullptr;
    };
    Creature* c=fit(l.entry);
    return c?c:fit(l.entry2);
}
// Blizzard's own people look again where they looked before, once they have finished.
void ChatOver(Player* p,PlayerState& s)
{
    for(ObjectGuid const& g:s.chatWho)
        if(Creature* c=Find(p,g))if(!c->IsSummon() && c->GetSpawnId() && !c->isMoving() && !c->IsInCombat())if(CreatureData const* at=c->GetCreatureData())if(!at->movementType)c->SetFacingTo(at->orientation);
    s.chat=-1;s.chatWait=urand(50,110);s.chatWho.clear();
}
void WatchChatter(Player* p,PlayerState& s)
{
    if(!Chatters[0].count)return;
    if(s.chat>=0)
    {
        if(s.chatGap){--s.chatGap;return;}
        Chatter const& g=Chatters[s.chat];
        if(s.chatLine>=g.count || !p->IsAlive()){ChatOver(p,s);return;}
        ChatLine const& l=ChatLines[g.first+s.chatLine];
        Creature* c=ChatSpeaker(p,s,l);
        if(!c){ChatOver(p,s);return;}
        if(s.chatLine>0)if(Creature* before=Find(p,s.chatWho.back()))if(before!=c){c->SetFacingToObject(before);before->SetFacingToObject(c);}
        Speak(p,c,l.text);c->HandleEmoteCommand(l.emote?l.emote:uint32(EMOTE_ONESHOT_TALK));
        s.chatWho.push_back(c->GetGUID());++s.chatLine;
        s.chatGap=2+uint32(std::strlen(l.text)/40);   // time to read it
        return;
    }
    if(s.chatWait){--s.chatWait;return;}
    s.chatWait=8;   // look again soon if nobody is about
    if(p->IsInCombat() || !p->IsAlive() || s.scene>=0 || s.epi>=0 || s.talking)return;
    std::vector<uint32> can;
    for(uint32 i=0;i<std::size(Chatters);++i)
    {
        Chatter const& g=Chatters[i];
        if(!g.count || std::find(s.chatLast.begin(),s.chatLast.end(),i)!=s.chatLast.end())continue;
        if(g.begun){QuestStatus const q=p->GetQuestStatus(g.begun);if(q==QUEST_STATUS_NONE && !p->GetQuestRewardStatus(g.begun))continue;}
        if(g.until && p->GetQuestRewardStatus(g.until))continue;
        bool all=true;
        Creature* before=nullptr;
        for(uint32 k=0;k<g.count && all;++k)
        {
            Creature* c=ChatSpeaker(p,s,ChatLines[g.first+k]);
            all=c && (!before || before==c || before->GetDistance2d(c)<ChatReach);
            if(c)before=c;
        }
        if(all)can.push_back(i);
    }
    if(can.empty())return;
    uint32 const pick=can[urand(0,uint32(can.size())-1)];
    std::rotate(s.chatLast.rbegin(),s.chatLast.rbegin()+1,s.chatLast.rend());s.chatLast[0]=pick;
    s.chat=int32(pick);s.chatLine=0;s.chatGap=0;s.chatWho.clear();
}
// 5.0.1: which quests have been announced is kept with the character, so nobody hears of one twice, and nobody misses one that
// was already open when he logged in. The core's own table for the settings of modules holds it.
std::map<ObjectGuid,std::set<uint32>> announced;
std::set<uint32>& Announced(Player* p)
{
    auto it=announced.find(p->GetGUID());
    if(it!=announced.end())return it->second;
    std::set<uint32>& known=announced[p->GetGUID()];
    if(QueryResult r=CharacterDatabase.Query("SELECT data FROM character_settings WHERE guid = {} AND source = 'ashes-messengers'",p->GetGUID().GetCounter()))
    {
        std::string const all=r->Fetch()[0].Get<std::string>();
        char const* t=all.c_str();char* end=nullptr;
        for(;;){unsigned long const n=std::strtoul(t,&end,10);if(end==t)break;known.insert(uint32(n));t=end;}
    }
    return known;
}
void Announce(Player* p,std::set<uint32>& known,uint32 quest)
{
    known.insert(quest);
    std::string all;for(uint32 q:known){if(!all.empty())all+=' ';all+=std::to_string(q);}
    CharacterDatabase.Execute("REPLACE INTO character_settings (guid, source, data) VALUES ({}, 'ashes-messengers', '{}')",p->GetGUID().GetCounter(),all);
}
bool Offers(uint32 entry,uint32 quest)
{
    QuestRelationBounds const own=sObjectMgr->GetCreatureQuestRelationBounds(entry);
    for(auto it=own.first;it!=own.second;++it)if(it->second==quest)return true;
    return false;
}
void WatchAlerts(Player* p,PlayerState& s)
{
    if(s.offerWait)--s.offerWait;      // 5.0.2: once a second, not once for every quest that has a courier
    for(std::size_t i=0;i<std::size(Alerts);++i)
    {
        Alert const& a=Alerts[i];
        if(!a.quest || a.kind!=AlertOffer)continue;
        Quest const* q=sObjectMgr->GetQuestTemplate(a.quest);
        // 3.2: no letter: he comes to the player wherever he is, and again later if the quest was left
        if(!q || s.offerWait || !p->CanTakeQuest(q,false) || s.courierStep || !CourierCan(p))continue;
        if(p->FindNearestCreature(a.sender,30.0f,true) && Offers(a.sender,a.quest))continue;      // 5.0.2: he can offer it himself
        if(SendCourier(p,s,uint32(i)))s.offerWait=300;
    }
    if(s.alertWait){--s.alertWait;return;}
    std::set<uint32>& known=Announced(p);
    for(std::size_t i=0;i<std::size(Alerts);++i)
    {
        Alert const& a=Alerts[i];
        if(!a.quest || a.kind==AlertOffer || known.count(a.quest))continue;
        Quest const* q=sObjectMgr->GetQuestTemplate(a.quest);
        if(!q || !p->CanTakeQuest(q,false))continue;
        // The way into a region: only for the Forsaken, and not for somebody who has long outgrown it.
        bool const everybody=!q->GetRequiredClasses() && q->GetMinLevel()<50;
        if(p->FindNearestCreature(a.sender,30.0f,true) || (everybody && (p->getRace()!=RACE_UNDEAD_PLAYER || p->GetLevel()>q->GetMinLevel()+8))){Announce(p,known,a.quest);continue;}
        if(a.kind==AlertCourier && s.alertTries<60)
        {
            if(s.courierStep || !CourierCan(p) || !SendCourier(p,s,uint32(i))){++s.alertTries;return;}      // he tries for a minute
        }
        else SendLetter(p,a);
        s.alertTries=0;s.alertWait=45;Announce(p,known,a.quest);
        return;      // one after the other
    }
}
class ashes_field_player : public PlayerScript
{
public:
    ashes_field_player():PlayerScript("ashes_field_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override
    {
        if(!p->IsInWorld())return;
        std::lock_guard<std::mutex> l(guard);
        PlayerState& s=states[p->GetGUID()];
        // A new stage does not send the story's own figures away: they follow the player, and the next look decides.
        if(s.phase!=p->GetPhaseMask())
        {
            s.phase=p->GetPhaseMask();s.poll=0;
            for(auto const& g:s.actors)if(Creature* c=Find(p,g))if(s.phase)c->SetPhaseMask(s.phase,true);
            if(Creature* c=Find(p,s.extra))if(s.phase)c->SetPhaseMask(s.phase,true);
        }
        WatchEpilogues(p,s);
        UpdateScene(p,s,diff);
        UpdateEpilogue(p,s,diff);
        if(s.poll>diff){s.poll-=diff;return;}
        s.poll=1000;
        if(!p->IsAlive()){ClearAll(p,s);return;}
        UpdateHides(p,s);UpdateActors(p,s);UpdateExplore(p);WatchAlerts(p,s);WatchAutoScenes(p,s);WatchRemarks(p,s);WatchChatter(p,s);UpdateCourier(p,s);
    }
    void OnPlayerBeforeLogout(Player* p) override
    {
        std::lock_guard<std::mutex> l(guard);auto it=states.find(p->GetGUID());
        if(it!=states.end()){ClearAll(p,it->second);states.erase(it);}
        announced.erase(p->GetGUID());
    }
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override
    {
        std::lock_guard<std::mutex> l(guard);auto it=states.find(p->GetGUID());
        if(it!=states.end()){ClearAll(p,it->second);states.erase(it);}
        return true;
    }
};
class ashes_scene_host : public CreatureScript
{
public:
    ashes_scene_host(char const* name="ashes_scene_host"):CreatureScript(name){}
    bool OnGossipHello(Player* p,Creature* c) override
    {
        std::lock_guard<std::mutex> l(guard);PlayerState& s=states[p->GetGUID()];
        // In the middle of a talk he takes it up where it was left.
        if(s.scene>=0 && s.talking && Scenes[s.scene].host==c->GetEntry())
            if(DialoguePage const* pg=Page(Scenes[s.scene].quest,s.page)){ShowPage(p,c,*pg,s.page);return true;}
        // Native menu first (quests, greeting, trainer/vendor options), then the scene option.
        p->PrepareGossipMenu(c,c->GetCreatureTemplate()->GossipMenuId,true);
        for(std::size_t i=0;i<std::size(Scenes);++i)
            if(Scenes[i].host==c->GetEntry() && s.scene<0 && SceneReady(p,s,Scenes[i]))
                AddGossipItemFor(p,GOSSIP_ICON_CHAT,Scenes[i].option,GOSSIP_SENDER_MAIN,GOSSIP_ACTION_INFO_DEF+uint32(i));
        p->SendPreparedGossip(c);
        return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override
    {
        if(sender==GOSSIP_SENDER_MAIN && action>=TalkAction && action<TalkAction+100)
        {
            std::lock_guard<std::mutex> l(guard);PlayerState& s=states[p->GetGUID()];
            if(s.scene<0 || !s.talking || Scenes[s.scene].host!=c->GetEntry() || action-TalkAction!=s.page){CloseGossipMenuFor(p);return true;}
            if(DialoguePage const* pg=Page(Scenes[s.scene].quest,s.page+1)){++s.page;ShowPage(p,c,*pg,s.page);return true;}
            CloseGossipMenuFor(p);s.talking=false;s.remaining=1200;
            return true;
        }
        // Options that are not ours (trainer, vendor, native gossip) go back to the core.
        if(sender!=GOSSIP_SENDER_MAIN || action<GOSSIP_ACTION_INFO_DEF || action-GOSSIP_ACTION_INFO_DEF>=std::size(Scenes))return false;
        CloseGossipMenuFor(p);
        std::size_t i=action-GOSSIP_ACTION_INFO_DEF;
        if(Scenes[i].host!=c->GetEntry())return true;
        std::lock_guard<std::mutex> l(guard);PlayerState& s=states[p->GetGUID()];
        if(s.scene>=0 || !SceneReady(p,s,Scenes[i]))return true;
        s.scene=int32(i);s.next=0;s.waited=0;s.remaining=500;s.shaken=false;s.talking=false;
        return true;
    }
};
}
namespace {
// A permanent spawn going about its day (2.9.5). It walks from step to step, holds a stance or a working pose at
// each, may repeat a gesture there, and now and then says one of its lines. A fight interrupts it; it starts over.
class ashes_routine : public CreatureScript
{
public:
    ashes_routine():CreatureScript("ashes_routine"){}
    struct AI : ScriptedAI
    {
        static constexpr uint32 StepMove=0xA5A5;
        Routine const* r=nullptr;
        uint32 step=0, timer=0, beat=0, talk=0;
        bool moving=false, started=false;
        AI(Creature* c):ScriptedAI(c)
        {
            for(Routine const& x:Routines)if(x.spawn && x.spawn==c->GetSpawnId())r=&x;
            if(r && r->lines)talk=urand(4000,std::max<uint32>(5000,r->every));
        }
        RoutineStep const& Step()const{return Steps[r->first+step];}
        void Rest(){me->SetUInt32Value(UNIT_NPC_EMOTESTATE,0);if(me->getStandState()!=UNIT_STAND_STATE_STAND)me->SetStandState(UNIT_STAND_STATE_STAND);}
        void Arrive()
        {
            RoutineStep const& s=Step();
            moving=false;me->SetFacingTo(s.o);
            if(s.state)me->SetUInt32Value(UNIT_NPC_EMOTESTATE,s.state);
            if(s.stand)me->SetStandState(s.stand);
            timer=std::max<uint32>(s.wait,1000);beat=1200;
        }
        void Next()
        {
            Rest();
            step=(step+1)%r->count;
            RoutineStep const& s=Step();
            if(me->GetDistance(s.x,s.y,s.z)<0.6f){Arrive();return;}
            moving=true;me->SetWalk(true);
            me->GetMotionMaster()->MovePoint(StepMove,s.x,s.y,s.z,FORCED_MOVEMENT_WALK,0.f,s.o,true,true);
        }
        void Reset() override {started=false;moving=false;}
        void JustEngagedWith(Unit*) override {Rest();moving=false;}
        void MovementInform(uint32 type,uint32 id) override {if(r && type==POINT_MOTION_TYPE && id==StepMove && moving)Arrive();}
        void UpdateAI(uint32 diff) override
        {
            if(UpdateVictim()){DoMeleeAttackIfReady();return;}
            if(!r || me->IsInEvadeMode())return;
            if(!started){started=true;step=r->count-1;Next();}
            if(r->lines)
            {
                if(talk<=diff)
                {
                    me->Say(RoutineLines[r->line+urand(0,r->lines-1)],LANG_UNIVERSAL);
                    if(r->gesture)me->HandleEmoteCommand(r->gesture);
                    talk=r->every+urand(0,r->every/2);
                }
                else talk-=diff;
            }
            if(moving)return;
            if(timer<=diff){Next();return;}
            timer-=diff;
            if(Step().beat)
            {
                if(beat<=diff){me->HandleEmoteCommand(Step().beat);beat=2400;}
                else beat-=diff;
            }
        }
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
namespace {
class ashes_heal_target : public CreatureScript
{
public:
    ashes_heal_target():CreatureScript("ashes_heal_target"){}
    struct AI : ScriptedAI
    {
        AI(Creature* c):ScriptedAI(c){}
        bool done=false;
        void HealReceived(Unit* healer,uint32& amount) override
        {
            Player* p=healer?healer->ToPlayer():nullptr;
            if(done || !p || !amount)return;
            TempSummon* ts=me->ToTempSummon();
            if(!ts || ts->GetSummonerGUID()!=p->GetGUID())return;
            for(auto const& h:Heals)
                if(h.entry==me->GetEntry() && p->GetQuestStatus(h.quest)==QUEST_STATUS_INCOMPLETE)
                {
                    done=true;p->KilledMonsterCredit(h.credit);
                    if(me->getStandState()!=UNIT_STAND_STATE_STAND)me->SetStandState(UNIT_STAND_STATE_STAND);
                    break;
                }
        }
        void UpdateAI(uint32) override {}
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
namespace {
// 4.1.1: one who has something to tell and has to keep the dead off while he does. He fights what comes near his place,
// goes back to it, and leaves off looking for more as long as the player stands with him.
class ashes_scene_fighter : public ashes_scene_host
{
public:
    ashes_scene_fighter():ashes_scene_host("ashes_scene_fighter"){}
    struct AI : public Ashes::Helper::AI
    {
        AI(Creature* c):Ashes::Helper::AI(c){}
        Position place; bool placed=false;
        void Idle(uint32 diff) override
        {
            if(look>diff){look-=diff;return;}
            look=1200;
            if(!placed){placed=true;place=me->GetPosition();}
            if(me->IsImmuneToNPC())me->SetImmuneToNPC(false);
            Player* p=Ashes::Helper::Master(me);
            // 5.0.2: whoever is his enemy, wherever he stands. While the player listens to him he only deals with what comes close,
            // unless one of the two is already being attacked.
            bool const listens=p && p->GetDistance(me)<=7.0f && !p->IsInCombat() && !me->IsInCombat();
            if(Creature* foe=Ashes::Helper::NearestFoe(me,listens?10.0f:24.0f))
                if(foe->GetDistance2d(place.GetPositionX(),place.GetPositionY())<26.0f){Ashes::Helper::Engage(me,foe);return;}
            if(me->isMoving())return;
            if(me->GetDistance2d(place.GetPositionX(),place.GetPositionY())>1.5f)
                me->GetMotionMaster()->MovePoint(0,place.GetPositionX(),place.GetPositionY(),place.GetPositionZ(),FORCED_MOVEMENT_WALK,0.f,place.GetOrientation(),true,true);
        }
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
void AddSC_ashes_field(){new ashes_scene_fighter();new ashes_field_player();new ashes_scene_host();new ashes_heal_target();new ashes_routine();}
