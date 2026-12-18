#include "ascension/cultivation.hpp"
#include <catch2/catch_test_macros.hpp>
#include <algorithm>
#include <limits>
#include <stdexcept>

namespace {
namespace c=asc::cult;
using asc::U;

c::Cultivator ready(bool win=true){
    auto s=c::create(41,80,0,8); s.root_bp=12000; s.foundation_bp=7000;
    s.teacher_bp=500; s.progress_q=100;
    // Pick a stream before admission so the production, unbiased draw hits the target branch.
    for(U i=0;i<1024;++i){
        auto p=asc::Pcg::seeded(i,19);auto copy=p;
        if((copy.bounded(10000)<5500)==win){s.rng=p;return s;}
    }
    throw std::logic_error("could not choose deterministic fixture");
}
}
TEST_CASE("M3 R05 stable six-hour practice is exactly 72q and locks competing actions"){
    auto s=ready();s.progress_q=0;
    REQUIRE(c::begin_practice(s,1,6,c::Manual::breath,12500,8000)==c::Code::ok);
    REQUIRE(c::begin_rest(s,2,1)==c::Code::busy);
    auto a=c::advance_to(s,5);
    CHECK(a.count==0);CHECK(s.progress_q==60);CHECK(s.fatigue_bp==1000);
    auto b=c::advance_to(s,6);
    REQUIRE(b.count==1);CHECK(b.events[0].kind==c::Outcome::practice_done);
    CHECK(b.events[0].actual_hours==6);CHECK(b.events[0].before_q==0);
    CHECK(b.events[0].after_q==72);CHECK(s.remainder[0]==0);
    CHECK(c::valid(s));CHECK(c::begin_practice(s,1,6,c::Manual::breath,12500,8000)==c::Code::duplicate);
}
TEST_CASE("M3 R05 bulk integration equals independent hour by hour integer reference across fatigue knots"){
    for(unsigned fatigue:{0U,5799U,5800U,5801U,5999U,6000U,6001U,9999U,10000U})
    for(unsigned spirit:{4000U,4001U,5800U,8000U,10000U})
    for(U hours:{U{1},U{2},U{31},U{32},U{719},U{720}}){
        auto s=ready();s.root_bp=14321;s.fatigue_bp=fatigue;s.progress_q=19;s.remainder[0]=97348711;
        U raw=s.remainder[0],q=s.progress_q; unsigned f=fatigue;
        for(U h=0;h<hours;++h){
            const unsigned sp=f>6000?std::max(4000U,spirit-1000):spirit;
            raw+=10ULL*14321*13197*sp;q+=raw/c::denominator;raw%=c::denominator;
            f=std::min(10000U,f+200);
        }
        REQUIRE(c::begin_practice(s,501,hours,c::Manual::breath,13197,spirit)==c::Code::ok);
        auto segmented=s;for(U h=1;h<=hours;++h)c::advance_to(segmented,h);
        auto r=c::advance_to(s,hours);
        REQUIRE(r.count==1);CHECK(q==s.progress_q);CHECK(raw==s.remainder[0]);
        CHECK(f==s.fatigue_bp);CHECK(c::canonical(s)==c::canonical(segmented));
    }
}
TEST_CASE("M3 R05 different manuals keep independent remainders and rest has exact boundaries"){
    auto s=ready();s.root_bp=10001;s.progress_q=0;
    REQUIRE(c::begin_practice(s,1,1,c::Manual::breath,10103,9011)==c::Code::ok);
    c::advance_to(s,1);const U breath=s.remainder[0];CHECK(breath!=0);
    REQUIRE(c::begin_practice(s,2,1,c::Manual::stillness,10103,9011)==c::Code::ok);
    c::advance_to(s,2);CHECK(s.remainder[0]==breath);CHECK(s.remainder[1]!=0);CHECK(s.remainder[1]!=breath);
    s.fatigue_bp=501;REQUIRE(c::begin_rest(s,3,2)==c::Code::ok);
    c::advance_to(s,3);CHECK(s.fatigue_bp==1);
    auto t=c::advance_to(s,4);CHECK(t.events[0].kind==c::Outcome::rested);CHECK(s.fatigue_bp==0);
}
TEST_CASE("M3 R05 T05 all four gates and lifespan grants exact for equality, below and above"){
    const U gates[]={100,800,3600,14400}, years[]={20,80,250,600};
    for(unsigned k=0;k<4;++k)for(int off:{-1,0,1}){
        auto s=ready();s.realm=static_cast<c::Realm>(k);s.progress_q=gates[k]-1+static_cast<unsigned>(off+1);
        const U exp=s.expires;const auto old=s.rng;
        auto before=c::canonical(s);const auto r=c::begin_breakthrough(s,41,1000);
        if(off<0){CHECK(r==c::Code::insufficient);CHECK(c::canonical(s)==before);continue;}
        REQUIRE(r==c::Code::ok);CHECK(s.rng==old);REQUIRE(s.catalysts==7);CHECK(s.spent==1);
        auto t=c::advance_to(s,1);
        REQUIRE(t.count==1);CHECK(t.events[0].kind==c::Outcome::success);CHECK(t.events[0].materials==1);
        CHECK(t.events[0].chance_bp==5500);CHECK(t.events[0].has_roll);CHECK(t.events[0].roll_bp<5500);
        CHECK(s.realm==static_cast<c::Realm>(k+1));CHECK(s.progress_q==0);
        CHECK(s.cooldown_until==25);CHECK(s.expires==exp+years[k]*c::year);CHECK(c::valid(s));
    }
    auto s=ready();s.realm=c::Realm::soul;
    CHECK(c::begin_breakthrough(s,1)==c::Code::pinnacle);CHECK(c::threshold(s.realm)==0);
    CHECK(c::chance_bp(4999,0,0)==4999);CHECK(c::chance_bp(7000,500,1000)==5500);
    CHECK(c::chance_bp(0,0,10000)==1000);CHECK(c::chance_bp(10000,9000,0)==9000);
}
TEST_CASE("M3 R06 NO DRAW and NO mutation on rejected attempts, repeated or conflicting IDs"){
    auto s=ready();s.catalysts=0;auto raw=c::canonical(s);
    REQUIRE(c::begin_breakthrough(s,1,1000)==c::Code::material);CHECK(c::canonical(s)==raw);
    s.catalysts=8;REQUIRE(c::begin_breakthrough(s,1,1000)==c::Code::ok);
    auto admitted=c::canonical(s);
    REQUIRE(c::begin_breakthrough(s,1,1000)==c::Code::duplicate);
    REQUIRE(c::begin_rest(s,1,6)==c::Code::conflict);
    REQUIRE(c::begin_rest(s,2,6)==c::Code::busy);CHECK(c::canonical(s)==admitted);
    c::advance_to(s,1);auto done=c::canonical(s);
    CHECK(c::begin_breakthrough(s,1,1000)==c::Code::duplicate);
    CHECK(c::begin_breakthrough(s,2,1000)==c::Code::cooldown);CHECK(c::canonical(s)==done);
    REQUIRE(c::begin_rest(s,2,1)==c::Code::ok);c::advance_to(s,2);
    CHECK(c::begin_breakthrough(s,1,1000)==c::Code::stale_id);CHECK(s.spent==1);
}
TEST_CASE("M3 R06 failure accounting, injury, cooldown and inclusive recovery hours"){
    auto s=ready(false);s.progress_q=103;REQUIRE(c::begin_breakthrough(s,1,1000)==c::Code::ok);
    auto result=c::advance_to(s,1);auto e=result.events[0];CHECK(e.kind==c::Outcome::failed);
    CHECK(e.has_roll);CHECK(e.roll_bp>=5500);CHECK(e.materials==1);CHECK(e.after_q==82);
    CHECK(s.progress_q==82);CHECK(s.injured_until==49);CHECK(s.cooldown_until==73);
    CHECK(c::begin_breakthrough(s,2)==c::Code::injured);c::advance_to(s,48);
    CHECK(c::begin_breakthrough(s,2)==c::Code::injured);c::advance_to(s,49);
    CHECK(c::begin_breakthrough(s,2)==c::Code::cooldown);c::advance_to(s,72);
    CHECK(c::begin_breakthrough(s,2)==c::Code::cooldown);c::advance_to(s,73);
    CHECK(c::begin_breakthrough(s,2)==c::Code::insufficient);CHECK(c::valid(s));
    CHECK(s.attempts==1);CHECK(s.failures==1);CHECK(s.spent+s.catalysts==8);
}
TEST_CASE("M3 R06 death-first expiration minus one, at expiry, plus one; commitment never refunded"){
    auto s=ready();s.expires=3;
    auto announced=c::advance_to(s,2);CHECK(s.alive);CHECK(announced.warning_count==1);
    const auto old=s.rng;REQUIRE(c::begin_breakthrough(s,77,1000)==c::Code::ok);
    auto same=c::advance_to(s,3);REQUIRE(same.count==1);const auto& e=same.events[0];
    CHECK(e.kind==c::Outcome::died);CHECK(e.tick==3);CHECK(e.request==77);CHECK(e.actual_hours==0);
    CHECK_FALSE(e.has_roll);CHECK(s.rng==old);CHECK(s.realm==c::Realm::mortal);CHECK(s.expires==3);
    CHECK(s.spent==1);CHECK(s.catalysts==7);CHECK(s.interrupted==1);CHECK(c::valid(s));
    auto frozen=c::canonical(s);CHECK(c::begin_practice(s,78,1)==c::Code::dead);
    CHECK(c::begin_rest(s,78,1)==c::Code::dead);CHECK(c::begin_breakthrough(s,77,1000)==c::Code::dead);
    CHECK(c::seek_teacher(s,78,true)==c::Code::dead);CHECK(c::canonical(s)==frozen);
    auto after=c::advance_to(s,4);CHECK(after.count==0);CHECK(c::valid(s));
    auto early=ready();early.expires=4;c::advance_to(early,2);REQUIRE(c::begin_breakthrough(early,2,1000)==c::Code::ok);
    auto a=c::advance_to(early,3);CHECK(a.events[0].kind==c::Outcome::success);CHECK(early.expires>4);
}
TEST_CASE("M3 R06 long skip preserves ordering, warning before lifespan expiry, and no lost warnings after promotion"){
    auto s=ready();s.expires=5;const auto expected=5+20*c::year;
    REQUIRE(c::begin_breakthrough(s,1,1000)==c::Code::ok);
    auto run=c::advance_to(s,expected+9);REQUIRE(run.count==2);REQUIRE(run.warning_count==2);
    CHECK(run.warning_ticks[0]==0);CHECK(run.warning_ticks[1]==expected-c::month);
    CHECK(run.events[0].kind==c::Outcome::success);CHECK(run.events[1].kind==c::Outcome::died);
    CHECK(run.events[1].tick==expected);CHECK_FALSE(s.alive);CHECK(c::valid(s));
    auto pre=ready();pre.expires=1000;auto t1=c::advance_to(pre,279);CHECK_FALSE(t1.warned);
    auto t2=c::advance_to(pre,280);CHECK(t2.warned);CHECK(t2.warning_tick==280);
    auto t3=c::advance_to(pre,998);CHECK_FALSE(t3.warned);
    REQUIRE(c::begin_practice(pre,2,5)==c::Code::ok);auto t4=c::advance_to(pre,1001);
    CHECK(t4.events[0].actual_hours==1);CHECK(t4.events[0].kind==c::Outcome::died);
    CHECK(t4.events[0].after_q>t4.events[0].before_q);
}
TEST_CASE("M3 SeekTeacher needs a real opportunity; capped assistance, no blocked clock or rerolls"){
    auto s=ready();s.teacher_bp=0;auto saved=c::canonical(s);
    CHECK(c::seek_teacher(s,1,false)==c::Code::teacher_unavailable);CHECK(c::canonical(s)==saved);
    auto rng=s.rng;REQUIRE(c::seek_teacher(s,1,true)==c::Code::ok);
    auto r=c::advance_to(s,6);REQUIRE(r.count==1);CHECK(r.events[0].kind==c::Outcome::taught);
    CHECK(s.teacher_bp==500);REQUIRE(c::seek_teacher(s,2,true)==c::Code::ok);c::advance_to(s,12);
    CHECK(s.teacher_bp==1000);CHECK(c::seek_teacher(s,3,true)==c::Code::teacher_unavailable);CHECK(rng==s.rng);
}
TEST_CASE("M3 genesis is deterministic and validates inputs; actor streams independent"){
    auto a=c::create(1,123),b=c::create(1,123),d=c::create(2,123);CHECK(c::canonical(a)==c::canonical(b));
    CHECK_FALSE(a.rng==d.rng);CHECK(c::valid(a));CHECK((a.expires%c::year)==0);
    CHECK(a.expires>=60*c::year);CHECK(a.expires<=90*c::year);
    CHECK_THROWS_AS(c::create(0,123),std::invalid_argument);
    CHECK_THROWS_AS(c::create(1,123,std::numeric_limits<U>::max()),std::invalid_argument);
    auto saved=c::canonical(a);
    CHECK(c::begin_practice(a,1,0)==c::Code::invalid);
    CHECK(c::begin_practice(a,1,721)==c::Code::invalid);
    CHECK(c::begin_practice(a,1,3,c::Manual::breath,5000,9000)==c::Code::invalid);
    CHECK(c::begin_practice(a,0,1)==c::Code::invalid);
    CHECK(c::begin_practice(a,1,2,static_cast<c::Manual>(71))==c::Code::invalid);CHECK(c::canonical(a)==saved);
    c::advance_to(a,4);CHECK_THROWS_AS(c::advance_to(a,3),std::invalid_argument);
}
TEST_CASE("M3 CULT1 restore roundtrip preserves canonical bytes and action state"){
    auto s=ready();s.progress_q=0;s.catalysts=std::numeric_limits<U>::max();
    auto resume=[](const auto& x){auto bytes=c::canonical(x);auto decoded=c::restore(bytes);
        CHECK(c::canonical(decoded)==bytes);return decoded;};
    resume(s);
    REQUIRE(c::begin_practice(s,19,41,c::Manual::stillness,11537,9103)==c::Code::ok);
    c::advance_to(s,33);REQUIRE(s.remainder[1]!=0);
    auto pending=resume(s);CHECK(pending.pending.cmd==s.pending.cmd);
    CHECK(c::begin_rest(pending,20,4)==c::Code::busy);
    auto a=c::advance_to(s,41),b=c::advance_to(pending,41);
    CHECK(a.events[0].after_q==b.events[0].after_q);CHECK(c::canonical(s)==c::canonical(pending));
    REQUIRE(c::begin_rest(s,20,4)==c::Code::ok);s=resume(s);c::advance_to(s,45);
    REQUIRE(c::seek_teacher(s,21,true)==c::Code::ok);s=resume(s);c::advance_to(s,51);resume(s);
    c::advance_to(s,std::numeric_limits<U>::max());CHECK_FALSE(s.alive);resume(s);
}
TEST_CASE("M3 CULT1 pending breakthrough roundtrip preserves RNG and exactly-once catalyst"){
    for(bool win:{false,true}){
        auto s=ready(win);REQUIRE(c::begin_breakthrough(s,7,1000)==c::Code::ok);
        auto loaded=c::restore(c::canonical(s));CHECK(s.rng==loaded.rng);
        CHECK(c::begin_breakthrough(loaded,7,1000)==c::Code::duplicate);
        CHECK(loaded.catalysts==7);CHECK(loaded.spent==1);
        auto expected=c::advance_to(s,1);auto resumed=c::advance_to(loaded,1);
        CHECK(expected.events[0].roll_bp==resumed.events[0].roll_bp);
        CHECK(expected.events[0].kind==resumed.events[0].kind);
        CHECK(c::canonical(loaded)==c::canonical(s));
        loaded=c::restore(c::canonical(loaded));CHECK(c::canonical(loaded)==c::canonical(s));
    }
}
TEST_CASE("M3 CULT1 damaged snapshots reject instead of partially restoring"){
    auto s=ready();REQUIRE(c::begin_breakthrough(s,7,1000)==c::Code::ok);
    auto text=c::canonical(s);
    for(const auto& bad:std::vector<std::string>{
        "", "CULT0"+text.substr(5), text+" ", text+" 0", text+"\n", text.substr(0,text.size()-1), text+std::string(1000,'1')})
        CHECK_THROWS_AS(c::restore(bad),std::invalid_argument);
    auto at_field=[&](std::size_t field,std::string value){
        auto first=text.find(' ')+1;
        for(std::size_t i=0;i<field;++i)first=text.find(' ',first)+1;
        auto end=text.find(' ',first);
        auto bad=text;bad.replace(first,end==std::string::npos?end:end-first,value);
        return bad;
    };
    for(const auto& [i,value]:std::vector<std::pair<std::size_t,std::string>>{
        {0,"0"},{0," 41"},{0,"041"},{0,"+41"},{0,"-41"},{0,"41x"},{1,"18446744073709551616"},
        {2,"0"},{3,"2"},{4,"2"},{5,"9"},{6,"4999"},{10,"0"},{11,"1000000000000"},{16,"0"},
        {18,"1"},{22,"2"},{24,"6"},{26,"2"},{29,"9980"},{30,"1"},{31,"0"},{32,"99"},{33,"5501"},{34,"8"}})
        CHECK_THROWS_AS(c::restore(at_field(i,value)),std::invalid_argument);
    auto empty_pending=ready();text=c::canonical(empty_pending);
    CHECK_THROWS_AS(c::restore(at_field(30,"1")),std::invalid_argument);
    CHECK_THROWS_AS(c::restore(at_field(34,"1")),std::invalid_argument);
}
