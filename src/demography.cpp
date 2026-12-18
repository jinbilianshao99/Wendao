#include "ascension/demography.hpp"
#include <algorithm>
#include <tuple>
namespace asc::family {
bool eligible(const Adult& a,U tick){
    if(!a.id || !a.living || a.born>tick || (a.born && a.genesis_age) ||
       a.last_birth>tick || (a.last_birth && tick-a.last_birth<2*cult::year))return false;
    constexpr U floor=18*cult::year, ceiling=60*cult::year;
    const U elapsed=tick-a.born;
    // Closed lower and open upper age boundaries. Compare before summing to avoid overflow.
    if(elapsed>=ceiling || a.genesis_age>=ceiling-elapsed)return false;
    return a.genesis_age+elapsed>=floor;
}
bool household(const Adult& a,const Adult& b){
    if(!a.id || !b.id || a.id==b.id) return false;
    auto direct=[](const Adult& p,const Adult& c){return p.id==c.parent||p.id==c.other_parent;};
    if(direct(a,b)||direct(b,a))return false;
    for(auto first:{a.parent,a.other_parent})for(auto second:{b.parent,b.other_parent})
        if(first&&first==second)return false;
    // Existing couples stay paired. A pair of unattached residents may establish a new household.
    return (a.partner==b.id&&b.partner==a.id) || (!a.partner&&!b.partner);
}
std::optional<BirthPlan> plan(U tick,U region,U seed,U population,U pantry,std::span<const Adult> residents,U last_region_birth,U cap,U chance){
    if(!tick||tick%cult::month||!region||population<2||population>=cap||last_region_birth>=tick||chance>10000||!chance)return {};
    auto salt=mix(seed^mix(region)^mix(tick/cult::month)^0x46414d494c59ULL);
    auto draw=Pcg::seeded(salt,mix(region));
    if(draw.bounded(10000)>=chance)return {};
    std::vector<const Adult*> ranked;ranked.reserve(residents.size());
    for(const auto& a:residents)if(eligible(a,tick))ranked.push_back(&a);
    auto key=[&](const Adult* a){return std::tuple{a->partner?0:1,mix(a->id^salt),a->id};};
    std::sort(ranked.begin(),ranked.end(),[&](auto a,auto b){return key(a)<key(b);});
    for(std::size_t i=0;i<ranked.size();++i)for(std::size_t j=i+1;j<ranked.size();++j){
        auto a=ranked[i],b=ranked[j];if(!household(*a,*b))continue;
        if(a->id>b->id)std::swap(a,b);
        const U from_a=std::min(child_grain,a->food);
        const U from_b=std::min(child_grain-from_a,b->food);
        const U grant=child_grain-from_a-from_b;
        if(grant<=pantry)return BirthPlan{a->id,b->id,from_a,from_b,grant};
    }
    return {};
}
}
