// Standalone smoke test: c++ -std=c++17 -Icore tools/tests/thumbnail_framing_test.cpp -o thumbnail_test
#include "emu/ThumbnailFraming.h"
#include <cassert>
#include <iostream>
int main()
{
    constexpr int w=384,h=224;
    std::vector<uint8_t> rgb(w*h*3,0),raw(w*h*4,0);
    auto rect=[&](int l,int t,int r,int b,uint8_t v){
        for(int y=t;y<b;++y) for(int x=l;x<r;++x)
            for(int c=0;c<3;++c) { rgb[(y*w+x)*3+c]=v; raw[(y*w+x)*4+c]=v; }
    };
    auto blank=ThumbnailFraming::ContentBounds(rgb.data(),w,h);
    assert(blank.left==0 && blank.right==w && blank.top==0 && blank.bottom==h);
    assert(ThumbnailFraming::FrameQuality(raw.data(),w,h,w*4)==0);
    rect(152,86,232,132,180);
    auto tight=ThumbnailFraming::ContentBounds(rgb.data(),w,h);
    assert(tight.left<=152 && tight.right>=232 && tight.top<=86 && tight.bottom>=132);
    assert(tight.right-tight.left<200 && tight.bottom-tight.top<130);
    const auto tiny=ThumbnailFraming::FrameQuality(raw.data(),w,h,w*4);
    rect(2,3,3,4,255);
    auto star=ThumbnailFraming::ContentBounds(rgb.data(),w,h);
    assert(star.left==tight.left && star.top==tight.top && star.right==tight.right && star.bottom==tight.bottom);
    const auto out=ThumbnailFraming::Compose(rgb.data(),w,h,384,384);
    assert(out.size()==384u*384u*3u);
    rect(30,30,354,194,200);
    assert(ThumbnailFraming::FrameQuality(raw.data(),w,h,w*4)>tiny);
    // Busy full-screen border: don't crop away visible content.
    for(int y=0;y<h;++y) for(int x=0;x<w;++x)
        if(x==0||x==w-1||y==0||y==h-1)
            for(int c=0;c<3;++c) rgb[(y*w+x)*3+c]=static_cast<uint8_t>((x*31+y*17+c*61)&255);
    auto full=ThumbnailFraming::ContentBounds(rgb.data(),w,h);
    assert(full.left==0 && full.top==0 && full.right==w && full.bottom==h);
    std::cout<<"thumbnail framing smoke tests passed\n";
}
