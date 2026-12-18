#include "ascension/slice.hpp"
#include <stdexcept>
#include <iostream>
using namespace asc::slice;
void check(bool v,const char* m){if(!v)throw std::runtime_error(m);}
void refused(Session& s,const std::string& a,const J& p,const std::string& reason){auto h=s.hash();auto tick=s.tick,rev=s.revision;try{s.action(a,p);throw std::runtime_error("unexpected success");}catch(const Error& e){check(e.what()==reason,"wrong rejection");}check(h==s.hash()&&s.tick==tick&&s.revision==rev,"rejection mutated state");}
int main(){
 Session j(101);auto act=[&](auto n,J p=J::object()){j.action(n,p);};
 auto original=j.player.c.catalysts;auto stock=j.terrain.pool(j.terrain.first_pool(1,asc::map::Resource::herb))->stock;
 refused(j,"Deliver",J::object(),"NO_FAVOR");act("Commission",{{"npc",2}});
 check(j.favor_view()["active"]&&j.terrain.pool(j.terrain.first_pool(1,asc::map::Resource::herb))->stock+2==stock,"escrow");
 refused(j,"Deliver",J::object(),"FAVOR_WRONG_REGION");refused(j,"Commission",{{"npc",2}},"FAVOR_TAKEN");
 auto dest=j.favor_view().at("to").get<asc::U>();act("Move",{{"to",dest}});check(j.favor_view().at("ready"),"route");
 act("Deliver");check(j.player.c.catalysts==original+2&&j.favor_view()["completed"]==1,"reward");
 refused(j,"Deliver",J::object(),"NO_FAVOR");j.favor_check();
 Session expire(101);expire.action("Commission",{{"npc",2}});auto due=expire.favor_view().at("deadline").get<unsigned>();expire.advance(due);check(!expire.favor_view().at("active")&&expire.favor_view()["failed"]==1,"expired");
 Session whole(101),parts(101);whole.action("Commission",{{"npc",2}});parts.action("Commission",{{"npc",2}});
 whole.advance(240);for(int i=0;i<240;++i)parts.advance(1);
 check(whole.hash()==parts.hash(),"expiry must be independent of world time fragmentation");
 Session cancel(101);cancel.action("Commission",{{"npc",2}});cancel.action("Abandon",J::object());check(cancel.player.c.catalysts==original&&!cancel.favor_view().at("active"),"no free reward");cancel.favor_check();std::cout<<"escrow, movement, single claim, cancellation, expiry, rejection atomicity: PASS\n";
}
