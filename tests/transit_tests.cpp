#include "ascension/transit.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
namespace {
using namespace asc;
unsigned checks{};
void expect(bool x,int at){++checks;if(!x)throw std::runtime_error("transit invariant line "+std::to_string(at));}
#define E(e) expect(static_cast<bool>(e),__LINE__)
}
int main(){
 using namespace asc;
 try{
  for(map::U seed:{1u,19u,2027u}){
   map::Map m(seed);unsigned route_runs=0;
   for(const auto& e:m.routes())for(map::Status kind:{map::Status::open,map::Status::slow}){
    m.set_status(e.id,kind);map::Observation known{e.id,e.status,e.version};
    const auto arrival=[&](bool disrupt){
     const std::array<map::Observation,1> known_set{known};
     auto player=transit::plan(m,e.a,e.b,known_set);auto npc=transit::plan(m,e.a,known);
     E(player && npc);E(player->path.nodes==npc->path.nodes && player->path.edges==npc->path.edges);
     const auto eta=map::U(e.hours)*(kind==map::Status::slow?2u:1u)+e.transfer;
     E(player->path.hours==eta && npc->path.hours==eta);
     unsigned h=0;
     while(player->phase==map::Phase::moving && h<=eta){
        ++h;
        if(disrupt && h==2)m.set_status(e.id,map::Status::closed);
        E(transit::step(m,*player)==transit::step(m,*npc));
        E(player->node==npc->node && player->elapsed==npc->elapsed && player->spent==npc->spent);
     }
     if(disrupt && eta>=2){
        E(npc->phase==map::Phase::blocked && npc->node==e.a && npc->elapsed==2);m.set_status(e.id,kind);
        E(transit::step(m,*npc)==map::Phase::blocked && npc->node==e.a);
     }else E(npc->phase==map::Phase::arrived && npc->elapsed==eta && npc->node==e.b);
    };
    arrival(false);arrival(true);
    // A stale permitted report may produce a plan, but the actual first hour
    // rejects the closed edge for both parties without any secret rerouting.
    m.set_status(e.id,map::Status::closed);
    auto p=transit::plan(m,e.b,e.a,std::span<const map::Observation>(&known,1)),n=transit::plan(m,e.b,known);
    E(p && n);E(transit::step(m,*p)==map::Phase::blocked && transit::step(m,*n)==map::Phase::blocked);
    E(p->node==e.b && n->node==e.b);m.set_status(e.id,kind);++route_runs;
   }
   E(route_runs==2*m.routes().size());
   E(!transit::plan(m,1,map::Observation{0,map::Status::open,1}));
   E(!transit::plan(m,1,map::Observation{1,map::Status::open,0}));
  }
  std::cout<<"Shared player/NPC traversal PASS; checks="<<checks<<" seeds=3, every edge in both speed modes incl intermediate closure and stale departure\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return EXIT_FAILURE;}
}
