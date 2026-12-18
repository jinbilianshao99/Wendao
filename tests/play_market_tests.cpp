// Standalone market contract/regression tests; tests actions via Session and real M5 NPC/world.
// Manual build: add_executable(play-market-tests tests/play_market_tests.cpp); link slice-core.
#include "ascension/slice.hpp"
#include <iostream>
#include <stdexcept>
using asc::slice::Session;
using asc::slice::J;
using asc::U;
namespace {
int checks=0;
void need(bool yes,const std::string& msg){++checks;if(!yes)throw std::runtime_error(msg);}
const auto empty=J::object();
J trade(const char* item,const char* side){return {{"item",item},{"side",side}};}
template<class F>void rejected(Session& s,F&&f,const char* reason){
 const auto market=s.market.dump(),player=asc::cult::canonical(s.player.c);const auto t=s.tick,rev=s.revision,ser=s.serial;
 try{f();throw std::runtime_error("unexpected success: "+std::string(reason));}catch(const asc::slice::Error& e){need(std::string(e.what())==reason,"wrong reason: "+std::string(e.what())+" want "+reason);}
 need(s.market.dump()==market&&asc::cult::canonical(s.player.c)==player&&s.tick==t&&s.revision==rev&&ser==s.serial,"rejection mutated world");
}
void action(Session&s,std::string cmd,J args=J::object()){s.action(cmd,args);s.market_check();}
void early(){
 Session s;auto fresh=s.market_view();need(s.market.empty()&&fresh.at("coins")==24,"read must not activate market");
 rejected(s,[&]{s.action("Brew",empty);},"MARKET_NO_HERBS");rejected(s,[&]{s.action("TakeElixir",empty);},"MARKET_NO_ITEM");
 for(auto p:{J{{"item","all"},{"side","sell"}},J{{"item","herb"},{"side",false}},J{{"item","herb"},{"side","sell"},{"count",-1}},J{{"item","elixir"}}})
  rejected(s,[&]{s.action("Trade",p);},"BAD_PAYLOAD");
 auto f=s.market_view();const U ask=f["quotes"]["herb"]["buy"],bid=f["quotes"]["elixir"]["sell"];
 const U opened=f["stock"]["herb"],t=s.tick;
 action(s,"Trade",trade("herb","buy"));action(s,"Trade",trade("herb","buy"));action(s,"Brew");
 auto m=s.market_view();need(s.tick==t+4&&s.player.c.catalysts==0&&m["elixirs"]==1&&m["brewed"]==1&&m["stock"]["herb"]==opened-2,"2h recipe/stock");
 rejected(s,[&]{s.action("TakeElixir",empty);},"MARKET_NO_NEED");
 action(s,"Trade",trade("elixir","sell"));m=s.market_view();need(m["coins"]==24-2*ask+bid&&m["earned"]==bid&&m["paid"]==2*ask&&m["elixirs"]==0&&m["netSales"].get<int>()==int(bid)-2*int(ask),"money and cost");
 rejected(s,[&]{s.action("Trade",trade("elixir","sell"));},"MARKET_NO_ITEM");
 // World resources and the player's real M3 material stack, not a parallel inventory.
 auto pool=s.terrain.first_pool(1,asc::map::Resource::herb);const auto before=s.terrain.pool(pool)->stock;
 action(s,"Gather");action(s,"Gather");action(s,"Brew");need(s.terrain.pool(pool)->stock==before-2&&s.player.c.catalysts==0,"gather deducts physical herbs");
 action(s,"Cultivate",{{"hours",6}});const auto fatigue=s.player.c.fatigue_bp;need(fatigue>0,"practice generates fatigue");action(s,"TakeElixir");
 need(s.market_view().at("taken")==1&&s.market_view().at("elixirs")==0&&s.player.c.fatigue_bp<fatigue,"real medication");
}
void market_edge(){
 Session s;while(s.market_view()["enabled"]["buyHerb"].get<bool>())action(s,"Trade",trade("herb","buy"));
 auto m=s.market_view();const char* reason=m["stock"]["herb"]==0?"MARKET_NO_STOCK":"MARKET_NO_COINS";
 rejected(s,[&]{s.action("Trade",trade("herb","buy"));},reason);
 auto first=s.market_view();auto here=s.player.region;auto page=asc::map::Notebook::capture(s.terrain,static_cast<asc::map::Id>(here),s.tick,10000);
 auto ex=page.exits.front();action(s,"Move",{{"to",ex.neighbor}});auto there=s.market_view();need(there["region"]==ex.neighbor&&there["coins"]==first["coins"]&&there["herbs"]==first["herbs"],"transport keeps purse and items");
 action(s,"Trade",trade("herb","sell"));need(s.market.at("shops").size()==2&&s.market_view()["earned"]>0,"two real regional books");
 // Cannot begin or finish a transaction after lifespan, or beyond the world time cap.
 s.player.c.expires=s.tick+1;rejected(s,[&]{s.action("Trade",trade("herb","sell"));},"MARKET_TIME");
}
void daily(){
 Session a(101),b(101),dormant(101);
 action(a,"Trade",trade("herb","buy"));action(b,"Trade",trade("herb","buy"));
 auto seed_npc=[](Session&w){for(auto&n:w.people)if(n.region==1&&n.due>48&&n.c.pending.cmd.kind==asc::cult::Action::idle){n.c.fatigue_bp=3100;n.c.catalysts=4;return w.byid.at(n.id);}throw std::runtime_error("missing suitable resident");};
 const auto fixture=seed_npc(a);seed_npc(b);
 auto initial=a.market_view();U startStore=initial["stock"]["herb"],initialQ=initial["quotes"]["herb"]["buy"];
 for(int i=0;i<23;i++)a.advance(1);b.advance(23);a.market_check();b.market_check();auto v=a.market_view();
 need(a.market==b.market&&asc::cult::canonical(a.people[fixture].c)==asc::cult::canonical(b.people[fixture].c),"fragment invariant");
 need(v["npcUsed"]==1&&v["lastPatient"]==a.people[fixture].id&&a.people[fixture].c.fatigue_bp<=1600,"resident truly treated");
 need(startStore>=5||v["npcGathered"]==1,"residents contribute real herbs");if(v["npcGathered"]==1)need(a.people[fixture].c.catalysts==3,"herb leaves grower's true bag");
 need(v["quotes"]["herb"]["buy"].get<U>()<=initialQ+1&&v["quotes"]["herb"]["buy"].get<U>()>=initialQ-1,"daily bounded quote");
 dormant.advance(23);
 need(dormant.market.empty()&&dormant.market_view()["brewed"]==0,"queries are read-only before first official dawn");
 dormant.advance(1);
 need(!dormant.market.empty()&&dormant.market.at("shops").size()==1&&dormant.market.at("shops")[0][0]==1,"first-town market opens by world clock without user commerce");
 dormant.advance(30*24);dormant.market_check();
 auto passive=dormant.market_view();
 need(passive["coins"]==24&&passive["paid"]==0&&passive["earned"]==0,"a month of observation never spends player money");
 need(passive["npcGathered"].get<U>()+passive["npcBrewed"].get<U>()+passive["npcUsed"].get<U>()>0,"passive world: actual NPC supply chain changes in a month");
 auto clean=a.market;
 auto corrupt=[&](auto change){a.market=clean;change(a.market);try{a.market_check();throw std::runtime_error("bad save accepted");}catch(const asc::slice::Error&e){need(std::string(e.what())=="SAVE_MARKET_INVARIANT","bad invariant reason");}};
 corrupt([](J&j){j["purse"]=-1;});corrupt([](J&j){j["shops"][0][1]=1000000001;});
 corrupt([](J&j){j["shops"][0][3]=j["shops"][0][3].get<U>()+1;});corrupt([](J&j){j["shops"][0][6]=0;});
 corrupt([](J&j){j["shops"][0][19]=999999;});corrupt([](J&j){j["shops"].push_back(j["shops"][0]);});
 a.market=clean;
 a.advance(24*100);b.advance(24*100);a.market_check();b.market_check();need(a.market==b.market,"deterministic supply demand, 100 days");
 auto last=a.market_view();std::cout<<"day101 region=1 shop herbs="<<last["stock"]["herb"]<<" elixirs="<<last["stock"]["elixir"]<<" npc gathered="<<last["npcGathered"]<<" brewed="<<last["npcBrewed"]<<" used="<<last["npcUsed"]<<" unmet="<<last["unmet"]<<" cumulative player sales="<<last["earned"]<<"\n";
}
}
int main(){try{early();market_edge();daily();std::cout<<checks<<" market assertions passed\n";return 0;}catch(std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
