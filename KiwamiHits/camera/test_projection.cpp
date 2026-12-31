#include "projection.hpp"

#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <limits>
#include <cstdio>

using namespace khcam;
static bool nearPixel(float a, float b) {
    return std::fabs(a-b) < .01f;
}

#if defined(_MSC_VER) && defined(_WIN64)
#include <vector>
template<typename T>
static void put(std::uintptr_t p, T value) {
    std::memcpy(reinterpret_cast<void*>(p), &value, sizeof(T));
}

static void testCapture(const Frame& f) {
    Frame cam{};
    assert(!capture(0,cam) && !capture(1,cam)); // Guard a stale, unreadable pointer.
    for (const auto& b : khcam::detail::builds) {
        std::vector<unsigned char> exe(b.imageSize);
        auto base = reinterpret_cast<std::uintptr_t>(exe.data());
        put(base, std::uint16_t(0x5a4d));
        put(base+0x3c, std::uint32_t(0x80));
        put(base+0x80, std::uint32_t(0x4550));
        put(base+0x84, std::uint16_t(0x8664));
        put(base+0x88, b.timestamp);
        put(base+0xd0, b.imageSize);
        put(base+b.managerVt, base+b.managerDtor);
        const auto slot = base + (b.timestamp==0x5608987e ? 0x799ab0 : b.dataBegin+0x1230);
        const auto manager = base+0x800000;
        const auto view = base+0x801000;
        put(slot, manager);
        put(manager, base+b.managerVt);
        put(manager+0x60, view);
        put(view, base+b.viewVt);
        put(view+0x100, f);
        // Non-TW paths are simulated relocations, not a game test.
        if (b.timestamp != khcam::detail::builds[0].timestamp) {
            assert(!capture(base,cam));
            const auto fn = base+b.managerDtor;
            put(fn+0x95,0x058d48u);
            put(fn+0x98,std::int32_t(base+b.managerVt-fn-0x9c));
            put(fn+0xd1,0x1d8948u);
            put(fn+0xd4,std::int32_t(slot-fn-0xd8));
            put(fn+0xda,0x05c748u);
            put(fn+0xdd,std::int32_t(slot-fn-0xe5+8));
            assert(!capture(base,cam));
            put(fn+0xdd,std::int32_t(slot-fn-0xe5));
        }
        assert(capture(base,cam) && !std::memcmp(&cam,&f,sizeof(f)));
        Screen s{};
        assert(project(base,10,20,200,1920,1080,s));
        assert(nearPixel(s.x,1014) && nearPixel(s.y,432));
        put(view+0x100, Frame{});
        assert(!capture(base,cam));
        put(view+0x100, f);
        put(view+0x100,std::numeric_limits<float>::quiet_NaN());
        assert(!capture(base,cam));
        put(view+0x100, f);
        put(view, base+b.managerVt);
        assert(!capture(base,cam));
        put(view, base+b.viewVt);
        put(manager+0x60, std::uintptr_t(0));
        assert(!capture(base,cam));
        put(manager+0x60, view);
        put(base+0x88, b.timestamp+1);
        assert(!capture(base,cam));
    }
}
#endif

int main() {
    const Frame f = {{{1.125f,0,0,0},{0,2,0,0},{0,0,1.25f,1},{0,0,-125,0}}};
    Screen s{};
    assert(project(f,0,0,200,1920,1080,s));
    assert(nearPixel(s.x,960) && nearPixel(s.y,540) && nearPixel(s.depth,.625f));
    assert(project(f,10,20,200,1920,1080,s));
    assert(nearPixel(s.x,1014) && nearPixel(s.y,432));
    assert(project(f,-10,-20,200,1280,720,s));
    assert(nearPixel(s.x,604) && nearPixel(s.y,432));
    assert(project(f,0,0,100,1024,768,s));
    assert(nearPixel(s.x,512) && nearPixel(s.y,384) && s.depth==0);
    assert(project(f,0,0,500,1024,768,s));
    assert(s.depth==1);
    const Screen old = s;
    const float bad = std::numeric_limits<float>::quiet_NaN();
    assert(!project(f,0,0,-100,1024,768,s));
    assert(!project(f,0,0,0,1024,768,s));
    assert(!project(f,0,0,99,1024,768,s));
    assert(!project(f,0,0,501,1024,768,s));
    assert(!project(f,200,0,200,1024,768,s));
    assert(!project(f,0,-110,200,1024,768,s));
    assert(!project(f,0,0,200,0,768,s));
    assert(!project(f,0,0,200,1024,-1,s));
    assert(!project(f,0,0,200,1024,bad,s));
    assert(!project(f,bad,0,200,1024,768,s));
    assert(!project(f,0,0,bad,1024,768,s));
    assert(!project(Frame{},0,0,200,1024,768,s));
    assert(old.x==s.x && old.y==s.y && old.depth==s.depth);
    // Native CView::viewProjection versus CView's own screen transform.
    // TW training room, 1280x720. World Y is up.
    const Frame battle = {{{0,0,1.00083399f,1},{0,2.74747753f,0,0},
                       {1.54545605f,0,0,0},{-15454.5605f,-4054.41431f,-5074.22803f,-5020}}};
    assert(project(battle,5700.0679f,1275.6848f,10000.091f,1280,720,s));
    assert(nearPixel(s.x,640.1315f) && nearPixel(s.y,650.8821f));
    assert(project(battle,5700.0679f,1445.6848f,10000.091f,1280,720,s));
    assert(nearPixel(s.x,640.1315f) && nearPixel(s.y,403.6338f));
    assert(project(battle,7549.9307f,1255.8208f,10000,1280,720,s));
    assert(nearPixel(s.x,639.9998f) && nearPixel(s.y,445.9577f));
    assert(project(battle,7549.9307f,1255.8208f,10000,3840,2160,s));
    assert(nearPixel(s.x,1919.9994f) && nearPixel(s.y,1337.8731f));
    const Frame camp = {{{1.54545605f,0,0,0},{0,2.71730304f,-.14792259f,-.147799328f},
                     {0,-.406075329f,-.989842176f,-.989017367f},
                     {-8117.34814f,2114.6228f,7234.47314f,7278.44434f}}};
    assert(project(camp,5259.8101f,107,6832.041f,1280,720,s));
    assert(nearPixel(s.x,654.5016f) && nearPixel(s.y,622.6892f));
#if defined(_MSC_VER) && defined(_WIN64)
    testCapture(f);
#endif

    std::puts("Camera projection tests passed.");
}
