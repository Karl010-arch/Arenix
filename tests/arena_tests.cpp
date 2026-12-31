#include "arenix.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
using arenix::Arena;
#define CHECK(x) do { if(!(x)) throw std::runtime_error("CHECK failed: " #x); } while(false)

template<class F> void invalid(F f) {
    bool caught=false;try{f();}catch(const std::invalid_argument&){caught=true;}CHECK(caught);
}
void alignment() {
    Arena a(256);
    for(std::size_t align:{1,2,4,8,16,32,64,128,256,512,4096}){
        a.allocate(3,1);auto p=a.allocate(5,align);
        CHECK(reinterpret_cast<std::uintptr_t>(p)%align==0);
    }
}
void non_overlap() {
    Arena a(128);std::mt19937 rng(7);
    struct Range{std::byte* ptr;std::size_t size;std::byte value;};std::vector<Range> ranges;
    for(int i=0;i<1000;++i){
        std::size_t bytes=1+rng()%250, align=std::size_t{1}<<(rng()%9);
        auto* p=static_cast<std::byte*>(a.allocate(bytes,align));
        auto val=std::byte(i%251);
        // Placement new starts byte object lifetimes in the raw region.
        for(std::size_t j=0;j<bytes;++j)::new (p+j) std::byte(val);
        ranges.push_back({p,bytes,val});
    }
    for(const auto& r:ranges)for(std::size_t i=0;i<r.size;++i)CHECK(r.ptr[i]==r.value);
    std::sort(ranges.begin(),ranges.end(),[](const Range& a,const Range& b){
        return reinterpret_cast<std::uintptr_t>(a.ptr)<reinterpret_cast<std::uintptr_t>(b.ptr);
    });
    for(std::size_t i=1;i<ranges.size();++i)
        CHECK(reinterpret_cast<std::uintptr_t>(ranges[i-1].ptr)+ranges[i-1].size<=reinterpret_cast<std::uintptr_t>(ranges[i].ptr));
}
void growth() {
    Arena a(64);auto* first=a.make<int>(777);
    for(int i=0;i<2000;++i) a.make<int>(i);
    CHECK(*first==777);CHECK(a.stats().blocks>1);CHECK(a.stats().requested==2001*sizeof(int));
}
void reset_reuse() {
    Arena a(64);void* p=a.allocate(32,8);auto addr=reinterpret_cast<std::uintptr_t>(p);
    a.allocate(60,8);const auto reserved=a.stats().reserved;
    a.reset();
    CHECK(a.stats().requested==0&&a.stats().allocations==0&&a.stats().padding==0);
    CHECK(a.stats().reserved==reserved);
    CHECK(reinterpret_cast<std::uintptr_t>(a.allocate(32,8))==addr);
    CHECK(a.stats().peak_requested==92);
}
void release() {
    Arena a(128);a.allocate(16);a.release();auto s=a.stats();
    CHECK(s.reserved==0&&s.blocks==0&&s.requested==0);
    CHECK(s.peak_requested==16);
    CHECK(a.make<int>(2)!=nullptr);
}
void statistics() {
    Arena a(128);a.allocate(1,1);a.allocate(4,4);
    auto s=a.stats();
    CHECK(s.allocations==2&&s.requested==5&&s.padding==3&&s.consumed()==8&&s.unused()==120);
}
void invalid_inputs() {
    Arena a;
    invalid([&]{a.allocate(0);});invalid([&]{a.allocate(16,0);});
    invalid([&]{a.allocate(16,3);});invalid([&]{a.allocate(16,8192);});
    invalid([]{Arena invalid_arena(0);});
}
void oversized() {
    Arena a(64);auto* p=static_cast<std::byte*>(a.allocate(10000,256));
    CHECK(reinterpret_cast<std::uintptr_t>(p)%256==0);
    CHECK(a.stats().reserved==10000);
    ::new (p+9999) std::byte{0x42};CHECK(p[9999]==std::byte{0x42});
}
void typed_objects() {
    struct alignas(128) Item{int x;double y;Item(int a,double b):x(a),y(b){}};
    Arena a;auto* p=a.make<Item>(7,3.5);
    CHECK(p->x==7&&p->y==3.5&&reinterpret_cast<std::uintptr_t>(p)%128==0);
}
void overflow() {
    Arena a(128);a.allocate(1);
    bool caught=false;try{a.allocate(static_cast<std::size_t>(-1),64);}catch(const std::bad_alloc&){caught=true;}
    CHECK(caught);CHECK(a.stats().requested==1);
}
int main() {
    const std::pair<const char*,void(*)()> tests[]={
        {"alignment",alignment},{"non-overlap stress",non_overlap},{"growth pointer stability",growth},
        {"reset reuse",reset_reuse},{"release",release},{"statistics",statistics},
        {"invalid inputs",invalid_inputs},{"oversized allocation",oversized},
        {"typed objects",typed_objects},{"overflow",overflow}};
    for(auto t:tests){try{t.second();std::cout<<"PASS "<<t.first<<'\n';}catch(const std::exception& e){std::cerr<<"FAIL "<<t.first<<": "<<e.what()<<'\n';return 1;}}
    std::cout<<"10/10 tests passed\n";
}
