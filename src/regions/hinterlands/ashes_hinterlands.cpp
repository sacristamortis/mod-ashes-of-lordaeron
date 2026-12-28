// Staging only. Native compilation and actual gameplay checks are central gates.
#include "ScriptMgr.h"
#include "Player.h"
#include "Creature.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellInfo.h"
#include "../../shared/PersonalActors.h"
#include <array>
#include <cmath>
#include <map>
#include <mutex>
#include <algorithm>
#include <iterator>

namespace
{
using namespace Ashes::PersonalActors;
struct Anchor { uint32 entry; float x,y,z,radius,ztol; };
#include "hi_anchors.h"
constexpr uint32 Rane=9600600, Quinn=9600601, Erland=9600602, Mordren=9600608, Patient=9600609;
constexpr uint32 SpeakFirst=98625, Survey=98626, SpeakLast=98627, Research=98630, OrderFirst=100500, Heal=100501, OrderLast=100502;
constexpr uint32 AllQuests[]={SpeakFirst,Survey,SpeakLast,Research,OrderFirst,Heal,OrderLast};
struct Objective { uint32 quest,entry; };
constexpr Objective ActorObjectives[]={{SpeakFirst,Rane},{SpeakFirst,Quinn},{SpeakFirst,Erland}, {Survey,9600603},{Survey,9600604},{Survey,9600605}, {SpeakLast,Rane},{SpeakLast,Quinn},{SpeakLast,Erland},{OrderFirst,Mordren},{Heal,Patient},{OrderLast,Mordren}};
constexpr Objective SurveyObjectives[]={{Research,9600606},{Research,9600607}};
struct State
{
    ObjectGuid actor;
    uint32 quest=0,entry=0,poll=0,site=0,dwell=0,approach=0,approachDwell=0;
    uint32 verifiedHealth=0,ownerHealing=0;
    bool ownerSpell=false,unqualifiedOwnerSpell=false,reviewMenu=false;
};
std::map<ObjectGuid,State> states;
std::mutex guard;
Anchor const& Spot(uint32 entry) { return Anchors[entry-Rane]; }
bool Eligible(Player* p)
{
    return p->IsInWorld() && p->IsAlive() && p->GetMapId()==0 && p->GetZoneId()==47 && (p->GetPhaseMask()&1) && p->getRace(true)==RACE_UNDEAD_PLAYER;
}
bool Grounded(Player* p)
{
    return !p->IsInCombat() && !p->IsMounted() && !p->IsFlying() && !p->IsFalling() && !p->GetTransport();
}
bool At(Player* p, Anchor const& a)
{
    float dx=p->GetPositionX()-a.x,dy=p->GetPositionY()-a.y;
    return dx*dx+dy*dy<=a.radius*a.radius && std::abs(p->GetPositionZ()-a.z)<=a.ztol;
}
bool Need(Player* p,Objective const& o)
{
    if(p->GetQuestStatus(o.quest)!=QUEST_STATUS_INCOMPLETE || p->GetReqKillOrCastCurrentCount(o.quest,int32(o.entry)))return false;
    if(o.quest>=100500 && (p->getClass()!=CLASS_PALADIN || !p->GetQuestRewardStatus(96012)))return false;
    // Runtime checks in addition to the DB offer gate. No provisional foreign branch IDs.
    switch(o.quest)
    {
    case SpeakFirst:return p->GetQuestRewardStatus(98600);
    case Survey:return p->GetQuestRewardStatus(SpeakFirst);
    case SpeakLast:return p->GetQuestRewardStatus(Survey);
    case Research:return p->GetQuestRewardStatus(98607);
    case OrderFirst:return true;
    case Heal:return p->GetQuestRewardStatus(OrderFirst);
    case OrderLast:return p->GetQuestRewardStatus(Heal);
    default:return false;
    }
}
void ResetActor(Player* p, State& s)
{
    Remove(p,s.actor);s.quest=0;s.entry=0;s.verifiedHealth=0;s.ownerHealing=0;s.ownerSpell=false;s.unqualifiedOwnerSpell=false;s.reviewMenu=false;
}
void Cleanup(Player* p)
{
    std::lock_guard<std::mutex> l(guard);auto it=states.find(p->GetGUID());if(it==states.end())return;
    ResetActor(p,it->second);states.erase(it);
}
bool Relevant(Player* p)
{
    if(!Eligible(p))return false;
    for(uint32 q:AllQuests)if(p->GetQuestStatus(q)==QUEST_STATUS_INCOMPLETE)return true;
    return false;
}
Objective PickActor(Player* p)
{
    for(auto const& o:ActorObjectives)if(Need(p,o) && At(p,Spot(o.entry)))return o;
    return {0,0};
}
Objective PickSurvey(Player* p)
{
    for(auto const& o:SurveyObjectives)if(Need(p,o) && At(p,Spot(o.entry)))return o;
    return {0,0};
}
uint32 ActorEntry(uint32 credit) { return credit>=9600603 && credit<=9600605 ? Rane+(credit-9600603) : credit; }
bool OwnerInteraction(Player* p,Creature* c,State const& s)
{
    return Eligible(p) && Grounded(p) && c && s.actor && c->GetGUID()==s.actor && c->GetEntry()==ActorEntry(s.entry) && c->IsAlive() && Need(p,{s.quest,s.entry}) && At(p,Spot(s.entry)) && p->IsWithinDistInMap(c,5.0f) && p->IsWithinLOSInMap(c);
}
// All dialogue is original; fresh arrival wording does not assert earlier events.
char const* Speech(Player* p,uint32 quest,uint32 entry)
{
    if(quest==SpeakFirst)
    {
        if(entry==Rane)return p->GetQuestRewardStatus(425)?"At Ivar's farm I promised you a place in my report. There is a different matter here: Otho has men coming down from the heights wounded. I mean to find the road we would have wanted that day.":"Rane Yorick. Quinn is my brother; Erland is our other scout. Otho says a wounded hunter can take twice as long to get down these hills as a healthy one. We will not mark a route simply because the three of us can walk it.";
        if(entry==Quinn)return p->GetQuestRewardStatus(430)?"You brought Renferrel's potion to the farm. I was in no state to be much use to anyone then. This time I can make myself useful. Rane wants me watching the paths the elves use, so that is what I will do.":"Quinn Yorick. I was going to look inside that lodge. Erland tells me we were asked for a route, not a burglary. Fine. I will watch the approach. At least the trees do not have a report to file about me.";
        if(p->GetQuestRewardStatus(449))return "You carried our report to Hadrec. There was a difference between the things we knew in Silverpine and the things we feared. Same rule here. Record the ground as it is.";
        if(p->GetQuestRewardStatus(435))return "You got me past the wolves once. This time we will make sure the people who need the road know where it goes. Otho has given permission for reconnaissance, nothing more.";
        return "Erland. Otho has given us permission to inspect the approaches. I want a useful route, not the contents of Highvale's papers. Keep the two tasks separate.";
    }
    if(quest==Survey)
    {
        if(entry==9600603)return "There is a rise between the lodge and the road. I tried it without my pack. Someone who cannot use both hands will have trouble here. Mark it for scouts who can climb. I will ask Otho which way his wounded men take instead.";
        if(entry==9600604)return "The elves' tracks meet the path here. I was tempted to follow them. But that would tell us where one patrol went, not when another will return. We have the junction; we do not have their orders. I will wait for you below.";
        return "This is the third mark. We have three approaches now. We have seen routes, not read orders. I will set them out separately and ask Otho's hunters to compare them with the paths they use.";
    }
    if(quest==SpeakLast)
    {
        if(entry==Rane)return "I tried that slope at the lodge without my pack. It is passable to me. I would not send a man who cannot use both hands down it. What are we putting in the account?";
        if(entry==Quinn)return "I saw where the elves' tracks cross the path. I did not see their next patrol leave. Erland wants a note on the junction. What do you think I can tell him?";
        return "Otho agreed that we might look over the approaches. He did not give us leave to send another party through on orders from the Undercity. Before I seal this account, tell me whose leave a messenger will need.";
    }
    if(quest==OrderFirst)return "The chief says this man is in her keeping. I wanted to know whether he had served against our enemies, and she asked what I would do if he had not. I have dressed wounds in the field before. A knight learns to ask who is holding the road. That is not the first question at a man's bedside. Go to the hunter. We will speak when you have done the work.";
    if(quest==OrderLast)return "He can breathe without clutching at the wound. That is what you were sent to do. There may come a day when we need warriors from this village and they will refuse us. That will not make the healing you gave him a mistake. I will not have the order's account entered as a debt against him. Tell the chief that I will stand by those words.";
    return nullptr;
}
constexpr uint32 ListenAction=GOSSIP_ACTION_INFO_DEF+1, SupportedAction=GOSSIP_ACTION_INFO_DEF+2, UnsupportedAction=GOSSIP_ACTION_INFO_DEF+3, PriorAction=GOSSIP_ACTION_INFO_DEF+4;
char const* Supported(uint32 entry)
{
    if(entry==Rane)return "Record that the slope is unsuitable for an injured scout who cannot climb.";
    if(entry==Quinn)return "Record the tracks at the junction, not a patrol schedule.";
    return "A messenger needs the village's permission to use the road.";
}
char const* Unsupported(uint32 entry)
{
    if(entry==Rane)return "Record the slope as safe for everyone; we crossed it.";
    if(entry==Quinn)return "Record that the elves will return along the same path tomorrow.";
    return "Our commander may send a party whenever he wishes.";
}
char const* Correction(uint32 entry)
{
    if(entry==Rane)return "We crossed it with both hands free. That tells us nothing about a man with a broken arm. Think about the hunter, not just yourself.";
    if(entry==Quinn)return "I saw the tracks, not tomorrow. That would be a guess. Let me put down what I actually saw.";
    return "We were given leave to look. That is not a permanent right of passage. I cannot put orders into the chief's mouth.";
}
char const* Confirm(uint32 entry)
{
    if(entry==Rane)return "Yes. I shall ask Otho to keep the other approach open for his wounded.";
    if(entry==Quinn)return "Right. I can put a mark where the tracks cross without inventing a watch schedule. Give me the map.";
    return "Agreed. Our commander will have the approaches. The chief keeps the road.";
}
char const* PriorOption(Player* p,State const& s)
{
    if(s.quest!=Survey)return nullptr;
    if(s.entry==9600604 && p->GetQuestRewardStatus(2782))return "I escorted Rin'ji and carried a tablet to Oran.";
    if(s.entry==9600605 && p->GetQuestRewardStatus(2995))return "Oran had me destroy the Highvale correspondence.";
    return nullptr;
}
char const* PriorReply(Player* p,State const& s)
{
    if(s.entry==9600604)return p->GetQuestRewardStatus(8273)?"So Oran was interested in where you found it. That is not a translation. Rin'ji wanted his freedom, and the scholar wanted the tablet. Two different bargains.":"A captive bought his freedom with the promise of something he had hidden. Oran received it; that does not make us able to read it. Leave that out of the account unless she sends us a translation.";
    return "Then our people have already done damage to their correspondence. This is a different assignment. We cannot report what survived merely because you destroyed papers here once.";
}
bool HealingSpell(uint32 id)
{
    // Audited direct-heal ranks; learned higher ranks remain usable on a return visit.
    constexpr uint32 spells[]={635,639,647,1026,1042,3472,10328,10329,25292,27135,27136,48781,48782,19750,19939,19940,19941,19942,19943,27137,48784,48785};
    return std::find(std::begin(spells),std::end(spells),id)!=std::end(spells);
}
void Tick(Player* p,uint32 diff)
{
    if(!Relevant(p)){Cleanup(p);return;}
    std::lock_guard<std::mutex> l(guard);
    State& s=states[p->GetGUID()];
    if(!Grounded(p)){ResetActor(p,s);s.site=0;s.dwell=0;s.approach=0;s.approachDwell=0;s.poll=0;return;}
    if(s.poll>diff){s.poll-=diff;return;}s.poll=500;
    // Survey: stand in the mapped approach for three seconds; credit each distinct site once.
    // Markers are places, not use/loot/destruction of stock gameobjects. They remain valid if stock quests change object state.
    Objective site=PickSurvey(p);
    if(!site.entry){s.site=0;s.dwell=0;}
    else if(s.site!=site.entry){s.site=site.entry;s.dwell=0;}
    else if((s.dwell+=500)>=3000){if(Need(p,site))p->KilledMonsterCredit(site.entry);s.site=0;s.dwell=0;}
    Objective o=PickActor(p);
    if(!o.entry){ResetActor(p,s);s.approach=0;s.approachDwell=0;return;}
    // Field recon requires continuous grounded observation before the scout appears. Leaving the approach or combat resets the dwell.
    if(o.quest==Survey)
    {
        if(s.approach!=o.entry){ResetActor(p,s);s.approach=o.entry;s.approachDwell=0;return;}
        if(s.approachDwell<3000){s.approachDwell+=500;if(s.approachDwell<3000)return;}
    }
    else {s.approach=0;s.approachDwell=0;}
    Creature* c=Find(p,s.actor);
    if(!c || !c->IsAlive() || s.quest!=o.quest || s.entry!=o.entry || !p->IsWithinDistInMap(c,18.0f))
    {
        ResetActor(p,s);
        // The player supplies the actual grounded position inside the audited approach area. No guessed permanent offset/coordinates.
        ActorPosition a{ActorEntry(o.entry),p->GetPositionX(),p->GetPositionY(),p->GetPositionZ(),p->GetOrientation()};
        c=Spawn(p,a,120000);
        if(!c)return;
        s.actor=c->GetGUID();s.quest=o.quest;s.entry=o.entry;
        if(o.entry==Patient){s.verifiedHealth=std::max<uint32>(1,c->GetMaxHealth()/3);c->SetHealth(s.verifiedHealth);}
        return;
    }
    if(o.entry==Patient)
    {
        // Both actual direct owner healing and an eligible owner spell hit are required in one poll interval.
        // Either hook may run first; unexpected health gains are not credited. Regen is disabled on this template.
        uint32 health=c->GetHealth();
        if(health<s.verifiedHealth)s.verifiedHealth=health;
        if(health>s.verifiedHealth)
        {
            uint32 increase=health-s.verifiedHealth;
            if(s.ownerSpell && !s.unqualifiedOwnerSpell && s.ownerHealing && increase<=s.ownerHealing)s.verifiedHealth=health;
            else c->SetHealth(s.verifiedHealth);
        }
        s.ownerHealing=0;s.ownerSpell=false;s.unqualifiedOwnerSpell=false;
        if(p->IsWithinDistInMap(c,40.0f) && p->IsWithinLOSInMap(c) && uint64(s.verifiedHealth)*100>=uint64(c->GetMaxHealth())*80)
        {
            c->Say("Give me a moment. I can sit up now. Tell the chief I shall be back on my feet soon.",LANG_UNIVERSAL);
            p->KilledMonsterCredit(Patient);ResetActor(p,s);
        }
    }
}
class hi_player : public PlayerScript
{
public:
    hi_player():PlayerScript("ashes_hi_player"){}
    void OnPlayerUpdate(Player* p,uint32 diff) override {Tick(p,diff);}
    void OnPlayerBeforeLogout(Player* p) override {Cleanup(p);}
    bool OnPlayerBeforeTeleport(Player* p,uint32,float,float,float,float,uint32,Unit*) override {Cleanup(p);return true;}
};
class hi_actor : public CreatureScript
{
public:
    hi_actor():CreatureScript("ashes_hi_actor"){}
    bool OnGossipHello(Player* p,Creature* c) override
    {
        std::lock_guard<std::mutex> l(guard);auto it=states.find(p->GetGUID());
        if(it==states.end() || !OwnerInteraction(p,c,it->second))return true;
        if(!Speech(p,it->second.quest,it->second.entry)) {SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;}
        State& s=it->second;
        if(s.quest==SpeakLast)
        {
            s.reviewMenu=true;c->Say(Speech(p,s.quest,s.entry),LANG_UNIVERSAL);
            // Vary ordering so the correct answer is not always first.
            if(s.entry==Quinn)AddGossipItemFor(p,GOSSIP_ICON_CHAT,Unsupported(s.entry),GOSSIP_SENDER_MAIN,UnsupportedAction);
            AddGossipItemFor(p,GOSSIP_ICON_CHAT,Supported(s.entry),GOSSIP_SENDER_MAIN,SupportedAction);
            if(s.entry!=Quinn)AddGossipItemFor(p,GOSSIP_ICON_CHAT,Unsupported(s.entry),GOSSIP_SENDER_MAIN,UnsupportedAction);
        }
        else
        {
            AddGossipItemFor(p,GOSSIP_ICON_CHAT,s.quest==SpeakFirst ? (s.entry==Rane ? "Which road are we to survey?" : s.entry==Quinn ? "Where will you be watching?" : "What do you need me to record?") : s.quest==OrderFirst ? "What do you need of me, Inquisitor?" : s.quest==OrderLast ? "The hunter has been tended. What now?" : "What have you learned of the path?",GOSSIP_SENDER_MAIN,ListenAction);
            if(char const* prior=PriorOption(p,s))AddGossipItemFor(p,GOSSIP_ICON_CHAT,prior,GOSSIP_SENDER_MAIN,PriorAction);
        }
        SendGossipMenuFor(p,p->GetGossipTextId(c),c->GetGUID());return true;
    }
    bool OnGossipSelect(Player* p,Creature* c,uint32 sender,uint32 action) override
    {
        CloseGossipMenuFor(p);std::lock_guard<std::mutex> l(guard);auto it=states.find(p->GetGUID());
        if(it==states.end() || sender!=GOSSIP_SENDER_MAIN || !OwnerInteraction(p,c,it->second))return true;
        State& s=it->second;char const* line=Speech(p,s.quest,s.entry);if(!line)return true;
        if(s.quest==SpeakLast)
        {
            if(!s.reviewMenu)return true;
            s.reviewMenu=false;
            if(action==UnsupportedAction){c->Say(Correction(s.entry),LANG_UNIVERSAL);return true;}
            if(action!=SupportedAction)return true;
            c->Say(Confirm(s.entry),LANG_UNIVERSAL);
        }
        else
        {
            if(action==PriorAction){if(!PriorOption(p,s))return true;c->Say(PriorReply(p,s),LANG_UNIVERSAL);}
            else if(action!=ListenAction)return true;
            c->Say(line,LANG_UNIVERSAL);
        }
        p->KilledMonsterCredit(s.entry);
        // Despawn on next update, not inside gossip callback while the creature is executing it.
        return true;
    }
};
class hi_patient : public CreatureScript
{
public:
    hi_patient():CreatureScript("ashes_hi_patient"){}
    struct AI : ScriptedAI
    {
        AI(Creature* c):ScriptedAI(c){}
        bool ValidOwner(Player* p,ObjectGuid const& owner)
        {
            return p && p->GetGUID()==owner && Eligible(p) && Grounded(p) && At(p,Spot(Patient)) && Need(p,{Heal,Patient}) && p->IsWithinDistInMap(me,40.0f) && p->IsWithinLOSInMap(me);
        }
        void HealReceived(Unit* caster,uint32& amount) override
        {
            std::lock_guard<std::mutex> l(guard);
            for(auto& v:states)
            {
                State& s=v.second;if(s.entry!=Patient || s.actor!=me->GetGUID())continue;
                if(!caster || !ValidOwner(caster->ToPlayer(),v.first)){amount=0;return;}
                // Bound the tracked amount to maximum health; no overflow from overheal.
                s.ownerHealing=uint32(std::min<uint64>(me->GetMaxHealth(),uint64(s.ownerHealing)+amount));return;
            }
            amount=0;
        }
        void SpellHit(Unit* caster,SpellInfo const* spell) override
        {
            if(!caster || !spell)return;
            std::lock_guard<std::mutex> l(guard);
            for(auto& v:states)
            {
                State& s=v.second;if(s.entry!=Patient || s.actor!=me->GetGUID())continue;
                if(!ValidOwner(caster->ToPlayer(),v.first))return;
                if(HealingSpell(spell->Id))s.ownerSpell=true;
                else s.unqualifiedOwnerSpell=true;
                return;
            }
        }
    };
    CreatureAI* GetAI(Creature* c) const override {return new AI(c);}
};
}
void AddSC_ashes_hinterlands(){new hi_player();new hi_actor();new hi_patient();}
