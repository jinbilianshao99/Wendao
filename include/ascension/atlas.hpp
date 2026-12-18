#pragma once
#include "ascension/map.hpp"
#include <algorithm>
#include <array>
#include <locale>
#include <sstream>
namespace asc::map {
// Only physically observed data enter these value objects. No Map reference retained.
struct ExitSeen { Id neighbor{}; Observation road{}; };
struct Page {
    Id id{}; U tick{}; std::string name,terrain; Id stock{},qi{};
    std::vector<ExitSeen> exits;
};
class Notebook {
public:
    static Notebook restore(const Map&,std::string_view canonical); // preserves historical observations
    // Called only for an actually present observer (or a detached local read projection).
    static Page capture(const Map& m,Id here,U tick,Id qi) {
        Page pg;if(auto r=m.region(here)){
            pg.id=here;pg.tick=tick;pg.name=r->name;pg.terrain=map::name(r->terrain);pg.qi=qi;
            if(auto p=m.pool(m.first_pool(here,Resource::herb)))pg.stock=p->stock;
            for(auto o:m.survey(here)){auto e=m.route(o.edge);pg.exits.push_back({e->a==here?e->b:e->a,o});}
        }return pg;
    }
    void record(Page pg){if(pg.id>0&&pg.id<pages_.size()&&pg.tick>=pages_[pg.id].tick)pages_[pg.id]=std::move(pg);}
    const Page* page(Id id)const noexcept{return id>0&&id<pages_.size()&&pages_[id].id?&pages_[id]:nullptr;}
    bool discovered(Id id,const Page& local)const{
        if(!id)return false;
        auto in=[id](const Page& p){return p.id==id||std::any_of(p.exits.begin(),p.exits.end(),[&](const ExitSeen& e){return e.neighbor==id;});};
        if(in(local))return true;
        return std::any_of(pages_.begin(),pages_.end(),in);
    }
    std::vector<Observation> roads(const Page& local)const{
        std::vector<Observation> observations;
        for(auto& pg:pages_)if(pg.id!=local.id)for(auto& e:pg.exits)observations.push_back(e.road);
        for(auto& e:local.exits)observations.push_back(e.road);
        return observations; // Map resolves duplicate edges by last observed route version
    }
    std::string canonical()const{
        std::ostringstream o;o.imbue(std::locale::classic());o<<"atlas-1\n";
        for(auto& pg:pages_)if(pg.id){o<<pg.id<<' '<<pg.tick<<' '<<pg.stock<<' '<<pg.qi<<' '<<pg.name<<' '<<pg.terrain<<'\n';
            for(auto& e:pg.exits)o<<e.neighbor<<' '<<e.road.edge<<' '<<int(e.road.status)<<' '<<e.road.version<<'\n';}
        return o.str();
    }
private:
    std::array<Page,33> pages_{};
};
}
