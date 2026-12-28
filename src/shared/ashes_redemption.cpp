// Original-era Symbol of Life style recovery. The private actor uses the native
// permanent-feign-death state, NOT a player corpse or a global Resurrection override.
// 2.7.1: the fallen watchman lies in the crypt beneath the Sepulcher from the moment the
// story says he was carried there (The Unburied Watch rewarded) until The Burden We Bear is
// turned in. Brother Malrec, not the innkeeper, gives the instruction down there.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "SpellScript.h"
#include "SpellInfo.h"
#include "Group.h"
#include "Map.h"
#include "PersonalActors.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <list>
#include <map>
#include <mutex>
namespace
{
using namespace Ashes::PersonalActors;
constexpr uint32 Trial=100107, Prior=100103, Carried=101000, Actor=9600213, Symbol=110100, Feign=29266, Malrec=9601300;
// Crypt beneath the Sepulcher (director's .gps, 14 Dec 2026).
constexpr ActorPosition Crypt{Actor,537.5727f,1631.8274f,104.811745f,1.2630806f};
constexpr std::array<uint32,7> Ranks{{7328,10322,10324,20772,20773,48949,48950}};
struct State { ObjectGuid actor; bool restored=false, prompted=false; uint32 recovered=0, weepIn=0, weepStep=0; };
constexpr uint32 Elenora=9601301;
std::map<ObjectGuid,State> active;
std::mutex guard;
bool Knows(Player* p){for(auto rank:Ranks)if(p->HasSpell(rank))return true;return false;}
bool InCrypt(Player* p,float range)
{
    if(!p->IsInWorld() || p->GetMapId()!=0)return false;
    float dx=p->GetPositionX()-Crypt.x, dy=p->GetPositionY()-Crypt.y;
    return dx*dx+dy*dy<=range*range && std::abs(p->GetPositionZ()-Crypt.z)<6.0f;
}
// He is in the crypt while the story has him there.
bool Shown(Player* p)
{
    return p->IsAlive() && p->getRace(true)==RACE_UNDEAD_PLAYER && p->getClass()==CLASS_PALADIN &&
        p->GetQuestRewardStatus(Carried) && !p->GetQuestRewardStatus(Trial) && InCrypt(p,40.0f);
}
bool Ready(Player* p)
{
    return p && Shown(p) && p->GetLevel()>=12 && !p->GetGroup() && !p->IsInCombat() && !p->IsMounted() &&
        InCrypt(p,12.0f) && p->GetQuestRewardStatus(Prior) && Knows(p) &&
        p->GetQuestStatus(Trial)==QUEST_STATUS_INCOMPLETE && !p->GetReqKillOrCastCurrentCount(Trial,Actor);
}
// Elenora (a personal actor of this player) standing in the crypt, if she is there.
Creature* OwnElenora(Player* p)
{
    std::list<Creature*> found;p->GetCreatureListWithEntryInGrid(found,Elenora,30.0f);
    for(Creature* c:found)
        if(c->IsAlive() && c->ToTempSummon() && c->ToTempSummon()->GetSummonerGUID()==p->GetGUID())return c;
    return nullptr;
}
bool Owns(Player* p,Creature* c)
{
    return c && c->GetEntry()==Actor && c->IsAlive() && c->ToTempSummon() &&
        c->ToTempSummon()->GetSummonerGUID()==p->GetGUID() && (p->GetPhaseMask()&c->GetPhaseMask()) &&
        p->IsWithinDistInMap(c,10.0f) && p->IsWithinLOSInMap(c);
}
void Cleanup(Player* p)
{
    std::lock_guard<std::mutex> l(guard); auto it=active.find(p->GetGUID());
    if(it!=active.end()){Remove(p,it->second.actor);active.erase(it);}
}
Creature* Place(Player* p,bool standing)
{
    float z=p->GetMap()->GetHeight(p->GetPhaseMask(),Crypt.x,Crypt.y,Crypt.z+2.0f,true,5.0f);
    if(!std::isfinite(z) || std::abs(z-Crypt.z)>1.5f)z=Crypt.z;
    Creature* c=p->SummonCreature(Actor,Crypt.x,Crypt.y,z,Crypt.o,TEMPSUMMON_MANUAL_DESPAWN,0,nullptr,true);
    if(!c || c->GetMaxHealth()<4){if(c)c->DespawnOrUnsummon();return nullptr;}
    if(standing)c->SetHealth(c->GetMaxHealth()/2);
    else{c->SetHealth(1);c->CastSpell(c,Feign,true);if(!c->HasAura(Feign)){c->DespawnOrUnsummon();return nullptr;}}
    return c;
}
void Tick(Player* p,uint32 diff)
{
    if(p->getRace(true)!=RACE_UNDEAD_PLAYER || p->getClass()!=CLASS_PALADIN)return;
    std::lock_guard<std::mutex> l(guard);auto key=p->GetGUID();auto it=active.find(key);
    if(!Shown(p)){if(it!=active.end()){Remove(p,it->second.actor);active.erase(it);}return;}
    bool done=p->GetReqKillOrCastCurrentCount(Trial,Actor)>0;
    if(it!=active.end()){
        State& s=it->second;Creature* c=Find(p,s.actor);
        if(!c || !c->IsAlive() || (!done && !s.restored && !c->HasAura(Feign))){Remove(p,s.actor);active.erase(it);return;}
        if(s.restored && c->HasAura(Feign)){Remove(p,s.actor);active.erase(it);return;}
        // After he answers, Elenora weeps: one line, two gestures. Missing her only skips it.
        if(s.restored && s.weepStep<3){
            if(s.weepIn>diff)s.weepIn-=diff;
            else if(Creature* e=OwnElenora(p)){
                if(s.weepStep==0){e->HandleEmoteCommand(EMOTE_ONESHOT_CRY);s.weepIn=1800;}
                else if(s.weepStep==1){e->Say("It answered. After the barn I thought it never would again... Forgive me. Give me a moment.",LANG_UNIVERSAL);e->HandleEmoteCommand(EMOTE_ONESHOT_CRY);s.weepIn=3000;}
                else e->HandleEmoteCommand(EMOTE_ONESHOT_CRY);
                ++s.weepStep;
            }else s.weepStep=3;
        }
        if(!s.prompted && Ready(p)){
            if(Creature* m=p->FindNearestCreature(Malrec,20.0f,true)){
                m->Say("He is here. Kneel beside him, use the symbol, and wait for the man himself to answer.",LANG_UNIVERSAL);m->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
                s.prompted=true;
            }
        }
        return;
    }
    Creature* c=Place(p,done);
    if(!c)return;
    active.emplace(key,State{c->GetGUID(),done,false,0,0,done?3u:0u});   // no second weeping after a relog
}
class ashes_redemption_player : public PlayerScript
{
public:
    ashes_redemption_player():PlayerScript("ashes_redemption_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
class spell_ashes_symbol : public SpellScript
{
    PrepareSpellScript(spell_ashes_symbol);
    void Recover(SpellEffIndex eff)
    {
        PreventHitDefaultEffect(eff);
        Player* p=GetCaster()?GetCaster()->ToPlayer():nullptr;Creature* c=GetHitCreature();
        if(!Ready(p) || !Owns(p,c))return;
        std::lock_guard<std::mutex> l(guard);auto it=active.find(p->GetGUID());
        if(it==active.end() || it->second.actor!=c->GetGUID() || it->second.restored || !c->HasAura(Feign))return;
        uint32 before=c->GetHealth();
        // Same state transition used by the pinned original Symbol of Life spell.
        c->RemoveAurasDueToSpell(Feign);
        c->ReplaceAllDynamicFlags(0);
        c->ReplaceAllUnitFlags2(UNIT_FLAG2_NONE);
        c->SetHealth(c->GetMaxHealth()/2);
        if(c->HasAura(Feign) || !c->IsAlive() || c->GetHealth()<=before)return;
        it->second.restored=true;it->second.weepIn=2500;it->second.weepStep=0;
        c->Say("I hear you. Give me a moment. I can stand.",LANG_UNIVERSAL);c->HandleEmoteCommand(EMOTE_ONESHOT_TALK);
        p->KilledMonsterCredit(Actor);
    }
    void Register() override {OnEffectHitTarget += SpellEffectFn(spell_ashes_symbol::Recover,EFFECT_0,SPELL_EFFECT_DUMMY);}
};
}
void AddSC_ashes_redemption(){new ashes_redemption_player();RegisterSpellScript(spell_ashes_symbol);}
