#include "ascension/slice.hpp"
#include <algorithm>
#include <limits>
namespace asc::slice {
namespace {
constexpr U term=24*7, cap=8640*1024;
U count(const J& o,const std::string& k){return o.value(k,U{});}
bool active(const J& o){return count(o,"to")!=0;}
void clear(J& o){for(auto k:{"to","from","patron","deadline","opened"})o.erase(k);}
std::string cname(U id){static const char* surnames[]{"林","沈","谢","叶","陆","许","程","周"};return std::string(surnames[id%8])+"修士"+std::to_string(id);}
}
J Session::favor_view()const{
 auto to=count(favors,"to"),who=count(favors,"patron");
 return {{"active",to!=0},{"from",count(favors,"from")},{"to",to},{"patron",who},{"patronName",who?cname(who):""},{"deadline",count(favors,"deadline")},{"ready",to!=0&&to==player.region&&player.c.alive},{"completed",count(favors,"completed")},{"failed",count(favors,"failed")},{"note",favors.value("note",std::string("尚未受托。找同地修士接一封邻境驿书，七日内送到，酬草两株。"))}};
}
void Session::favor_expire(){
 if(!active(favors)||tick<=count(favors,"deadline"))return;
 U cause=count(favors,"opened"),origin=count(favors,"from"),owner=count(favors,"patron");auto it=byid.find(owner);bool returned=it!=byid.end()&&people[it->second].c.alive;if(returned)people[it->second].c.catalysts+=2;clear(favors);favors["failed"]=1+count(favors,"failed");
 favors["note"]=returned?"信已逾期，药草退回托书人。未获报酬，可以重新接信。":"信已逾期，托书人已故，酬草随物散去。可以重新接信。";
 note(origin,favors["note"].get<std::string>(),cause);
}
void Session::favor_action(const std::string& a,const J& p){
 if(a=="Commission"){
  if(p.size()!=1||!p.contains("npc")||!p["npc"].is_number_integer()||p["npc"]<2||p["npc"]>1000000)throw Error("BAD_PAYLOAD");
  if(active(favors))throw Error("FAVOR_TAKEN");if(tick>cap-term)throw Error("TIME_LIMIT");
  U id=p.at("npc").get<U>();auto it=byid.find(id);
  if(it==byid.end()||!people[it->second].c.alive||people[it->second].region!=player.region)throw Error("NOT_PRESENT");
  auto r=static_cast<map::Id>(player.region);auto page=map::Notebook::capture(terrain,r,tick,static_cast<map::Id>(estimate_qi(r)));
  std::vector<U> exits;for(auto& e:page.exits)if(e.road.status!=map::Status::closed)exits.push_back(e.neighbor);
  if(exits.empty())throw Error("ROAD_CLOSED");
  auto to=exits[mix(seed^id^player.region^count(favors,"completed")^count(favors,"failed"))%exits.size()];
  if(!terrain.take(terrain.first_pool(r,map::Resource::herb),2,tick).ok)throw Error("FAVOR_HERBS");
  favors["to"]=to;favors["from"]=player.region;favors["patron"]=id;favors["deadline"]=tick+term;
  favors["note"]=cname(id)+"托你捎信至第"+std::to_string(to)+"境的驿站，已从本地封存酬草两株。";
  note(player.region,favors["note"].get<std::string>());favors["opened"]=serial;advance(1);return;
 }
 if(!p.empty())throw Error("BAD_PAYLOAD");if(!active(favors))throw Error("NO_FAVOR");
 U cause=count(favors,"opened"),patron=count(favors,"patron");
 if(a=="Deliver"){
  if(player.region!=count(favors,"to"))throw Error("FAVOR_WRONG_REGION");
  if(player.c.catalysts>std::numeric_limits<U>::max()-2)throw Error("FAVOR_LIMIT");
  player.c.catalysts+=2;favors["completed"]=1+count(favors,"completed");
  favors["note"]="驿使当面签收，你取回酬草两株。可用来炼丹、卖药或留待突破。";
 }else if(a=="Abandon"){
  favors["failed"]=1+count(favors,"failed");favors["note"]="你退还了驿书与托管的两株草，未领取报酬。";
 }else throw Error("UNKNOWN_ACTION");
 if(a=="Abandon"){auto it=byid.find(patron);if(it!=byid.end()&&people[it->second].c.alive)people[it->second].c.catalysts+=2;}
 clear(favors);note(player.region,favors["note"].get<std::string>(),cause);advance(1);
}
void Session::favor_check()const{
 auto check=[](bool c){if(!c)throw Error("SAVE_INVARIANT");};check(favors.is_object()&&favors.size()<=8);if(favors.empty())return;
 for(const auto& [k,v]:favors.items()){if(k=="note"){check(v.is_string()&&v.get_ref<const std::string&>().size()<=512);continue;}check(k=="completed"||k=="failed"||k=="to"||k=="from"||k=="patron"||k=="deadline"||k=="opened");check(v.is_number_unsigned());}
 check(count(favors,"completed")<=revision&&count(favors,"failed")<=revision);
 if(active(favors)){check(count(favors,"from")>=1&&count(favors,"from")<=32&&count(favors,"to")<=32&&count(favors,"from")!=count(favors,"to")&&byid.contains(count(favors,"patron"))&&count(favors,"deadline")>=tick&&count(favors,"deadline")<=cap&&count(favors,"opened")>0&&count(favors,"opened")<=serial);}
 else check(!favors.contains("from")&&!favors.contains("patron")&&!favors.contains("opened")&&!favors.contains("deadline")&&!favors.contains("to"));
}
J Session::paths_view(const J& c,const J& m)const{
 unsigned sites=0;for(unsigned i=1;i<=32;++i)if(atlas.page(i)||player.region==i)++sites;
 U practice=0,sold=0,talk=0;
 for(auto& rec:journal){const auto& a=rec.at("action");auto& p=rec.at("payload");if(a=="Cultivate")practice+=p.value("hours",U{});else if(a=="Trade"&&p.value("item",std::string{})=="elixir"&&p.value("side",std::string{})=="sell")++sold;else if(a=="Interact")++talk;}
 auto step=[](const char* label,U v,U threshold){return J{{"label",label},{"current",v},{"target",threshold}};};
 auto path=[](const char* id,const char* title,J steps){bool ok=true;for(auto& s:steps)ok&=s["current"]>=s["target"];return J{{"id",id},{"title",title},{"steps",std::move(steps)},{"complete",ok}};};
 return J::array({path("pilgrim","山河行脚",{step("实地踏勘（境）",sites,3),step("送达驿书（封）",count(favors,"completed"),1),step("累计吐纳（时）",practice,24)}),
 path("herbalist","炉边行医",{step("亲手炼丹（剂）",count(m,"brewed"),2),step("售出丹药（剂）",sold,1),step("走访异地（境）",sites,2)}),
 path("duelist","以武会友",{step("结束切磋（场）",count(c,"finished"),2),step("切磋获胜（场）",count(c,"wins"),1),step("与人交谈（次）",talk,1)})});
}
}
