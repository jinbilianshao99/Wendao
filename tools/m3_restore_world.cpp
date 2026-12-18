#include "ascension/slice.hpp"
#include <iostream>
int main(){
    asc::U count=0,pending=0,tombs=0;
    for(asc::U seed:{101,202}) {
        asc::slice::Session s(seed);
        for(unsigned y=0;y<=100;++y) {
            if(y)s.advance(asc::cult::year);
            auto check=[&](const auto& a) {
                ++count;pending += a.c.pending.cmd.kind!=asc::cult::Action::idle;tombs += !a.c.alive;
                const auto text=asc::cult::canonical(a.c);
                try{
                    if(auto q=asc::cult::restore(text);asc::cult::canonical(q)==text)return;
                    throw std::runtime_error("roundtrip differs");
                }catch(const std::exception& e){
                    std::cerr<<"seed "<<seed<<" year "<<y<<" actor "<<a.id<<" "<<e.what()<<" "<<text<<"\n";
                    throw;
                }
            };
            check(s.player);
            for(const auto& a:s.people)check(a);
        }
    }
    std::cout<<"Two deterministic 100-year worlds: "<<count<<" exact CULT1 roundtrips; "<<pending<<" in flight; "<<tombs<<" tombstones\n";
}
