#include "ascension/worldbook.hpp"
#include <iostream>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

int main() {
 using namespace asc::slice;
 unsigned checks=0;
 auto req=[&](bool pass,const char* what){++checks;if(!pass)throw std::logic_error(what);};
 try{
   auto v=worldbook_view();req(v.at("name")=="沉璧川","world name");req(v.at("provinces").size()==4,"province count");
   req(v.at("history").size()==3,"history");
   req(v.at("sects").size()==3,"school count");
   req(worldbook_region(0).empty()&&worldbook_region(33).empty()&&worldbook_region(UINT64_MAX).empty(),"invalid ids");
   std::set<std::string> n,marks,schoolNames,roll,era;
   std::map<std::string,int> counts;
   std::set<std::uint64_t> hq;
   for(const auto& e:v.at("history"))req(era.insert(e.at("era").get<std::string>()).second&&!e.at("text").get<std::string>().empty(),"era text");
   for(const auto& p:v.at("provinces"))req(roll.insert(p.at("name").get<std::string>()).second&&!p.at("lore").get<std::string>().empty(),"province");
   for(const auto& s:v.at("sects")){
     auto id=s.at("region").get<std::uint64_t>();req(hq.insert(id).second,"duplicate HQ");
     req(schoolNames.insert(s.at("name").get<std::string>()).second,"duplicate school");
     req(worldbook_region(id).at("sect")==s.at("name"),"HQ backlink");
   }
   for(std::uint64_t i=1;i<=32;i++){
      auto r=worldbook_region(i);
      req(r.at("id")==i,"stable ID");
      req(n.insert(r.at("name").get<std::string>()).second,"duplicate name");
      req(marks.insert(r.at("landmark").get<std::string>()).second,"duplicate landmark");
      req(!r.at("lore").get<std::string>().empty(),"missing lore");
      auto p=r.at("province").get<std::string>();req(roll.contains(p),"province reference");++counts[p];
      req(r.contains("sect")==hq.contains(i),"HQ bijection");
      // The public static atlas must not reveal another region's live resources or discoveries.
      req(!r.contains("stock")&&!r.contains("routeOpen")&&!r.contains("ruins")&&!r.contains("npc"),"private-state field");
   }
   for(const auto& p:roll)req(counts.at(p)==8,"register size");
   req(hq==std::set<std::uint64_t>{1,6,16},"stable origin map");
   req(worldbook_region(1).at("name")=="白露药镇","spawn compatibility");
   v["history"].clear();req(worldbook_view().at("history").size()==3,"query contamination");
   std::cout<<checks<<" worldbook checks passed\n";
 } catch(const std::exception& e) {std::cerr<<"worldbook: "<<e.what()<<"\n";return 1;}
}
