#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// Pure image helpers for generated title-screen cards, not user covers.
namespace ThumbnailFraming
{
struct Bounds { int left, top, right, bottom; };

// The raw Beetle framebuffer is grayscale BGRA with shade metadata in A.
// Estimate the amount of visible structure, not just how bright a frame is.
// The sparse sample makes this cheap even during the last few emulated frames.
inline float FrameQuality(const uint8_t *bgra, int w, int h, size_t stride)
{
    if (!bgra || w < 4 || h < 4) return 0.0f;
    unsigned visible = 0, edges = 0, samples = 0;
    int low = 255, high = 0;
    for (int y = 0; y + 2 < h; y += 2)
        for (int x = 0; x + 2 < w; x += 2)
        {
            const auto *p = bgra + static_cast<size_t>(y)*stride + x*4;
            const int v = p[1];
            visible += v >= 24;
            edges += std::max(std::abs(v-static_cast<int>(p[9])),
                              std::abs(v-static_cast<int>(p[2*stride+1]))) >= 18;
            low = std::min(low,v); high = std::max(high,v);
            ++samples;
        }
    if (!samples || high-low < 24) return 0.0f;
    const float density = static_cast<float>(visible)/samples;
    const float structure = static_cast<float>(edges)/samples;
    const float contrast = std::min(1.0f, (high-low)/128.0f);
    return contrast * (0.55f*std::sqrt(density) + 0.45f*std::sqrt(structure));
}

// Detect a flat background from the screen perimeter. Preserve full
// composition when the perimeter is busy instead of assuming it is black.
// Isolated stars/noise cannot establish the bounds by themselves.
inline Bounds ContentBounds(const uint8_t *rgb, int w, int h)
{
    const Bounds full{0,0,w,h};
    if (!rgb || w < 16 || h < 16) return full;
    std::array<unsigned,4096> histogram{};
    unsigned perimeter = 0;
    auto pixel = [&](int x,int y) { return rgb+(static_cast<size_t>(y)*w+x)*3; };
    auto bin = [](const uint8_t *p) { return (p[0]>>4)*256+(p[1]>>4)*16+(p[2]>>4); };
    auto record = [&](int x,int y) { ++histogram[bin(pixel(x,y))]; ++perimeter; };
    for (int x=0;x<w;++x) { record(x,0); record(x,h-1); }
    for (int y=1;y<h-1;++y) { record(0,y); record(w-1,y); }
    const int mode = static_cast<int>(std::max_element(histogram.begin(),histogram.end())-histogram.begin());
    if (histogram[mode]*100 < perimeter*45) return full;
    int bg[3] = {0,0,0};
    unsigned matching = 0;
    auto average = [&](int x,int y)
    {
        const auto *p=pixel(x,y);
        if (bin(p)!=mode) return;
        for (int c=0;c<3;++c) bg[c]+=p[c];
        ++matching;
    };
    for (int x=0;x<w;++x) { average(x,0); average(x,h-1); }
    for (int y=1;y<h-1;++y) { average(0,y); average(w-1,y); }
    for (int c=0;c<3;++c) bg[c]/=static_cast<int>(matching);
    auto active = [&](int x,int y)
    {
        const auto *p=pixel(x,y);
        return std::max({std::abs(static_cast<int>(p[0])-bg[0]),
                         std::abs(static_cast<int>(p[1])-bg[1]),
                         std::abs(static_cast<int>(p[2])-bg[2])}) > 18;
    };
    constexpr int cell=8;
    Bounds main{w,h,0,0}, all{w,h,0,0};
    unsigned foreground=0, substantial=0;
    auto include = [](Bounds &b,int x,int y) {
        b.left=std::min(b.left,x); b.top=std::min(b.top,y);
        b.right=std::max(b.right,x+1); b.bottom=std::max(b.bottom,y+1);
    };
    for (int by=0;by<h;by+=cell)
        for (int bx=0;bx<w;bx+=cell)
        {
            Bounds local{w,h,0,0};
            unsigned count=0;
            for (int y=by;y<std::min(h,by+cell);++y)
                for (int x=bx;x<std::min(w,bx+cell);++x)
                    if (active(x,y)) { include(local,x,y); include(all,x,y); ++count; }
            foreground+=count;
            if (count>=5)
            {
                substantial+=count;
                include(main,local.left,local.top);
                include(main,local.right-1,local.bottom-1);
            }
        }
    // A nearly blank screen has no reliable subject. Keep the whole frame;
    // the worker will have tried a bounded later-frame search already.
    if (foreground < 12) return full;
    Bounds b = substantial >= 24 && substantial*100 >= foreground*65 ? main : all;
    if (b.right<=b.left || b.bottom<=b.top) return full;
    // Give logos and text breathing room; cap enlargement at about 2.8x
    // relative to the old full-width framing. Never stretch the picture.
    const int bw=b.right-b.left,bh=b.bottom-b.top;
    const int padX=std::max(6,bw/10),padY=std::max(6,bh/10);
    auto expand = [](int lo,int hi,int size,int margin,int minimum,int &outLo,int &outHi)
    {
        const int length=std::min(size,std::max(minimum,hi-lo+2*margin));
        outLo=std::clamp((lo+hi-length)/2,0,size-length);
        outHi=outLo+length;
    };
    Bounds out{};
    expand(b.left,b.right,w,padX,std::max(1,w*36/100),out.left,out.right);
    expand(b.top,b.bottom,h,padY,std::max(1,h*36/100),out.top,out.bottom);
    return out;
}

inline std::vector<uint8_t> Compose(const uint8_t *rgb,int w,int h,uint32_t outW,uint32_t outH)
{
    if (!rgb || w<=0 || h<=0 || !outW || !outH) return {};
    const Bounds b=ContentBounds(rgb,w,h);
    const int cw=b.right-b.left,ch=b.bottom-b.top;
    // Leave a small inset even when a source region is almost square.
    const float fit=std::min(outW*0.95f/cw,outH*0.95f/ch);
    const int dw=std::max(1,std::min(static_cast<int>(outW),static_cast<int>(cw*fit+0.5f)));
    const int dh=std::max(1,std::min(static_cast<int>(outH),static_cast<int>(ch*fit+0.5f)));
    const int ox=(static_cast<int>(outW)-dw)/2,oy=(static_cast<int>(outH)-dh)/2;
    // Match a dark, uniform surrounding color where possible; otherwise
    // use the same graphite as the menu. No duplicate blur or artificial art.
    std::array<uint8_t,3> matte{15,16,23};
    const auto *corner=rgb+(static_cast<size_t>(b.top)*w+b.left)*3;
    const auto *other=rgb+(static_cast<size_t>(b.bottom-1)*w+b.right-1)*3;
    if (std::max({corner[0],corner[1],corner[2],other[0],other[1],other[2]})<=32 &&
        std::max({std::abs(static_cast<int>(corner[0])-other[0]),
                  std::abs(static_cast<int>(corner[1])-other[1]),
                  std::abs(static_cast<int>(corner[2])-other[2])})<=8)
        for (int c=0;c<3;++c) matte[c]=static_cast<uint8_t>((corner[c]+other[c])/2);
    std::vector<uint8_t> out(static_cast<size_t>(outW)*outH*3);
    for (size_t i=0;i<out.size();i+=3) std::memcpy(out.data()+i,matte.data(),3);
    for (int y=0;y<dh;++y)
        for (int x=0;x<dw;++x)
        {
            const int sx=b.left+std::min(cw-1,x*cw/dw),sy=b.top+std::min(ch-1,y*ch/dh);
            std::memcpy(out.data()+(static_cast<size_t>(y+oy)*outW+x+ox)*3,
                        rgb+(static_cast<size_t>(sy)*w+sx)*3,3);
        }
    return out;
}
} // namespace ThumbnailFraming
