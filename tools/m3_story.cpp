// Deterministic reproducible domain walkthrough, not the player-facing game executable.
#include "ascension/cultivation.hpp"
#include <iostream>
namespace c=asc::cult;
void show(c::Cultivator& s, asc::U tick){
    auto r=c::advance_to(s,tick);
    for(unsigned i=0;i<r.count;++i){
        auto& e=r.events[i];std::cout<<"t="<<e.tick<<" action="<<e.request<<" event="<<c::name(e.kind)
          <<" hours="<<e.actual_hours<<" q="<<e.before_q<<"->"<<e.after_q<<" realm="<<c::name(e.realm)
          <<" materials_committed="<<e.materials<<" chance_bp="<<e.chance_bp;
        if(e.has_roll)std::cout<<" roll_bp="<<e.roll_bp;
        std::cout<<"\n";
    }
}
int main(){
    auto s=c::create(41,80,0,1);s.root_bp=12000;s.foundation_bp=7000;
    std::cout<<"start actor="<<s.id<<" root_bp="<<s.root_bp<<" catalysts="<<s.catalysts<<"\n";
    if(c::begin_practice(s,1,6,c::Manual::breath,12500,8000)!=c::Code::ok)return 1;
    show(s,6);
    std::cout<<"early promotion="<<c::name(c::begin_breakthrough(s,2))<<" catalysts="<<s.catalysts<<"\n";
    if(c::seek_teacher(s,3,true)!=c::Code::ok)return 2;
    show(s,12);
    if(c::begin_practice(s,4,3,c::Manual::breath,12500,8000)!=c::Code::ok)return 3;
    show(s,15);
    if(c::begin_breakthrough(s,5,1000)!=c::Code::ok)return 4;
    std::cout<<"resend="<<c::name(c::begin_breakthrough(s,5,1000))<<" catalysts="<<s.catalysts<<"\n";
    show(s,16);
    std::cout<<"attempts="<<s.attempts<<" spent="<<s.spent<<" catalysts="<<s.catalysts<<"\n";
    return c::valid(s)?0:5;
}
