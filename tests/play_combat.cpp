#include "ascension/slice.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace asc;
using namespace asc::slice;
int count{};
void ok(bool v,const char* desc){++count;if(!v)throw std::runtime_error(desc);}
template<class F> void rejected(F f){bool failed=false;try{f();}catch(const Error&){failed=true;}ok(failed,"expected a domain rejection");}
void challenge(Session& s){s.action("Challenge",J::object());s.combat_check();}
void turn(Session& s,const char* m){s.action("CombatTurn",{{"move",m}});s.combat_check();}
bool active(const Session& s){return s.combat.value("active",false);}
void basic(){
    Session s(101);s.combat_check();ok(s.combat.empty(),"M5 empty state");
    const auto before=s.combat_view();ok(before.at("canChallenge")&&!before.at("opponents").empty(),"fresh seed has a partner");
    const auto npc=before["opponents"][0]["id"].get<U>();const auto f=before["opponents"][0]["style"].get<std::string>();ok(!f.empty(),"preview personality");
    rejected([&]{s.action("Challenge",{{"npc",1}});});rejected([&]{s.action("Challenge",{{"npc",false}});});
    ok(s.tick==0&&s.revision==0&&s.combat.empty(),"failed challenges did not mutate");
    challenge(s);ok(s.combat.at("opponent")==npc,"auto-selects eligible resident, no invented actor");
    const auto hash=s.hash(); const auto h=s.tick,rev=s.revision;
    rejected([&]{s.action("CombatTurn",{{"move","nothing"}});});rejected([&]{s.action("CombatTurn",{{"move","relic"}});});
    rejected([&]{s.action("Move",{{"to",2}});});rejected([&]{s.action("Advance",{{"hours",3}});});
    auto v=s.combat_view();ok(v.at("moves").size()==6&&!v["intent"].get<std::string>().empty(),"all moves and advance forecast");
    ok(hash==s.hash()&&s.tick==h&&s.revision==rev,"queries and illegal moves kept canonical state");
    turn(s,"guard");ok(s.tick==1&&s.combat.at("spirit")==6,"full world hour and cap on guard");turn(s,"yield");
    ok(!active(s)&&s.combat.at("finished")==1&&s.combat.at("wins")==0&&s.combat.at("lastCode")=="yield","nonviolent end exactly once");
    const auto done=s.hash();rejected([&]{s.action("CombatTurn",{{"move","yield"}});});rejected([&]{s.action("Challenge",J::object());});
    ok(s.hash()==done,"no repeat settlement or bypass of recovery");
}
void branches(){
    Session s(18);s.player.c.catalysts=1;challenge(s);auto twin=s;
    turn(s,"art");turn(twin,"art");ok(s.combat==twin.combat&&s.hash()==twin.hash(),"deterministic branch");
    ok(s.combat.at("spirit")==2,"art cost even against interruption");
    turn(s,"art");ok(s.combat.at("spirit")==0,"second art consumes remainder");
    const auto zero=s.hash();rejected([&]{s.action("CombatTurn",{{"move","art"}});});ok(s.hash()==zero,"unfunded cast atomic");
    // Model battle attrition in a one-round fixture to verify real, not UI-only, item consumption.
    s.combat["hp"]=1;turn(s,"relic");ok(s.player.c.catalysts==0,"one charge taken from actual cultivation inventory");
    if(active(s))rejected([&]{s.action("CombatTurn",{{"move","relic"}});});
    Session capped(101);capped.advance(23);challenge(capped);
    capped.combat["start"]=0;capped.combat["round"]=24;capped.combat_check();
    turn(capped,"guard");ok(!active(capped)&&capped.combat.at("lastCode")=="draw"&&capped.combat.at("finished")==1,"hard cap settles once");
    Session ageing(22);challenge(ageing);ageing.player.c.expires=ageing.tick+1;turn(ageing,"strike");
    ok(!active(ageing)&&!ageing.player.c.alive&&ageing.combat.at("lastCode")=="cancel","lifespan phase wins race; no dead strike");
}
void many(){
    int wins=0,losses=0,escapes=0,exposed=0;
    for(unsigned seed=1;seed<=24;++seed){
        Session s(seed);challenge(s);auto escaped=s;
        turn(escaped,"flee");if(active(escaped))++exposed;else if(escaped.combat.at("lastCode")=="flee")++escapes;
        for(int i=0;i<24&&active(s);++i){
            const auto v=s.combat_view();const auto t=v["intent"].get<std::string>();
            const bool canart=v["spirit"].get<int>()>=2;
            // Half actively counter the tell; half deliberately choose vulnerable incantations.
            const char* m=seed%2?(t.find("准备回息")!=std::string::npos&&canart?"art":"strike"):(canart?"art":"guard");
            turn(s,m);
        }
        ok(!active(s)&&s.combat["finished"]==1&&s.tick<=24,"every match bounded & settled");
        if(s.combat.at("lastCode")=="win"){++wins;ok(s.combat["wins"]==1,"win counter");}
        if(s.combat.at("lastCode")=="loss"){++losses;ok(s.player.c.injured_until>=s.tick+12,"loser must recover");}
        ok(s.feed.back().parent!=0,"settlement tied to real starting event");
    }
    ok(wins>0 && losses>0 && escapes>0 && exposed>0,"alternative outcomes exercised");
    std::cout<<"24 seeds: wins "<<wins<<", losses "<<losses<<", successful/failed disengagement "<<escapes<<"/"<<exposed<<"\n";
}
}
int main(){try{basic();branches();many();std::cout<<"PASS "<<count<<" checks\n";return EXIT_SUCCESS;}catch(const std::exception&e){std::cerr<<"FAIL after "<<count<<": "<<e.what()<<"\n";return EXIT_FAILURE;}}
