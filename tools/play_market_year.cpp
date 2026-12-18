#include "ascension/slice.hpp"
#include <iostream>
using namespace asc::slice;
using asc::U;
int main(){
 for(auto seed:{7,101,197,2027}){
  Session w(seed);w.action("Trade",{{"item","herb"},{"side","buy"}});
  U inputs=0,brews=0,sales=0,buys=0,travels=0,rejections=0;const U stop=360*24;
  while(w.tick<stop){
    auto view=w.market_view(),e=view.at("enabled");w.market_check();
    const unsigned policy=(unsigned)asc::mix(seed^w.tick)%11;
    auto tryit=[&](const char*cmd,J p){auto m=w.market;auto ct=w.tick;try{w.action(cmd,p);return true;}catch(asc::slice::Error&){++rejections;if(w.market!=m||w.tick!=ct)throw;return false;}};
    if(policy==0&&e["sellElixir"]){sales+=tryit("Trade",{{"item","elixir"},{"side","sell"}});}
    else if(policy==1&&e["brew"]){brews+=tryit("Brew",J::object());}
    else if(policy==2&&e["buyHerb"]){buys+=tryit("Trade",{{"side","buy"},{"item","herb"}});}
    else if(policy==3){inputs+=tryit("Gather",J::object());}
    else if(policy==4&&e["take"]){tryit("TakeElixir",J::object());}
    else if(policy==5){auto p=asc::map::Notebook::capture(w.terrain,static_cast<asc::map::Id>(w.player.region),w.tick,10000);auto ex=p.exits.at(asc::mix(w.tick)%p.exits.size());travels+=tryit("Move",{{"to",ex.neighbor}});}
    else{tryit("Advance",{{"hours",4+policy}});}
    // Guard: no action is allowed to spin on a permanently unavailable choice.
    if(policy==3||policy==5)w.advance(1);
  }
  w.market_check();U patients=0,unmet=0,herbs=0,npcBrew=0;
  for(auto& row:w.market.at("shops")){patients+=row.at(15).get<U>();unmet+=row.at(18).get<U>();herbs+=row.at(13).get<U>();npcBrew+=row.at(14).get<U>();}
  std::cout<<seed<<": "<<w.tick<<" h, stalls="<<w.market.at("shops").size()<<" buy="<<buys<<" gather="<<inputs<<" brew="<<brews<<" sales="<<sales<<" travels="<<travels<<" rejects="<<rejections<<" npcHerbs="<<herbs<<" npcBrew="<<npcBrew<<" served="<<patients<<" unmet="<<unmet<<" cash="<<w.market.at("purse")<<std::endl;
 }
}
