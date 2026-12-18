#include "person_codec.hpp"
#include <iostream>
#include <stdexcept>
using namespace asc::slice;
namespace {
unsigned count{};
void ck(bool ok,int line){++count;if(!ok)throw std::runtime_error("person codec invariant at "+std::to_string(line));}
#define C(x) ck(static_cast<bool>(x),__LINE__)
void reject(const J& x){
    bool threw=false;try{(void)decode_person(x);}catch(const std::invalid_argument&){threw=true;}catch(const Error&){threw=true;}
    C(threw);
}
}
int main(){
 try{
    Session source(19);
    source.action("Interact",{{"npc",2}});
    J bad=source.authority().at("actors").front();
    C(bad.size()==38);auto p=decode_person(J::parse(bad.dump()));C(p.id==1);C(!p.social.relations.empty());
    auto v=bad;v[3]=-1;reject(v);
    v=bad;v[3]=1.0;reject(v);
    v=bad;v[8][0]=256;reject(v);
    v=bad;v[24][1]=0;reject(v);
    v=bad;v[21]="CULT1 1";reject(v);
    v=bad;v[29]=3;reject(v);
    v=bad;v.push_back(0);reject(v);
    v=bad;v[36]=J::array({J::array({2,101,0,3})});reject(v);
    v=bad;v[36]=J::array({J::array({3,-101,0,3})});reject(v);
    unsigned passages=0, actors=0, phases=0;
    for(auto hours:std::array<asc::U,6>{1,234,500,asc::cult::year,4*asc::cult::year,60*asc::cult::year}){
        source.advance(hours); // drive real statuses, generations, starvation and terminal states
        const auto emitted=source.authority();
        auto parsed=J::parse(emitted.dump());
        for(auto& record:parsed.at("actors")){
            auto a=decode_person(record);
            C(asc::cult::canonical(a.c)==record[21].get_ref<const std::string&>());
            C(a.id==record[0]&& a.region==record[3] && a.due==record[6]);
            if(a.passage){++passages;C(a.passage->path.nodes.front()==a.region);}
            if(a.id==1)source.player=std::move(a);
            else source.people.at(source.byid.at(a.id))=std::move(a);
            ++actors;
        }
        C(source.authority().dump()==parsed.dump());
        ++phases;
    }
    C(passages>0);
    std::cout<<"Person codec direct real-world decode: phases="<<phases<<" actors="<<actors
             <<" active passages="<<passages<<" checks="<<count<<"\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
