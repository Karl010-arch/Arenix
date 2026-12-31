#include "arenix.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <string>
#include <vector>

using Clock=std::chrono::steady_clock;
using arenix::Arena;
struct alignas(64) Record {
    std::uint64_t value;
    std::uint64_t padding[7]{};
    explicit Record(std::uint64_t v=0):value(v){}
};
static_assert(sizeof(Record)==64);
volatile std::uint64_t sink=0;
double ms(Clock::time_point start) {
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
double median(std::vector<double> samples) {
    std::sort(samples.begin(),samples.end());
    return samples[samples.size()/2];
}
void print_stats(const Arena& a) {
    const auto s=a.stats();
    std::cout<<"blocks="<<s.blocks<<" reserved="<<s.reserved
             <<" requested="<<s.requested<<" padding="<<s.padding
             <<" unused="<<s.unused()<<" allocations="<<s.allocations
             <<" peak_requested="<<s.peak_requested<<" bytes\n";
}
void demo() {
    std::cout<<"\n=== ARENIX | allocation and reuse ===\n";
    Arena arena(256);
    auto* a=arena.make<std::uint32_t>(42);
    auto* b=arena.make<Record>(123);
    auto alignment=reinterpret_cast<std::uintptr_t>(b)%64;
    std::cout<<"First value: "<<*a<<" | 64-byte-aligned record value: "<<b->value
             <<" | address modulo 64 = "<<alignment<<"\n";
    print_stats(arena);
    arena.reset();
    std::cout<<"After reset (old pointers invalid): ";print_stats(arena);
    auto* c=arena.make<std::uint32_t>(99);
    std::cout<<"New value after reuse: "<<*c<<"\n";
    arena.release();
    std::cout<<"After release: ";print_stats(arena);
}
void benchmark(std::size_t n) {
    std::cout<<"\n=== Allocator benchmark | "<<n<<" records x "<<sizeof(Record)<<" bytes ===\n";
    std::vector<Record*> ptrs(n);
    Arena arena(64*1024);
    std::vector<double> heap, cold, warm, release;
    std::size_t retained_bytes=0, blocks=0;
    auto heap_run=[&]{
        auto t=Clock::now();
        std::uint64_t sum=0;
        for(std::size_t i=0;i<n;++i) ptrs[i]=new Record(i);
        for(auto* p:ptrs) sum+=p->value;
        for(auto* p:ptrs) delete p;
        const double elapsed=ms(t);sink=sum;
        return elapsed;
    };
    auto arena_run=[&](bool return_storage=false){
        auto t=Clock::now();
        std::uint64_t sum=0;
        for(std::size_t i=0;i<n;++i) ptrs[i]=arena.make<Record>(i);
        for(auto* p:ptrs) sum+=p->value;
        auto stats=arena.stats();
        retained_bytes=stats.reserved; blocks=stats.blocks;
        if(return_storage) arena.release(); else arena.reset();
        double elapsed=ms(t);sink=sum;
        return elapsed;
    };
    // One discarded warm-up per path.
    heap_run(); arena_run(); arena.release();
    for(int round=0;round<5;++round) {
        if(round%2==0) heap.push_back(heap_run());
        arena.release();cold.push_back(arena_run());
        warm.push_back(arena_run());
        arena.release();release.push_back(arena_run(true));
        if(round%2!=0)heap.push_back(heap_run());
    }
    std::cout<<std::fixed<<std::setprecision(3)
      <<"Heap new/delete     : "<<median(heap)<<" ms\n"
      <<"Arena cold + reset  : "<<median(cold)<<" ms\n"
      <<"Arena reuse + reset : "<<median(warm)<<" ms\n"
      <<"Arena build/release : "<<median(release)<<" ms\n"
      <<"Arena retained      : "<<retained_bytes<<" bytes ("<<blocks<<" blocks)\n"
      <<"Checksum            : "<<sink<<"\n";
    if(median(warm)>0)std::cout<<"Heap / reused arena : "<<median(heap)/median(warm)<<"x\n";
    arena.release();

    std::cout<<"\n=== Cache locality benchmark | same data, different traversal ===\n";
    std::vector<Record> records; records.reserve(n);
    for(std::size_t i=0;i<n;++i)records.emplace_back(i);
    std::vector<std::size_t> ordered(n), shuffled(n);
    std::iota(ordered.begin(),ordered.end(),0); shuffled=ordered;
    std::mt19937 rng(42);std::shuffle(shuffled.begin(),shuffled.end(),rng);
    auto access=[&](const std::vector<std::size_t>& order){
        auto t=Clock::now();std::uint64_t sum=0;
        for(auto i:order)sum+=records[i].value;
        double elapsed=ms(t);sink=sum;return elapsed;
    };
    access(ordered);access(shuffled);
    std::vector<double> sequential,random;
    for(int i=0;i<9;++i) {
        if(i%2==0){sequential.push_back(access(ordered));random.push_back(access(shuffled));}
        else{random.push_back(access(shuffled));sequential.push_back(access(ordered));}
    }
    std::cout<<"Sequential indices : "<<median(sequential)<<" ms\n"
             <<"Shuffled indices   : "<<median(random)<<" ms\n"
             <<"Working set        : "<<records.size()*sizeof(Record)<<" bytes\n"
             <<"Checksum           : "<<sink<<"\n"
             <<"Median elapsed time; not measured hardware cache misses.\n"
             <<"Results vary by CPU, allocator, workload and build flags.\n";
}
int main(int argc,char** argv) {
    try{
        std::string mode=argc>1?argv[1]:"--all";
        if(mode!="--all"&&mode!="--demo"&&mode!="--bench"){
            std::cerr<<"Usage: arenix [--all|--demo|--bench] [records]\n";return 2;
        }
        std::size_t n=200000;
        if(argc>2) {
            std::size_t pos=0;auto num=std::stoull(argv[2],&pos);
            if(pos!=std::string(argv[2]).size()||num<100||num>1000000)throw std::invalid_argument("Use 100-1000000 records");
            n=static_cast<std::size_t>(num);
        }
        if(argc>3)throw std::invalid_argument("Too many arguments");
        if(mode!="--bench")demo();
        if(mode!="--demo")benchmark(n);
        return 0;
    }catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<'\n';return 1;}
}
