#include "ascension/slice.hpp"
#include <iostream>
#include <set>
using namespace asc::slice;
int main(){try{
 for(unsigned seed : {101,211,503}){
  Session s(seed);auto h=s.hash();auto snap=s.snapshot();if(s.hash()!=h)throw Error("read-mutated");
  const auto& regions=snap.at("regions");
  if(regions.size()!=32 || snap.at("worldbook").at("sects").size()!=3)throw Error("bad scale");
  std::set<std::string> prov,publicPlaces; unsigned reachable=0;
  for(auto&r:regions){
   publicPlaces.insert(r.at("publicName").get<std::string>());prov.insert(r.at("province").get<std::string>());
   if(!r.at("known").get<bool>() && (r.at("stock")!=-1||r.at("qi")!=-1||r.at("name")!=""||r.at("lore")!=""||r.at("landmark")!=""))throw Error("fog leaked");
   if(r.at("travelHours").is_null()){if(!r.at("travelPath").empty())throw Error("bad path");continue;}
   if(r.at("travelHours")<=0 || r.at("travelPath").front()!=1 ||r.at("travelPath").back()!=r.at("id"))throw Error("bad preview");
   Session m(seed);m.action("Move",{{"to",r.at("id")}});if(m.player.region!=r.at("id")||m.tick!=r.at("travelHours"))throw Error("preview != travel");
   ++reachable;
  }
  if(publicPlaces.size()!=32 || prov.size()!=4 || !reachable)throw Error("districts or exits");
 }std::cout<<"world projection: 3 seeds; stock fog, atlas routes vs actual travel and pure queries OK\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
