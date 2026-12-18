#include "ascension/atlas.hpp"
#include <charconv>
#include "ascension/kernel.hpp"
#include <algorithm>
#include <functional>
#include <limits>
#include <numeric>
#include <queue>
#include <sstream>
#include <locale>
#include <stdexcept>
#include <tuple>

namespace asc::map {
namespace {
constexpr Id N=32;
constexpr U bp=10000;
constexpr U maximum=std::numeric_limits<U>::max();
U add_sat(U a,U b) noexcept {return maximum-b<a?maximum:a+b;}
U mul_sat(U a,U b) noexcept {return a && b>maximum/a?maximum:a*b;}
template<class T> const T* lookup(const std::vector<T>& v,Id id) noexcept {
    return id!=0 && id<=v.size()?&v[id-1]:nullptr;
}
Pcg stream(U seed,U tag) {return Pcg::seeded(mix(seed^tag),mix(tag));}
Id delta(Id a,Id b){return a>b?a-b:b-a;}
Id node_end(const Route& r,Id at){return r.a==at?r.b:(r.b==at?r.a:0);}
Id travel_hours(const Route& r,Status s){return r.hours*(s==Status::slow?2U:1U)+r.transfer;}
struct Candidate{ Id a,b,cost,hours,transfer,capacity; };
struct Forest{
    std::array<Id,N+1> parent{};
    Forest(){std::iota(parent.begin(),parent.end(),0U);}
    Id find(Id a){while(parent[a]!=a){parent[a]=parent[parent[a]];a=parent[a];}return a;}
    bool join(Id a,Id b){a=find(a);b=find(b);if(a==b)return false;parent[b]=a;return true;}
};
constexpr std::array<const char*,8> prefixes={"云栖","青石","听泉","望舒","碧水","桐阴","苍松","明溪"};
constexpr std::array<const char*,5> terrains={"平原","林地","丘陵","湿地","山地"};
constexpr std::array<const char*,6> places={"聚落","泉眼","农田","灵脉","药圃","遗迹"};
constexpr std::array<const char*,4> resources={"水","口粮","灵气","药材"};
constexpr std::array<const char*,3> statuses={"open","slow","closed"};
template<class E,std::size_t S> const char* label(E e,const std::array<const char*,S>& vals){
    const auto i=static_cast<std::size_t>(e); return i<S?vals[i]:"unknown";
}
std::optional<Resource> kind_of(Place p){
    switch(p){case Place::spring:return Resource::water;case Place::farm:return Resource::grain;
    case Place::vein:return Resource::aura;case Place::garden:return Resource::herb;default:return std::nullopt;}
}
std::optional<Journey> begin(std::optional<Walk> path){
    if(!path || path->nodes.empty())return std::nullopt;
    Journey j; j.path=std::move(*path);j.node=j.path.nodes.front();
    j.phase=j.path.edges.empty()?Phase::arrived:Phase::moving;
    return j;
}
}
const char* name(Terrain t) noexcept{return label(t,terrains);}
const char* name(Resource t) noexcept{return label(t,resources);}
const char* name(Place t) noexcept{return label(t,places);}
const char* name(Status t) noexcept{return label(t,statuses);}

Map::Map(U seed):seed_(seed){
    // Four independent genesis streams; never consume gameplay RNGs at generation/query time.
    auto geo=stream(seed,0x4d3201);auto terrain=stream(seed,0x4d3202);
    auto place=stream(seed,0x4d3203);auto pool_rng=stream(seed,0x4d3204);
    std::array<Id,N> cells{};std::iota(cells.begin(),cells.end(),0U);
    for(Id n=N;n>1;--n)std::swap(cells[n-1],cells[geo.bounded(n)]);
    regions_.reserve(N);
    for(Id n=1;n<=N;++n){
        Region r;r.id=n;Id cell=cells[n-1];
        r.x=(cell%8)*16+geo.bounded(13);r.y=(cell/8)*16+geo.bounded(13);
        r.terrain=static_cast<Terrain>(terrain.bounded(5));
        r.name=n==spawn()?"白露药镇":std::string(prefixes[terrain.bounded(8)])+name(r.terrain)+std::to_string(n);
        regions_.push_back(std::move(r));
    }
    std::vector<Candidate> edges;
    for(Id a=1;a<=N;++a)for(Id b=a+1;b<=N;++b){
        const auto& f=regions_[a-1];const auto& t=regions_[b-1];Id d=delta(f.x,t.x)+delta(f.y,t.y);
        Id rough=(f.terrain==Terrain::mountain?1U:0U)+(t.terrain==Terrain::mountain?1U:0U);
        Id river=(f.terrain==Terrain::marsh)!=(t.terrain==Terrain::marsh)?1U:0U;
        edges.push_back({a,b,d+rough*4+river*2,1+d/7+rough,river,12+geo.bounded(29)});
    }
    std::sort(edges.begin(),edges.end(),[](auto l,auto r){return std::tie(l.cost,l.a,l.b)<std::tie(r.cost,r.a,r.b);});
    Forest forest;std::vector<Candidate> leftovers;
    auto add=[&](const Candidate& c,bool shortcut){
        Route r{static_cast<Id>(routes_.size()+1),c.a,c.b,c.hours,c.transfer,c.capacity,Status::open,1,shortcut};
        routes_.push_back(r);regions_[c.a-1].routes.push_back(r.id);regions_[c.b-1].routes.push_back(r.id);
    };
    for(auto c:edges){if(forest.join(c.a,c.b))add(c,false);else leftovers.push_back(c);}
    std::array<bool,N+1> used{};
    for(auto c:leftovers)if(!used[c.a]&&!used[c.b]){add(c,true);used[c.a]=used[c.b]=true;}
    auto place_at=[&](Region& r,Place p){
        Location l{static_cast<Id>(locations_.size()+1),r.id,p,0,r.name+"·"+name(p)};
        if(auto k=kind_of(p)){
            const Id cap=8+pool_rng.bounded(25);
            Pool q{static_cast<Id>(pools_.size()+1),r.id,l.id,*k,cap,1+pool_rng.bounded(cap),1+pool_rng.bounded(4),0,0,1};
            l.pool=q.id;pools_.push_back(q);
        }
        locations_.push_back(std::move(l));r.locations.push_back(locations_.back().id);
    };
    for(auto& r:regions_){
        std::array<Place,6> choices{Place::village,Place::spring,Place::farm,Place::vein,Place::garden,Place::ruin};
        Id count=2+place.bounded(4);
        if(r.id==spawn()){
            choices={Place::village,Place::garden,Place::farm,Place::vein,Place::spring};
            count=4; // authored onboarding geography, finite seeded stocks, no free inventory
        }else for(Id n=6;n>1;--n)std::swap(choices[n-1],choices[place.bounded(n)]);
        for(Id i=0;i<count;++i)place_at(r,choices[i]);
    }
    // Keep supplement deterministic if future geography/content removes every starting supply.
    for(auto p:{Place::farm,Place::vein}){
        const auto required=*kind_of(p);
        bool anywhere=std::any_of(pools_.begin(),pools_.end(),[&](const Pool& q){return q.kind==required&&q.stock>0;});
        if(!anywhere){auto spot=std::find_if(regions_.begin(),regions_.end(),[](const Region& r){return r.locations.size()<5;});
            if(spot==regions_.end())throw std::logic_error("MAP_REPAIR_NO_SLOT");
            place_at(*spot,p);repairs_.push_back("MISSING_SUPPLY:"+std::to_string(static_cast<int>(required))+":"+std::to_string(spot->id));}
    }
}
const Region* Map::region(Id id) const noexcept{return lookup(regions_,id);}
const Route* Map::route(Id id) const noexcept{return lookup(routes_,id);}
const Location* Map::location(Id id) const noexcept{return lookup(locations_,id);}
const Pool* Map::pool(Id id) const noexcept{return lookup(pools_,id);}
Id Map::first_pool(Id r,Resource kind)const noexcept{
    if(auto p=region(r))for(auto i:p->locations){auto q=locations_[i-1].pool;if(q&&pools_[q-1].kind==kind)return q;}
    return 0;
}
bool Map::set_status(Id edge,Status s){
    if(!route(edge)|| (s!=Status::open&&s!=Status::slow&&s!=Status::closed))return false;
    auto& r=routes_[edge-1];if(r.status==s)return false;
    r.status=s;r.version=add_sat(r.version,1);return true;
}
std::vector<Observation> Map::survey(Id id)const{
    std::vector<Observation> out;if(auto r=region(id))for(auto i:r->routes){const auto& e=routes_[i-1];out.push_back({i,e.status,e.version});}
    return out;
}
std::optional<Walk> Map::plan(Id from,Id to,const std::vector<Status>& status) const{
    if(!region(from)||!region(to))return std::nullopt;
    std::array<U,N+1> dist;dist.fill(maximum);
    std::array<Id,N+1> parent{};
    using State=std::pair<U,Id>;std::priority_queue<State,std::vector<State>,std::greater<>> q;
    dist[from]=0;q.emplace(0,from);
    while(!q.empty()){auto [d,v]=q.top();q.pop();if(d!=dist[v])continue;if(v==to)break;
        for(auto i:regions_[v-1].routes){
            auto s=status[i-1];if(s==Status::closed)continue;const auto& e=routes_[i-1];
            Id w=node_end(e,v);U nd=d+travel_hours(e,s);
            if(nd<dist[w]||(nd==dist[w]&&i<parent[w])){dist[w]=nd;parent[w]=i;q.emplace(nd,w);}
        }
    }
    if(dist[to]==maximum)return std::nullopt;
    Walk w;w.hours=dist[to];Id v=to;w.nodes.push_back(v);
    while(v!=from){Id i=parent[v];w.edges.push_back(i);v=node_end(routes_[i-1],v);w.nodes.push_back(v);}
    std::reverse(w.nodes.begin(),w.nodes.end());std::reverse(w.edges.begin(),w.edges.end());return w;
}
std::optional<Walk> Map::path(Id from,Id to)const{
    std::vector<Status> state;state.reserve(routes_.size());for(auto& e:routes_)state.push_back(e.status);
    return plan(from,to,state);
}
std::optional<Walk> Map::known_path(Id from,Id to,std::span<const Observation> known)const{
    std::vector<Status> status(routes_.size(),Status::closed);std::vector<U> versions(routes_.size());
    for(const auto& obs:known){
        if(!route(obs.edge)||!obs.version||(obs.status!=Status::open&&obs.status!=Status::slow&&obs.status!=Status::closed))continue;
        auto n=obs.edge-1;
        // A malformed equal-version conflict conservatively selects the more restrictive report.
        if(obs.version>versions[n]){versions[n]=obs.version;status[n]=obs.status;}
        else if(obs.version==versions[n])status[n]=std::max(status[n],obs.status);
    }
    return plan(from,to,status);
}
std::optional<Journey> Map::start_journey(Id from,Id to)const{return begin(path(from,to));}
std::optional<Journey> Map::start_journey(Id from,Id to,std::span<const Observation> k)const{return begin(known_path(from,to,k));}
Phase Map::advance_journey(Journey& j)const{
    if(j.phase!=Phase::moving)return j.phase;
    j.elapsed=add_sat(j.elapsed,1);
    if(j.leg>=j.path.edges.size()||j.path.nodes.size()!=j.path.edges.size()+1||
       j.node!=j.path.nodes[j.leg])return j.phase=Phase::blocked;
    const auto* e=route(j.path.edges[j.leg]);
    if(!e||!node_end(*e,j.node)||node_end(*e,j.node)!=j.path.nodes[j.leg+1]||e->status==Status::closed)return j.phase=Phase::blocked;
    if(!j.spent)j.budget=travel_hours(*e,e->status); // paid hours fixed on departure; closure interrupts
    if(++j.spent>=j.budget){j.node=j.path.nodes[j.leg+1];++j.leg;j.spent=0;j.budget=0;
        if(j.leg==j.path.edges.size())j.phase=Phase::arrived;}
    return j.phase;
}

Take Map::take(Id id,Id amount,U tick){
    if(!pool(id))return {false,"NO_POOL",0,0};
    if(!amount)return {false,"INVALID_AMOUNT",0,0};
    auto& q=pools_[id-1];
    if(q.stock<amount)return {false,"DEPLETED",0,add_sat(tick,24-tick%24)};
    q.stock-=amount;q.version=add_sat(q.version,1);return {true,"OK",amount,0};
}
std::vector<Allocation> Map::contest(Id id,std::span<const Intent> inputs,U tick){
    std::vector<Intent> claims(inputs.begin(),inputs.end());
    auto rank=[&](U a){return mix(seed_^mix(tick)^mix(a));};
    std::sort(claims.begin(),claims.end(),[&](auto a,auto b){return std::tuple(rank(a.actor),a.actor,a.amount)<std::tuple(rank(b.actor),b.actor,b.amount);});
    std::vector<Allocation> out;out.reserve(claims.size());
    for(std::size_t i=0;i<claims.size();){auto end=i+1;while(end<claims.size()&&claims[end].actor==claims[i].actor)++end;
        if(!claims[i].actor||end-i!=1){for(auto j=i;j<end;++j)out.push_back({claims[j].actor,{false,"INVALID_CLAIM",0,0}});}
        else out.push_back({claims[i].actor,take(id,claims[i].amount,tick)});
        i=end;
    }
    return out;
}
void Map::regrow(U days,Id season_bp){
    if(season_bp>20000)throw std::invalid_argument("SEASON_BP_RANGE");
    if(!days||!season_bp)return;
    for(auto& q:pools_){
        const U rate=U(q.base)*season_bp;
        const U required=U(q.capacity-q.stock)*bp-q.remainder;
        const U fill_days=(required+rate-1)/rate;
        const Id old=q.stock;
        if(days<fill_days){const U budget=days*rate+q.remainder;q.stock+=static_cast<Id>(budget/bp);q.remainder=static_cast<Id>(budget%bp);}
        else {const U tail=fill_days*rate-required;
            q.lost=add_sat(q.lost,add_sat(mul_sat(days-fill_days,rate),tail));
            q.stock=q.capacity;q.remainder=0;}
        q.version=add_sat(q.version,q.stock-old);
    }
}
std::string Map::topology()const{
    std::ostringstream out;out.imbue(std::locale::classic());out<<"mapgen-2.1 "<<seed_<<'\n';
    for(const auto& r:regions_)out<<"N "<<r.id<<' '<<r.x<<' '<<r.y<<' '<<static_cast<int>(r.terrain)<<' '<<r.name<<'\n';
    for(const auto& e:routes_)out<<"E "<<e.id<<' '<<e.a<<' '<<e.b<<' '<<e.hours<<' '<<e.transfer<<' '<<e.daily_capacity<<' '<<e.shortcut<<'\n';
    for(const auto& l:locations_)out<<"L "<<l.id<<' '<<l.region<<' '<<static_cast<int>(l.kind)<<' '<<l.pool<<' '<<l.name<<'\n';
    for(const auto& q:pools_)out<<"P "<<q.id<<' '<<q.region<<' '<<q.location<<' '<<static_cast<int>(q.kind)<<' '<<q.capacity<<' '<<q.base<<'\n';
    for(const auto& s:repairs_)out<<"F "<<s<<'\n';
    return out.str();
}
std::string Map::canonical()const{
    std::ostringstream out;out.imbue(std::locale::classic());out<<topology();
    for(auto& e:routes_)out<<"R "<<e.id<<' '<<static_cast<int>(e.status)<<' '<<e.version<<'\n';
    for(auto& q:pools_)out<<"S "<<q.id<<' '<<q.stock<<' '<<q.remainder<<' '<<q.lost<<' '<<q.version<<'\n';
    return out.str();
}
namespace {
class SnapshotReader {
public:
    SnapshotReader(std::string_view bytes,const char* error):bytes_(bytes),error_(error){}
    [[noreturn]] void fail()const{throw std::invalid_argument(error_);}
    bool empty()const noexcept{return bytes_.empty();}
    std::string_view line(){
        auto e=bytes_.find('\n');
        if(e==std::string_view::npos)fail();
        auto row=bytes_.substr(0,e);bytes_.remove_prefix(e+1);return row;
    }
    std::string_view token(){
        auto e=bytes_.find(' ');
        const auto n=e==std::string_view::npos?bytes_.size():e;
        if(!n)fail();
        auto t=bytes_.substr(0,n);bytes_.remove_prefix(n+(e==std::string_view::npos?0U:1U));return t;
    }
    void word(std::string_view expected){if(token()!=expected)fail();}
    template<class T> T number(){
        auto t=token();T val{};
        const auto [ptr,result]=std::from_chars(t.data(),t.data()+t.size(),val);
        if(result!=std::errc{}||ptr!=t.data()+t.size())fail();
        return val;
    }
    SnapshotReader row(){return SnapshotReader(line(),error_);}
    void finished()const{if(!empty())fail();}
private:
    std::string_view bytes_;
    const char* error_;
};
}
Map Map::restore(U seed,std::string_view bytes){
    constexpr const char* error="MAP_SNAPSHOT_INVALID";
    Map decoded(seed);
    const auto topology=decoded.topology();
    if(!bytes.starts_with(topology)||bytes.size()-topology.size()>65536)throw std::invalid_argument(error);
    SnapshotReader rd(bytes.substr(topology.size()),error);
    for(auto& e:decoded.routes_){
        auto row=rd.row();row.word("R");
        if(row.number<Id>()!=e.id)row.fail();
        const auto state=row.number<Id>();const auto ver=row.number<U>();row.finished();
        if(state>static_cast<Id>(Status::closed)||!ver||(ver==1&&state!=static_cast<Id>(Status::open)))row.fail();
        e.status=static_cast<Status>(state);e.version=ver;
    }
    for(auto& q:decoded.pools_){
        auto row=rd.row();row.word("S");
        if(row.number<Id>()!=q.id)row.fail();
        const auto stock=row.number<Id>(),rem=row.number<Id>();
        const auto lost=row.number<U>(),ver=row.number<U>();row.finished();
        if(stock>q.capacity||rem>=bp||(stock==q.capacity&&rem)||!ver||(ver==1&&stock!=q.stock))row.fail();
        q.stock=stock;q.remainder=rem;q.lost=lost;q.version=ver;
    }
    rd.finished();
    if(decoded.canonical()!=bytes)rd.fail();
    return decoded;
}
Notebook Notebook::restore(const Map& m,std::string_view bytes){
    constexpr const char* error="ATLAS_SNAPSHOT_INVALID";
    if(bytes.size()>65536)throw std::invalid_argument(error);
    SnapshotReader rd(bytes,error);
    if(rd.line()!="atlas-1")rd.fail();
    Notebook decoded;
    Id previous=0;
    while(!rd.empty()){
        auto row=rd.row();Page pg;
        pg.id=row.number<Id>();pg.tick=row.number<U>();pg.stock=row.number<Id>();pg.qi=row.number<Id>();
        auto r=m.region(pg.id);if(pg.id<=previous||!r)row.fail();
        row.word(r->name);row.word(map::name(r->terrain));row.finished();
        pg.name=r->name;pg.terrain=map::name(r->terrain);
        const auto herb=m.pool(m.first_pool(pg.id,Resource::herb));
        if(pg.stock>(herb?herb->capacity:0U))row.fail();
        for(auto edgeID:r->routes){
            auto ex=rd.row();const auto dst=ex.number<Id>(),id=ex.number<Id>(),state=ex.number<Id>();
            const auto version=ex.number<U>();ex.finished();
            const auto& e=*m.route(edgeID);
            if(id!=edgeID||dst!=node_end(e,pg.id)||state>static_cast<Id>(Status::closed)||!version||version>e.version||
               (version==1&&state!=static_cast<Id>(Status::open))||
               (version==e.version&&version!=maximum&&state!=static_cast<Id>(e.status)))ex.fail();
            pg.exits.push_back({dst,{id,static_cast<Status>(state),version}});
        }
        previous=pg.id;decoded.record(std::move(pg));
    }
    if(decoded.canonical()!=bytes)rd.fail();
    return decoded;
}
bool Map::valid()const{
    if(regions_.size()!=N||routes_.size()<N-1||routes_.size()>N-1+N/2)return false;
    Forest f;std::array<Id,N+1> shortcuts{};std::array<Id,N+1> degree{};
    std::array<std::array<bool,N+1>,N+1> unique{};
    for(std::size_t i=0;i<routes_.size();++i){const auto& e=routes_[i];
        if(e.id!=i+1||!region(e.a)||!region(e.b)||e.a>=e.b||unique[e.a][e.b]||!e.hours||!e.daily_capacity||!e.version)return false;
        unique[e.a][e.b]=true;++degree[e.a];++degree[e.b];f.join(e.a,e.b);
        if(e.shortcut&&(++shortcuts[e.a]>1||++shortcuts[e.b]>1))return false;
    }
    for(std::size_t i=0;i<regions_.size();++i){const auto& r=regions_[i];
        if(r.id!=i+1||f.find(r.id)!=f.find(spawn())||r.locations.size()<2||r.locations.size()>5||r.routes.size()!=degree[r.id])return false;
        for(auto id:r.routes)if(!route(id)||!node_end(*route(id),r.id))return false;
        for(auto id:r.locations)if(!location(id)||location(id)->region!=r.id)return false;
    }
    for(std::size_t i=0;i<locations_.size();++i){const auto& l=locations_[i];
        if(l.id!=i+1||!region(l.region)||static_cast<bool>(kind_of(l.kind))!=(l.pool!=0)||
           (l.pool&&(!pool(l.pool)||pool(l.pool)->location!=l.id)))return false;
    }
    for(std::size_t i=0;i<pools_.size();++i){const auto& q=pools_[i];
        if(q.id!=i+1||!location(q.location)||location(q.location)->region!=q.region||location(q.location)->pool!=q.id||
           kind_of(location(q.location)->kind)!=q.kind||!q.base||!q.version||q.stock>q.capacity||q.remainder>=bp||
           (q.stock==q.capacity&&q.remainder))return false;}
    return true;
}
} // namespace asc::map
