// Test-only raw edge-table oracle; no writes or sim-state mutation.
#include "ascension/map.hpp"
#include <charconv>
#if defined(_WIN32)
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif
#include <iostream>
#include <string_view>
int main(int argc,char* argv[]){
    if(argc!=2)return 2;
#if defined(_WIN32)
    if(_setmode(_fileno(stdout),_O_BINARY)==-1)return 4;
#endif
    const std::string_view s(argv[1]);asc::map::U seed{};
    const auto [end,ec]=std::from_chars(s.data(),s.data()+s.size(),seed);
    if(ec!=std::errc{}||end!=s.data()+s.size())return 2;
    const asc::map::Map map(seed);
    if(!map.valid())return 3;
    for(const auto& e:map.routes())
        std::cout<<e.id<<' '<<e.a<<' '<<e.b<<' '<<e.hours<<' '<<e.transfer<<' '<<e.daily_capacity<<' '<<e.shortcut<<'\n';
}
