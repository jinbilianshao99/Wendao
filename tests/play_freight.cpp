// Standalone CTest: physical input/output checks plus whole-authority rejected-action checks.
#include "ascension/slice.hpp"
#include <chrono>
#include <iostream>
#include <stdexcept>
using namespace asc::slice;
using asc::U;
namespace {
int checks=0;
void yes(bool v,const std::string&s){if(!v)throw std::runtime_error(s);++checks;}
J empty(){return J::object();}
U peer(Session&w){return w.freight_view().at("other").get<U>();}
void act(Session&w,const std::string&a,J p=J::object()){w.action(a,p);w.freight_check();w.market_check();}
void reject(Session&w,const std::string&a,J p,const std::string&reason){auto hash=w.hash();auto t=w.tick;auto rev=w.revision;auto jour=w.journal;
 try{w.action(a,p);throw std::runtime_error("unexpected success "+a);}
 catch(const Error&e){yes(e.what()==reason,"got "+std::string(e.what())+" wanted "+reason);}
 yes(w.tick==t&&w.revision==rev&&w.journal==jour&&w.hash()==hash,"rejection mutated "+a);
}
void parcels(){
 Session s;auto init=s.freight_view();yes(init["offers"].size()==1&&s.freight.empty(),"read-only opening order");
 reject(s,"FreightAccept",{{"to",1}},"FREIGHT_WRONG_DEST");reject(s,"FreightDeliver",empty(),"FREIGHT_NO_CONTRACT");
 const U dest=peer(s),coins=s.market_view()["coins"];act(s,"FreightAccept",{{"to",dest}});
 yes(s.freight["homeSand"]==0&&s.freight["otherCoins"]==24&&s.freight_view()["active"]["to"]==dest,"physical cargo + cash escrow");
 reject(s,"FreightDeliver",empty(),"FREIGHT_NOT_READY");reject(s,"FreightAccept",{{"to",dest}},"FREIGHT_BUSY");
 act(s,"FreightCancel");yes(s.freight["homeSand"]==2&&s.freight["otherCoins"]==32&&s.market_view()["coins"]==coins,"cancel all escrow paid zero");
 act(s,"FreightAccept",{{"to",dest}});act(s,"Move",{{"to",dest}});act(s,"FreightDeliver");
 yes(s.freight["otherSand"]==2&&s.freight["homeCoins"]==38&&s.freight["otherCoins"]==24&&s.market_view()["coins"]==coins+2,"same purse, no phantom balance");
 reject(s,"FreightDeliver",empty(),"FREIGHT_NO_CONTRACT");
 act(s,"Trade",{{"item","herb"},{"side","buy"}});yes(s.market_view()["paid"].get<U>()>0,"normal market still spends single purse");
 Session r;for(auto&j:s.journal)act(r,j["action"].get<std::string>(),j["payload"]);yes(s.hash()==r.hash()&&s.freight==r.freight,"action trace replay");
 Session x;act(x,"FreightAccept",{{"to",peer(x)}});act(x,"Advance",{{"hours",167}});
 yes(x.tick==168&&!x.freight_view()["active"].is_null(),"deadline inclusive");act(x,"Advance",{{"hours",1}});yes(x.freight_view()["active"].is_null()&&x.freight["otherCoins"]==32&&x.freight["cancelled"]==1&&x.market_view()["coins"]==coins,"deadline +1 refund");
 Session z;act(z,"Advance",{{"hours",24}});yes(z.freight["order"]["owner"]=="npc","autonomous first dispatch");
 auto e=z.terrain.region(1)->routes.front();z.terrain.set_status(e,asc::map::Status::closed);act(z,"Advance",{{"hours",24}});
 yes(z.freight["npcReturned"]==1&&z.freight["order"].is_null()&&z.freight["otherCoins"]==32,"road closure refunds blocked wagon");reject(z,"FreightAccept",{{"to",peer(z)}},"FREIGHT_NO_OFFER");
}
void workshop(){
 U seed=100;
 while(seed<300){asc::map::Map terrain(seed);
  auto stock=[&](asc::map::Resource k){return terrain.pool(terrain.first_pool(1,k))->stock;};
  if(stock(asc::map::Resource::aura)>=2&&stock(asc::map::Resource::herb)>=3)break;
  ++seed;
 }
 Session w(seed);
 auto stock=[&](asc::map::Resource k){return w.terrain.pool(w.terrain.first_pool(1,k))->stock;};
 auto aura=stock(asc::map::Resource::aura),herbs=stock(asc::map::Resource::herb);yes(aura>=2&&herbs>=3,"physical opening stocks for fixture");
 reject(w,"ForgeSieve",empty(),"FORGE_NOT_READY");reject(w,"SiftHerbs",empty(),"SIFT_NOT_READY");
 act(w,"CondenseSand");act(w,"CondenseSand");act(w,"Gather");act(w,"ForgeSieve");
 yes(w.tick==8&&w.freight["sand"]==0&&w.freight["charges"]==3&&w.player.c.catalysts==0&&stock(asc::map::Resource::aura)+2==aura,"forge recipe actual inputs/time");
 reject(w,"ForgeSieve",empty(),"FORGE_NOT_READY");act(w,"SiftHerbs");
 yes(w.tick==9&&w.player.c.catalysts==2&&w.freight["charges"]==2&&stock(asc::map::Resource::herb)+3==herbs,"wear and physical outputs");
 auto hpool=w.terrain.first_pool(1,asc::map::Resource::herb);auto left=stock(asc::map::Resource::herb);if(left)yes(w.terrain.take(hpool,left,w.tick).ok,"exhaust map stock");
 reject(w,"SiftHerbs",empty(),"SIFT_NOT_READY");
 auto copy=w.freight;for(const char* k:{"homeCoins","otherSand","condensed","charges","fees","fitted","used","homeTools","paidSand"}){
  w.freight=copy;w.freight[k]=w.freight[k].get<U>()+1;
  try{w.freight_check();throw std::runtime_error("accepted forged "+std::string(k));}catch(const Error&e){yes(std::string(e.what())=="SAVE_FREIGHT_INVARIANT","tamper rejection");}
 }
}
void long_supply(U seed,unsigned days,bool fragment){
 Session a(seed);Session b(seed);if(fragment)b.advance(5);U heldDays=0,zeroDays=0;
 for(unsigned d=0;d<days;++d){
  a.advance(24);a.freight_check();a.market_check();if(fragment)b.advance(d?24:19);
  auto&j=a.freight;bool inFlight=!j["order"].is_null();heldDays+=inFlight;zeroDays+=j["homeCoins"].get<U>()==0||j["otherCoins"].get<U>()==0;
  const U locked=inFlight?6:0;yes(j["homeCoins"].get<U>()+j["otherCoins"].get<U>()+locked==64,"daily finite money with escrow");
  if(d%30==29)std::cout<<J{{"seed",seed},{"day",d+1},{"producedSand",j["produced"]},{"npcSandLots",j["sandLots"]},{"npcToolLots",j["toolLots"]},{"npcForged",j["crafted"]},{"npcToolUses",j["used"]},{"homeNoToolDays",j["shortage"]},{"homeCash",j["homeCoins"]},{"otherCash",j["otherCoins"]},{"escrowCash",locked},{"inFlightDays",heldDays},{"emptyPurseDays",zeroDays}}.dump()<<"\n";
 }
 yes(a.freight["sandLots"].get<U>()>0&&a.freight["toolLots"].get<U>()>0&&a.freight["used"].get<U>()>0&&a.freight["crafted"].get<U>()>0,"autonomous full production-delivery-use loop");
 yes(a.journal.empty()&&a.freight_view()["fees"]==0&&a.market_view()["coins"]==24,"no individual commands, no player debit/reward");
 if(fragment)yes(a.freight==b.freight&&a.hash()==b.hash(),"fragmented whole world equals uninterrupted per-day advancement");
}
}
int main(int argc,char**argv){try{
 if(argc==2&&std::string(argv[1])=="--year"){for(U seed:{101,307,907})long_supply(seed,360,false);}
 else{parcels();workshop();long_supply(101,30,true);}
 std::cout<<checks<<" independent freight/workshop assertions passed\n";return 0;
}catch(std::exception&e){std::cerr<<checks<<" checks before failure: "<<e.what()<<"\n";return 1;}}
