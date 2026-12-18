#include "ascension/demography.hpp"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <limits>
namespace {
namespace f=asc::family; namespace c=asc::cult; using asc::U;
f::Adult adult(U id,U age=23){f::Adult a;a.id=id;a.genesis_age=age*c::year;a.living=true;return a;}
}
TEST_CASE("M3 household eligibility age, lifespan state and exact two-year cooldown"){
    f::Adult a=adult(5,0);a.born=c::month;
    CHECK_FALSE(f::eligible(a,a.born+18*c::year-1)); CHECK(f::eligible(a,a.born+18*c::year));
    CHECK(f::eligible(a,a.born+60*c::year-1));CHECK_FALSE(f::eligible(a,a.born+60*c::year));
    a=adult(5);a.last_birth=c::month;CHECK_FALSE(f::eligible(a,c::month+2*c::year-1));
    CHECK(f::eligible(a,c::month+2*c::year));a.living=false;CHECK_FALSE(f::eligible(a,c::month+2*c::year));
    a=adult(5);a.born=20;CHECK_FALSE(f::eligible(a,400));a=adult(6);a.genesis_age=std::numeric_limits<U>::max();
    CHECK_FALSE(f::eligible(a,std::numeric_limits<U>::max()));
}
TEST_CASE("M3 family excludes self, direct lineage, half-siblings and breaking an existing pair"){
    auto a=adult(7),b=adult(10);CHECK_FALSE(f::household(a,a));CHECK(f::household(a,b));
    b.other_parent=7;CHECK_FALSE(f::household(a,b));CHECK_FALSE(f::household(b,a));b.other_parent=0;
    a.parent=8;b.other_parent=8;CHECK_FALSE(f::household(a,b));b.other_parent=0;
    a.partner=12;CHECK_FALSE(f::household(a,b));a.partner=10;CHECK_FALSE(f::household(a,b));
    b.partner=7;CHECK(f::household(a,b));
}
TEST_CASE("M3 monthly region transaction respects grain source, capacity, idempotency and partition"){
    std::vector<f::Adult> h{adult(1),adult(2)};
    h[0].food=5;h[1].food=6;
    const U t=c::month;
    auto probe=[&](U time,U pop,U grain,U last,U chance=10000){
        return f::plan(time,1,99,pop,grain,h,last,52,chance);
    };
    CHECK_FALSE(probe(0,51,19,0));CHECK_FALSE(probe(t-1,51,19,0));CHECK_FALSE(probe(t+1,51,19,0));
    CHECK_FALSE(probe(t,52,19,0));CHECK_FALSE(probe(t,51,18,0));
    auto p=probe(t,51,19,0);REQUIRE(p.has_value());CHECK(p->first==1);CHECK(p->second==2);
    CHECK(p->from_first==5);CHECK(p->from_second==6);CHECK(p->from_pantry==19);
    CHECK(p->from_first+p->from_second+p->from_pantry==30);CHECK_FALSE(probe(t,51,19,t));
    std::reverse(h.begin(),h.end());CHECK(probe(t,51,19,0)==p);
    CHECK_FALSE(probe(t,51,19,0,0));CHECK_FALSE(probe(t,51,19,0,10001));
    h[0].last_birth=t;CHECK_FALSE(probe(2*t,51,19,t));h[0].last_birth=0;
    h[1].living=false;CHECK_FALSE(probe(t,51,19,0));
}
TEST_CASE("M3 month-keyed births have both early opportunities and misses; no fixed child quota"){
    std::array h{adult(1),adult(2)};unsigned yes=0,no=0;
    for(U seed=1;seed<=256;++seed){
        auto p=f::plan(c::month,1,seed,2,100,h);
        CHECK(p==f::plan(c::month,1,seed,2,100,h));
        if(p)++yes;else ++no;
    }
    CHECK(yes>0);CHECK(no>0);
}
