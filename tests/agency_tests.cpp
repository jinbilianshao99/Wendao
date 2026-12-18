#include "ascension/agency.hpp"
#include "ascension/kernel.hpp"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
using namespace asc::agency;
namespace {
unsigned checks{};
void check(bool ok,const char* expr,int line){++checks;if(!ok)throw std::runtime_error(std::string("line ")+std::to_string(line)+" failed: "+expr);}
#define CHECK(e) check(bool(e),#e,__LINE__)
Candidate make(Id id,Verb v,Id t,Factors f){Candidate c;c.id=id;c.action={v,t};c.inputs=f;return c;}
News direct(Id id,Hour h,Id subject=11){News n;n.event=id;n.origin=n.arrival=h;n.subject=subject;n.ttl=240;return n;}
void hand_scores_and_arrival(){
    auto delivery=make(21,Verb::deliver,2,{45,80,90,60,70,25,30});
    auto retreat=make(42,Verb::cultivate,0,{30,75,0,60,55,10,20});
    const Factors after{30,65,15,25,25,80,85};
    CHECK(utility(delivery.inputs)==71);CHECK(utility(retreat.inputs)==43);CHECK(utility(after)==10);
    CHECK(utility({0,0,0,0,0,1,0})==-1);
    CHECK(utility({-999,999,0,0,0,0,0})==25);
    News broken=direct(101,2);broken.valence=-90;News letter=broken;letter.channel=Channel::letter;letter.arrival=12;
    Social near,far;AgentMind n,f;
    auto options=[&](const Social& s){auto d=delivery;if(belief(s,101))d.inputs=after;return std::array{d,retreat};};
    CHECK(choose(f,options(far),1).top[0].id==21);
    CHECK(receive(near,broken,2)==Ingest::accepted);
    CHECK(choose(n,options(near),2).top[0].id==42);
    CHECK(receive(far,letter,11)==Ingest::not_arrived);
    CHECK(choose(f,options(far),6).intent==delivery.action);
    CHECK(receive(far,letter,12)==Ingest::accepted);
    CHECK(choose(f,options(far),12).intent==retreat.action);
    auto a=make(9,Verb::deliver,2,{45,0,30,50,40,30,10});
    auto b=make(8,Verb::work,2,{50,0,0,50,68,20,10});
    AgentMind baseline,loyal;loyal.personality.loyal=true;
    std::array choices{a,b};
    CHECK(choose(baseline,choices,0).top[0].id==8);CHECK(choose(loyal,choices,0).top[0].id==9);
    a.inputs={50,0,0,50,85,30,10};b.inputs={50,0,0,50,50,15,10};
    choices={a,b};AgentMind neutral,cautious;cautious.personality.cautious=true;
    CHECK(choose(neutral,choices,0).top[0].id==9);CHECK(choose(cautious,choices,0).top[0].id==8);
    CHECK(utility({0,100,0,0,0,0,0},{false,false,true},24)==25);
    CHECK(utility({0,100,0,0,0,0,0},{false,false,true},25)==0);
}
void quotas_and_plans(){
    AgentMind m;auto c=make(20,Verb::travel,33,{});c.tail_count=2;
    c.tail={ActionIntent{Verb::deliver,44},ActionIntent{Verb::cultivate,0}};
    c.goal_ref=91;std::array cc{c};CHECK(adopt_short_goal(m,91));CHECK(adopt_short_goal(m,92));
    CHECK(adopt_short_goal(m,93));CHECK(adopt_short_goal(m,92));CHECK(!adopt_short_goal(m,94));
    auto d=choose(m,cc,0);CHECK(d.intent==c.action);CHECK(m.plan.length==3);
    succeeded(m,c.action);CHECK(choose(m,cc,1).intent==c.tail[0]);
    succeeded(m,c.tail[0]);CHECK(choose(m,cc,2).intent==c.tail[1]);succeeded(m,c.tail[1]);
    CHECK(m.plan.length==0);CHECK(choose(m,cc,3).ranked==1);CHECK(choose(m,cc,4).why==Why::quota);
    CHECK(choose(m,cc,4,{90,false}).ranked==1);CHECK(choose(m,cc,4,{100,true}).why==Why::duplicate_tick);
    CHECK(choose(m,cc,5).next_review==24);
    CHECK(choose(m,cc,24).why==Why::selected);retire_goal(m,91);CHECK(!m.plan.length);CHECK(adopt_short_goal(m,94));
    choose(m,cc,25);observed_subject_gone(m,44);CHECK(!m.plan.length);
    AgentMind fresh;auto alternative=make(1,Verb::shelter,1,{});auto own=make(2,Verb::work,3,{});
    choose(fresh,std::array{own},0);alternative.inputs.benefit=40;
    CHECK(choose(fresh,std::array{alternative,own},1).top[0].id==2); // +5 exact: keep
    alternative.inputs.benefit=48;CHECK(choose(fresh,std::array{alternative,own},2).top[0].id==1); // +6: switch
    own.known=false;alternative.eligible=false;CHECK(choose(fresh,std::array{own,alternative},3).why==Why::no_candidate);
    AgentMind invalid;std::array<Candidate,9> too_many{};CHECK(choose(invalid,too_many,0).why==Why::invalid_candidates);
    auto bad=c;bad.tail_count=3;CHECK(choose(invalid,std::array{bad},0).why==Why::invalid_candidates);
    CHECK(choose(invalid,std::array{c,c},0).why==Why::invalid_candidates);CHECK(!invalid.has_decided);
    std::array<Candidate,8> eight{};for(unsigned i=0;i<8;++i)eight[i]=make(8-i,Verb::work,i,{});
    auto first=choose(invalid,eight,0);CHECK(first.examined==8);CHECK(first.ranked==2);CHECK(first.top[0].id==1);CHECK(first.top[1].id==2);
}
void backoff(){
    AgentMind m;auto a=make(2,Verb::travel,3,{100,100,100,100,100,0,0}),b=make(3,Verb::shelter,4,{});
    const std::array<Hour,7> ticks{0,2,6,14,30,54,78},intervals{2,4,8,16,24,24,24};
    for(std::size_t i=0;i<ticks.size();++i){
        auto d=choose(m,std::array{a},ticks[i],{0,true});CHECK(d.intent==a.action);
        failed(m,a.action,41,8,ticks[i]);CHECK(m.failures[0].due==ticks[i]+intervals[i]);
        failed(m,a.action,41,8,ticks[i]);CHECK(m.failures[0].due==ticks[i]+intervals[i]);
        CHECK(choose(m,std::array{a},ticks[i]+1,{0,true}).why==Why::no_candidate);
    }
    CHECK(choose(m,std::array{a,b},102,{0,true}).intent==b.action);
    CHECK(observed_change(m,a.action,9,103));CHECK(!observed_change(m,a.action,9,104));
    CHECK(!observed_change(m,a.action,8,104));
    CHECK(choose(m,std::array{a,b},103,{0,true}).intent==a.action);
    failed(m,a.action,41,9,103);CHECK(m.failures[0].due==105);
    succeeded(m,a.action);CHECK(m.failures.empty());
    for(unsigned j=1;j<=32;++j)failed(m,{Verb::travel,j},j,j,110+j);
    CHECK(m.failures.size()==16);
    AgentMind t;const auto end=std::numeric_limits<Hour>::max();
    failed(t,a.action,1,1,end-1);CHECK(t.failures[0].due==end);
}
void memory_and_rights(){
    auto original=direct(70,0);original.fact=Fact::debt;original.fact_ref=900;
    original.outcome=Outcome::defaulted;original.valence=-60;original.ttl=1440;
    News r1,r2,r3;CHECK(relay(original,r1,6,6000));CHECK(relay(r1,r2,16,5000));CHECK(!relay(r2,r3,17,10000));
    CHECK(r1.strength_bp==6000 && r2.strength_bp==3000);CHECK(!relay(original,r3,72,9000));
    Social s;CHECK(receive(s,r2,15)==Ingest::not_arrived);CHECK(receive(s,r1,6)==Ingest::accepted);
    CHECK(receive(s,r2,16)==Ingest::duplicate);CHECK(belief(s,70)->strength_bp==6000);CHECK(!trust(s,11));
    CHECK(!knows_ref(s,Fact::debt,900));CHECK(receive(s,original,16)==Ingest::confirmed);
    CHECK(trust(s,11)==-15);CHECK(knows_ref(s,Fact::debt,900));CHECK(receive(s,original,16)==Ingest::duplicate);
    auto kept=direct(71,17);kept.outcome=Outcome::kept;CHECK(receive(s,kept,17)==Ingest::accepted);
    CHECK(trust(s,11)==-7);
    auto tomb=direct(72,18);tomb.fact=Fact::tombstone;tomb.fact_ref=901;receive(s,tomb,18);
    // The authoritative registry is independent of the per-actor reference cache.
    const std::map<Id,std::string_view> registry{{900,"unpaid debt"},{901,"deceased"}};
    for(Id i=1;i<=34;++i){auto n=direct(100+i,18);receive(s,n,18);}
    CHECK(s.ordinary.size()==32);CHECK(!belief(s,70));CHECK(belief(s,134));CHECK(belief(s,103));
    CHECK(!belief(s,102));CHECK(receive(s,original,18)==Ingest::duplicate);CHECK(trust(s,11)==-7);
    CHECK(receive(s,r1,72)==Ingest::expired);
    auto n=direct(500,24);n.ttl=2000;n.salience=100;receive(s,n,24);
    decay(s,48);CHECK(belief(s,500)->strength_bp==9500);
    decay(s,72);CHECK(belief(s,500)->strength_bp==9025);
    decay(s,24*48);CHECK(!belief(s,500));
    CHECK(knows_ref(s,Fact::debt,900) && registry.at(900)=="unpaid debt");
    CHECK(knows_ref(s,Fact::tombstone,901) && registry.at(901)=="deceased");
    for(Id i=0;i<20;++i){auto x=direct(950+i,1200+i);x.fact=Fact::contract;x.fact_ref=1100+i;receive(s,x,1200+i);}
    CHECK(s.critical.size()==16);CHECK(!knows_ref(s,Fact::debt,900));CHECK(registry.at(900)=="unpaid debt");
    for(Id i=0;i<30;++i){auto x=direct(3000+i,1400+i);x.outcome=Outcome::kept;receive(s,x,1400+i);}
    CHECK(trust(s,11)==100);
    for(Id i=0;i<30;++i){auto x=direct(4000+i,1500+i);x.outcome=Outcome::defaulted;receive(s,x,1500+i);}
    CHECK(trust(s,11)==-100);
}
void local_roles(){
    AgentMind m;m.aspiration=301;adopt_short_goal(m,302);Social s;
    auto witness=direct(1,1,8);witness.fact=Fact::contract;witness.fact_ref=70;
    witness.outcome=Outcome::kept;witness.valence=50;receive(s,witness,1);
    Opportunity o{8,{Verb::deliver,5},301,8,70,1,40,55,75,30,6};
    auto c=from_local(m,s,o,1);CHECK(c.known);CHECK(c.inputs.aspiration==100);CHECK(c.inputs.promise==80);
    CHECK(c.inputs.benefit==100 && c.inputs.risk==25);CHECK(c.inputs.trust==54);
    o.goal=302;CHECK(from_local(m,s,o,24).inputs.aspiration==60);
    o.news_event=9;CHECK(!from_local(m,s,o,24).known);
    o.news_event=1;CHECK(!from_local(m,s,o,241).known);
    o.news_event=0;o.locally_perceived=false;CHECK(!from_local(m,s,o,25).known);
}
struct Metrics { Id delivered{},retreats{},refused{},wages{};std::string digest;};
Metrics simulate_year(unsigned seed){
    const std::array<asc::GenesisActor,2> genesis{{{1,20000,3},{2,20000,0}}};
    asc::World world(seed,genesis);AgentMind actor;Social social;
    bool pending=false;Id action_id{};ActionIntent in_flight{};Id seq1{},seq2{},processed{};
    Metrics r;
    for(Hour h=0;h<360*24;++h){
        std::array<asc::Command,2> frame{};unsigned used=0;
        if(h%24==0 && h>0)frame[used++]={h,20,++seq2,2,asc::Kind::pay,1,1,1};
        if(!pending && h%6==0){
            auto delivery=make(1,Verb::deliver,2,{80,80,80,50,50,10,10});
            auto retreat=make(2,Verb::cultivate,0,{45,45,10,50,35,0,5});
            delivery.eligible=h%24!=12; // public desk is shut at noon; retreat remains a real alternative.
            // Real one-hour work and affordability are resolved only by World::step.
            auto d=choose(actor,std::array{delivery,retreat},h);
            CHECK(d.why==Why::selected);in_flight=d.intent;const bool pay=d.intent.verb==Verb::deliver;
            frame[used++]={h,10,++seq1,1,pay?asc::Kind::pay:asc::Kind::retreat,pay?2u:0u,pay?1u:0u,1};
        }
        auto replies=world.step(std::span<const asc::Command>(frame.data(),used));
        for(const auto& reply:replies)if(reply.cmd.actor==1){
            if(reply.receipt.accepted){pending=true;action_id=reply.receipt.action;}
            else{CHECK(reply.receipt.code=="INSUFFICIENT");failed(actor,in_flight,1,1,h);++r.refused;}
        }
        while(processed<world.events().size()){
            const auto& e=world.events()[static_cast<std::size_t>(processed++)];
            if(e.kind=="Paid" && e.actor==2){++r.wages;observed_change(actor,{Verb::deliver,2},e.id,h);}
            if(e.action!=action_id || !pending || (e.kind!="Paid" && e.kind!="RetreatCompleted"))continue;
            succeeded(actor,in_flight);pending=false;
            if(e.kind=="Paid"){
                ++r.delivered;auto news=direct(e.id,h,2);news.outcome=Outcome::kept;receive(social,news,h);
            }else ++r.retreats;
        }
        if(h%24==0)decay(social,h);
        CHECK(actor.failures.size()<=16 && social.ordinary.size()<=32);
    }
    CHECK(!pending && world.valid());CHECK(world.actors().at(1).balance+world.actors().at(2).balance==3);
    CHECK(trust(social,2)==100);r.digest=world.digest();return r;
}
}
int main(){
    try{
        hand_scores_and_arrival();quotas_and_plans();backoff();memory_and_rights();local_roles();
        auto a=simulate_year(19),b=simulate_year(19);
        CHECK(a.digest==b.digest && a.delivered==b.delivered && a.retreats==b.retreats && a.refused==b.refused);
        CHECK(a.delivered>300 && a.retreats>300 && a.refused>0 && a.wages>300);
        std::cout<<"T07-T09 pass; checks="<<checks<<" hours=8640 x2; deliveries="<<a.delivered
                 <<" retreats="<<a.retreats<<" rejected="<<a.refused<<" wages="<<a.wages<<" digest="<<a.digest<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return EXIT_FAILURE;}
}
