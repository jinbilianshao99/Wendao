#include "ascension/map.hpp"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <array>
#include <limits>
#include <queue>
#include <set>
#include <stdexcept>
#include <string_view>
using namespace asc::map;
namespace {
constexpr std::array<U,10> seeds{101,211,307,401,503,601,701,809,907,1009};
std::set<Id> bfs(const Map& m,Id from){
    std::queue<Id> todo;todo.push(from);std::set<Id> seen{from};
    while(!todo.empty()){auto n=todo.front();todo.pop();for(auto i:m.region(n)->routes){
        const auto& e=*m.route(i);if(e.status==Status::closed)continue;auto nxt=e.a==n?e.b:e.a;
        if(seen.insert(nxt).second)todo.push(nxt);}}
    return seen;
}
Id other(const Route& e,Id n){return e.a==n?e.b:e.a;}
}
TEST_CASE("T03 10 seeds have legal renewable supplies and undirected accessibility from every region","[M2][map]"){
    for(auto seed:seeds){CAPTURE(seed);Map m(seed);REQUIRE(m.valid());REQUIRE(m.regions().size()==32);
        REQUIRE(m.spawn()==1);REQUIRE(m.region(m.spawn())->name=="白露药镇");
        CHECK(m.canonical()==Map(seed).canonical());
        for(const auto& r:m.regions()){
            const auto reachable=bfs(m,r.id);REQUIRE(reachable.size()==32);CHECK(reachable.contains(m.spawn()));
            REQUIRE(r.locations.size()>=2);REQUIRE(r.locations.size()<=5);
            for(auto k:{Resource::grain,Resource::aura,Resource::herb,Resource::water}){
                const bool supplied=std::any_of(m.pools().begin(),m.pools().end(),[&](const auto& p){return p.kind==k&&reachable.contains(p.region)&&p.stock>0;});
                REQUIRE(supplied);}
        }
        for(const auto& q:m.pools()){
            REQUIRE(q.stock>0);REQUIRE(q.stock<=q.capacity);REQUIRE(m.location(q.location)->pool==q.id);}
        CHECK_FALSE(m.path(0,1));CHECK_FALSE(m.path(1,33));CHECK_FALSE(m.region(0));CHECK_FALSE(m.pool(0));
        REQUIRE(m.path(1,1));CHECK(m.path(1,1)->edges.empty());
    }
}
TEST_CASE("M2 weighted routes equal independent Floyd Warshall across slow and closed terrain","[M2][map]"){
    Map m(211);
    std::array<std::array<U,33>,33> cost{};constexpr U inf=999999;
    for(auto& row:cost)row.fill(inf);
    for(Id i=1;i<=32;++i)cost[i][i]=0;
    for(auto e:m.routes()){
        Status s=e.id%7==0?Status::closed:(e.id%3==0?Status::slow:Status::open);
        m.set_status(e.id,s);
        if(s!=Status::closed)cost[e.a][e.b]=cost[e.b][e.a]=U(e.hours)*(s==Status::slow?2U:1U)+e.transfer;
    }
    for(Id k=1;k<=32;++k)for(Id i=1;i<=32;++i)for(Id j=1;j<=32;++j)cost[i][j]=std::min(cost[i][j],cost[i][k]+cost[k][j]);
    for(Id i=1;i<=32;++i)for(Id j=1;j<=32;++j){auto p=m.path(i,j);
        if(cost[i][j]==inf){REQUIRE_FALSE(p);continue;} REQUIRE(p);REQUIRE(p->hours==cost[i][j]);
        REQUIRE(p->nodes.size()==p->edges.size()+1);REQUIRE(p->nodes.front()==i);REQUIRE(p->nodes.back()==j);
        for(std::size_t n=0;n<p->edges.size();++n){const auto& e=*m.route(p->edges[n]);REQUIRE(e.status!=Status::closed);REQUIRE(other(e,p->nodes[n])==p->nodes[n+1]);}
    }
}
TEST_CASE("T04 exactly one last herb allocated by repeatable rotating fair rank, not arrival order","[M2][map]"){
    const std::array<Intent,2> a{{{12,1},{23,1}}},b{{{23,1},{12,1}}};
    std::set<U> winners;
    for(U tick=1;tick<25;++tick){Map base(101);const auto p=base.first_pool(1,Resource::herb);REQUIRE(p);
        const auto n=base.pool(p)->stock;if(n>1)REQUIRE(base.take(p,n-1).ok);Map rev=base;
        const auto r=base.contest(p,a,tick);const auto s=rev.contest(p,b,tick);
        REQUIRE(r.size()==2);REQUIRE(r[0].actor==s[0].actor);CHECK(r[0].receipt.ok);
        CHECK(r[1].receipt.code==std::string_view("DEPLETED"));CHECK(r[1].receipt.next_renewal_tick==(tick/24+1)*24);
        winners.insert(r[0].actor);CHECK(base.pool(p)->stock==0);CHECK(base.canonical()==rev.canonical());}
    CHECK(winners.size()==2);
    Map m(101);auto original=m.canonical();auto p=m.first_pool(1,Resource::herb);
    CHECK_FALSE(m.take(0,1).ok);CHECK_FALSE(m.take(p,0).ok);CHECK_FALSE(m.take(p,255).ok);
    auto dup=m.contest(p,std::array<Intent,2>{{{7,1},{7,2}}},8);REQUIRE(dup.size()==2);
    CHECK_FALSE(dup[0].receipt.ok);CHECK_FALSE(dup[1].receipt.ok);CHECK(m.canonical()==original);
}
TEST_CASE("T04 finite knowledge and interrupted transit stay at last legal node without time reversal","[M2][map]"){
    Map m(101);auto home=m.spawn();auto seen=m.survey(home);
    auto chosen=std::find_if(seen.begin(),seen.end(),[&](auto o){return m.route(o.edge)->hours>1;});REQUIRE(chosen!=seen.end());
    const auto eid=chosen->edge, dst=other(*m.route(eid),home);
    REQUIRE_FALSE(m.known_path(home,dst,{}));auto j=m.start_journey(home,dst,std::span(&*chosen,1));REQUIRE(j);
    CHECK(m.advance_journey(*j)==Phase::moving);CHECK(j->node==home);CHECK(j->elapsed==1);
    auto ver=m.route(eid)->version;REQUIRE(m.set_status(eid,Status::closed));REQUIRE(m.route(eid)->version==ver+1);
    CHECK_FALSE(m.set_status(eid,Status::closed));REQUIRE(m.known_path(home,dst,std::span(&*chosen,1)));
    REQUIRE(m.advance_journey(*j)==Phase::blocked);CHECK(j->node==home);CHECK(j->elapsed==2);CHECK(m.advance_journey(*j)==Phase::blocked);CHECK(j->elapsed==2);
    std::array<Observation,2> mixed{*chosen,{eid,Status::closed,ver+1}};
    CHECK_FALSE(m.known_path(home,dst,mixed));std::reverse(mixed.begin(),mixed.end());CHECK_FALSE(m.known_path(home,dst,mixed));
    m.set_status(eid,Status::slow);auto fresh=m.survey(home);auto slow=m.start_journey(home,dst,fresh);REQUIRE(slow);
    auto budget=slow->path.hours;for(U i=0;i<budget;++i)m.advance_journey(*slow);
    CHECK(slow->phase==Phase::arrived);CHECK(slow->elapsed==budget);CHECK(slow->node==dst);
    CHECK_FALSE(m.set_status(0,Status::open));REQUIRE(m.valid());
}
TEST_CASE("T04 closure on second leg never returns to origin after first waypoint","[M2][map]"){
    Map m(401);std::optional<Journey> j;
    for(Id i=1;i<=32;++i){auto p=m.start_journey(1,i);if(p&&p->path.edges.size()>=2){j=p;break;}}
    REQUIRE(j);while(j->leg==0)REQUIRE(m.advance_journey(*j)==Phase::moving);
    const Id waypoint=j->node;const U spent=j->elapsed;REQUIRE(waypoint!=1);
    m.set_status(j->path.edges[1],Status::closed);
    CHECK(m.advance_journey(*j)==Phase::blocked);CHECK(j->node==waypoint);CHECK(j->elapsed==spent+1);
}
TEST_CASE("M2 regrowth finite resource fixed point remainder, overflow loss and batched equivalence","[M2][map]"){
    Map m(701);const auto p=m.first_pool(1,Resource::herb);
    REQUIRE(m.take(p,m.pool(p)->stock).ok);const auto base=m.pool(p)->base;
    m.regrow(1,1250);CHECK(m.pool(p)->stock==(base*1250)/10000);CHECK(m.pool(p)->remainder==(base*1250)%10000);
    const auto before=*m.pool(p);
    Map split=m;m.regrow(133,9876);for(Id d=0;d<133;++d)split.regrow(1,9876);CHECK(split.canonical()==m.canonical());
    REQUIRE(m.pool(p)->stock==m.pool(p)->capacity);CHECK(m.pool(p)->remainder==0);CHECK(m.pool(p)->lost>0);
    const auto& after=*m.pool(p);
    CHECK(U(before.stock)*10000 + before.remainder + U(133)*base*9876 ==
          U(after.stock)*10000 + after.remainder + after.lost - before.lost);
    const auto old=m.canonical();m.regrow(0);m.regrow(999,0);CHECK(m.canonical()==old);
    REQUIRE_THROWS_AS(m.regrow(1,20001),std::invalid_argument);CHECK(m.canonical()==old);
    m.regrow(std::numeric_limits<U>::max(),20000);CHECK(m.valid());
    for(auto& q:m.pools()){CHECK(q.stock==q.capacity);CHECK(q.lost==std::numeric_limits<U>::max());}
}
