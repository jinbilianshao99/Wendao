#include "ascension/slice.hpp"
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>

using asc::U;
using asc::slice::J;
using asc::slice::Session;
using asc::slice::Error;
namespace {
unsigned checks=0;
void check(bool yes,const char* description){++checks;if(!yes)throw std::runtime_error(description);}
void act(Session& s,const std::string& name){s.action(name,J::object());s.guild_check();}
void reject(Session& s,const char* action,const char* reason,J payload=J::object()){
  const auto before=s.hash();const U rev=s.revision,time=s.tick;
  try{s.action(action,payload);throw std::runtime_error(std::string("accepted: ")+action);}
  catch(const Error& e){check(std::string(e.what())==reason,"rejection code");}
  check(s.hash()==before&&s.revision==rev&&s.tick==time,"reject is atomic");
}
void simple(){
  Session s(101);
  auto v=s.guild_view();check(!v.at("member").get<bool>()&&v.at("stock")==0&&s.guild.empty(),"starts independent; no gifted stock");
  check(s.guild_view()==v&&s.guild.empty(),"queries don't start simulation");
  reject(s,"GuildAid","GUILD_NOT_MEMBER");reject(s,"GuildLeave","GUILD_NOT_MEMBER");
  reject(s,"GuildJoin","BAD_PAYLOAD",J{{"x",1}});act(s,"GuildJoin");
  check(s.tick==1&&s.guild_view()["members"][0]["id"]==1,"one real player membership");
  reject(s,"GuildJoin","GUILD_ALREADY");reject(s,"GuildClaim","GUILD_EMPTY");reject(s,"GuildAid","GUILD_NO_HERB");
  act(s,"Gather");reject(s,"GuildClaim","GUILD_NOT_IN_NEED");act(s,"GuildAid");
  v=s.guild_view();check(v["stock"]==1&&v["playerDonated"]==1&&s.player.c.catalysts==0&&v["steward"]==1,"donation consumes real herb; office requires contribution");
  const U when=s.tick;act(s,"GuildClaim");
  v=s.guild_view();check(v["stock"]==0&&s.player.c.catalysts==1&&v["nextClaimTick"]==when+168,"paid from stock and actual player gains");
  act(s,"GuildAid");act(s,"GuildLeave");
  v=s.guild_view();check(v["stock"]==1&&v["playerDonated"]==2&&v["playerClaimed"]==1&&v["steward"]==0,"leaving does not steal stock or delete history");
  act(s,"GuildJoin");reject(s,"GuildClaim","GUILD_COOLDOWN");
  s.player.region=2;v=s.guild_view();
  check(!v["here"].get<bool>()&&v["stock"].is_null()&&v["members"].empty()&&v["enabled"]["leave"].get<bool>(),"remote ledgers hidden, remote leave permitted");
  reject(s,"GuildAid","GUILD_AWAY");reject(s,"GuildClaim","GUILD_AWAY");act(s,"GuildLeave");reject(s,"GuildJoin","GUILD_AWAY");
}
void idle(){
  Session a(101),b(101);
  a.advance(24*28);for(unsigned d=0;d<28;++d){b.advance(9);b.advance(15);}
  a.guild_check();b.guild_check();check(a.hash()==b.hash(),"whole vs fragmented world is identical");
  auto v=a.guild_view();check(!v["member"].get<bool>()&&v["playerDonated"]==0&&v["playerClaimed"]==0,"idle player not enlisted and not charged");
  U in=v["donated"],out=v["claimed"],stock=v["stock"];check(in>0&&out>0&&in==out+stock&&stock<=12,"self-running conserved real NPC ledger");
  std::set<U> seen;for(const auto& row:v["members"]){U id=row["id"];check(id>1&&a.byid.contains(id)&&seen.insert(id).second,"roster real and unique");}
  check(seen.contains(v["steward"].get<U>()),"contributing living steward");
  std::cout<<"seed=101 day=28 members="<<seen.size()<<" NPC donated="<<in<<" NPC claimed="<<out<<" stock="<<stock<<" steward="<<v["steward"]<<"\n";
  auto ledger=a.guild.dump();auto serial=a.serial;a.guild_day();check(a.guild.dump()==ledger&&a.serial==serial,"repeated dawn cannot double grant");
  auto bad=[&](auto tamper){auto saved=a.guild;tamper(a.guild);
    try{a.guild_check();throw std::runtime_error("bad ledger accepted");}
    catch(const Error& e){check(std::string(e.what())=="SAVE_GUILD_INVARIANT","bad ledger rejected");}
    a.guild=std::move(saved);
  };
  bad([](J& j){j["stock"]=-1;});bad([](J& j){j["roster"].push_back(j["roster"].at(0));});
  bad([](J& j){j["retiredIn"]=j["retiredIn"].get<U>()+1;});bad([](J& j){j["roster"][0][1][2]=999999;});
  bad([](J& j){j["dawn"]=1;});bad([](J& j){j["anchor"]=std::numeric_limits<U>::max();});
}
void fixtures(){
  // Controlled two-adult town; use one actual day settlement in isolation from
  // the other market to inspect every item transfer and face-to-face witness.
  Session s(311);s.tick=24;
  for(auto& c:s.people)c.region=2;
  auto& helper=s.people.at(0);auto& taker=s.people.at(1);
  for(auto* c:{&helper,&taker}){c->region=1;c->genesisAgeHours=20*asc::cult::year;c->c.catalysts=0;}
  helper.role=1;taker.role=2;
  auto pool=s.terrain.first_pool(1,asc::map::Resource::herb);auto before=s.terrain.pool(pool)->stock;
  s.guild_day();s.guild_check();auto v=s.guild_view();
  check(s.terrain.pool(pool)->stock+1==before&&helper.c.catalysts==0&&taker.c.catalysts==1&&v["stock"]==0,"dawn gathered exactly one real plant, delivered to named NPC");
  check(v["donated"]==1&&v["claimed"]==1&&v["steward"]==helper.id,"honest account and steward");
  check(asc::agency::trust(helper.social,taker.id)>0&&asc::agency::trust(taker.social,helper.id)>0,"firsthand mutual aid affects trust");
  check(s.feed.back().parent>0&&s.feed.back().parent<s.feed.back().id,"grant refers to an earlier real event");
  s.tick+=24;helper.c.catalysts=3;auto last=s.terrain.pool(pool)->stock;s.guild_day();s.guild_check();
  check(helper.c.catalysts==2&&s.guild_view()["stock"]==1&&s.terrain.pool(pool)->stock==last,"spare held herb used before picking more");
  // A dead steward no longer holds office or receives goods, but the donation
  // remains in the historic ledger after the next settlement.
  helper.c.alive=false;check(s.guild_view()["steward"]==0&&s.guild_view()["members"].size()==1,"death vacates office immediately");
  s.tick+=24;s.guild_day();s.guild_check();v=s.guild_view();
  check(v["donated"]==2&&v["claimed"]==1&&v["stock"]==1,"death preserves transfers");
  // No eligible adults: no NPC is conjured; no stock appears on a calendar tick.
  Session empty(88);for(auto& c:empty.people)c.region=2;empty.tick=24;empty.guild_day();
  auto z=empty.guild_view();check(z["members"].empty()&&z["stock"]==0&&z["steward"]==0,"empty town cannot summon members or goods");
  Session old(88);old.expansionEpoch=50;old.advance(48);check(old.guild.empty(),"old replay untouched prior to migration epoch");
  old.advance(24);check(!old.guild.empty()&&old.guild.at("dawn")==72,"first enabled dawn opens migrated ledger");
}
}
int main(){try{simple();idle();fixtures();std::cout<<checks<<" guild checks passed\n";return 0;}
catch(const std::exception& e){std::cerr<<"guild: "<<e.what()<<"\n";return 1;}}
