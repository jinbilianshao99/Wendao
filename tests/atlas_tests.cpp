#include "ascension/atlas.hpp"
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <stdexcept>
using namespace asc::map;
TEST_CASE("M5 notebook reveals no remote truths, keeps visits stale, only physical observations update belief","[M2][M5][atlas]"){
    Map world(101);Notebook book;const Id a=world.spawn();
    auto local=Notebook::capture(world,a,4,9500);REQUIRE_FALSE(local.exits.empty());
    const Id edge=local.exits.front().road.edge,b=local.exits.front().neighbor;
    auto herb=world.first_pool(a,Resource::herb);REQUIRE(herb);REQUIRE(local.stock>0);
    REQUIRE(book.discovered(b,local));REQUIRE_FALSE(book.page(b));bool hidden=false;
    for(Id i=1;i<=32;++i)if(!book.discovered(i,local)){hidden=true;REQUIRE_FALSE(book.page(i));}
    REQUIRE(hidden);book.record(local);const auto hash=book.canonical();
    REQUIRE(world.take(herb,1,4).ok);REQUIRE(world.set_status(edge,Status::closed));
    REQUIRE(book.canonical()==hash);REQUIRE(book.page(a)->stock==local.stock);REQUIRE(book.page(a)->tick==4);
    const auto old=book.roads(local);REQUIRE(world.known_path(a,b,old));
    auto fresh=Notebook::capture(world,a,10,8800); const auto newer=book.roads(fresh);
    REQUIRE(fresh.stock==local.stock-1);REQUIRE(fresh.qi==8800);REQUIRE_FALSE(world.known_path(a,b,newer));
    // Asking for a projection or planning from it must not mutate the notebook.
    CHECK(book.canonical()==hash);book.record(fresh);book.record(local);
    CHECK(book.page(a)->tick==10);CHECK(book.page(a)->stock==fresh.stock);CHECK_FALSE(book.page(b));
    // On actual arrival, the discovered neighbor becomes a genuine visit.
    auto there=Notebook::capture(world,b,19,9350);book.record(there);REQUIRE(book.page(b));
    CHECK(book.page(b)->tick==19);CHECK(book.page(a)->tick==10);CHECK_FALSE(book.page(99));
}

namespace {
std::string replacing_line(std::string old,std::string_view starts,std::string_view insert){
    auto pos=old.find(starts);
    REQUIRE(pos!=std::string::npos);
    const auto eol=old.find('\n',pos+1);
    REQUIRE(eol!=std::string::npos);
    old.replace(pos,eol-pos,insert);
    return old;
}
}
TEST_CASE("M5 direct map and notebook restoration preserves mutated and stale state without replaying days","[M2][M5][atlas][save]"){
    constexpr U seed=101;Map world(seed);Notebook history;
    auto a=world.spawn();auto local=Notebook::capture(world,a,12,9500);history.record(local);
    REQUIRE_FALSE(local.exits.empty());auto chosen=local.exits.front();const auto p=world.first_pool(a,Resource::herb);
    auto b=chosen.neighbor;history.record(Notebook::capture(world,b,37,9200));
    auto before=world.canonical(), first_glance=history.canonical();
    REQUIRE(world.take(p,world.pool(p)->stock,200).ok);
    world.regrow(1,1001);REQUIRE(world.pool(p)->remainder!=0);
    REQUIRE(world.set_status(chosen.road.edge,Status::closed));
    Map recovered=Map::restore(seed,world.canonical()); REQUIRE(recovered.valid());
    CHECK(recovered.canonical()==world.canonical());
    CHECK(recovered.canonical()!=before);
    CHECK(recovered.route(chosen.road.edge)->status==Status::closed);
    const auto journal=Notebook::restore(recovered,first_glance);
    CHECK(journal.canonical()==first_glance);
    REQUIRE(journal.page(a));REQUIRE(journal.page(b));
    CHECK(journal.page(a)->stock==local.stock); CHECK(journal.page(a)->tick==12);
    CHECK(journal.page(b)->tick==37);
    CHECK(journal.page(a)->exits.front().road.status==Status::open);
    CHECK(journal.page(a)->exits.front().road.version==1);
    CHECK(recovered.route(chosen.road.edge)->version==2);
    recovered.regrow(9999,1001);world.regrow(9999,1001);
    CHECK(recovered.canonical()==world.canonical());
    recovered.regrow(std::numeric_limits<U>::max(),20000);
    auto loaded=Map::restore(seed,recovered.canonical());
    CHECK(loaded.canonical()==recovered.canonical());
    CHECK(Notebook::restore(loaded,Notebook{}.canonical()).canonical()==Notebook{}.canonical());
}
TEST_CASE("M5 malformed and noncanonical map or notebook snapshot gets an atomic refusal","[M2][M5][atlas][save]"){
    constexpr U seed=101;Map world(seed);Notebook book;
    auto pg=Notebook::capture(world,world.spawn(),5,9000);book.record(pg);
    auto base=world.canonical(), notes=book.canonical(); auto ex=pg.exits.front();
    REQUIRE_THROWS_AS(Map::restore(seed,base.substr(0,base.size()-1)),std::invalid_argument);
    REQUIRE_THROWS_AS(Map::restore(seed+1,base),std::invalid_argument);
    REQUIRE_THROWS_AS(Map::restore(seed,base+"S 128 0 0 0 1\n"),std::invalid_argument);
    const auto bad_maps={
        replacing_line(base,"\nR 1 ","\nR 1 3 1"),
        replacing_line(base,"\nR 1 ","\nR 1 1 1"),
        replacing_line(base,"\nR 1 ","\nR 1 0 0"),
        replacing_line(base,"\nR 1 ","\nR 01 0 1"),
        replacing_line(base,"\nR 1 ","\nR 1 0 -1"),
        replacing_line(base,"\nS 1 ","\nS 1 4294967296 0 0 2"),
        replacing_line(base,"\nS 1 ","\nS 1 0 10000 0 2"),
        replacing_line(base,"\nS 1 ","\nS 1 0 0 18446744073709551616 2"),
        replacing_line(base,"\nS 1 ","\nS 1 0 0 0 1")
    };
    for(const auto& bad:bad_maps)CHECK_THROWS_AS(Map::restore(seed,bad),std::invalid_argument);
    std::string target="\n"+std::to_string(ex.neighbor)+" "+std::to_string(ex.road.edge)+" ";
    const auto bad_notes={
        notes.substr(0,notes.size()-1),notes+notes.substr(8),notes+"1 2 0 0 Fake Unknown\n",
        replacing_line(notes,"\n1 5 ","\n1 5 35 0 "+pg.name+" "+pg.terrain),
        replacing_line(notes,"\n1 5 ","\n1 5 0 0 Different "+pg.terrain),
        replacing_line(notes,target,target+"0 2"),
        replacing_line(notes,target,target+"2 1"),
        replacing_line(notes,target,"\n33 "+std::to_string(ex.road.edge)+" 0 1"),
        replacing_line(notes,target,"\n"+std::to_string(ex.neighbor)+" 999 0 1")
    };
    for(const auto& bad:bad_notes)CHECK_THROWS_AS(Notebook::restore(world,bad),std::invalid_argument);
    CHECK(world.canonical()==base);CHECK(book.canonical()==notes);
}
