#pragma once
// Headless test double, NOT Dear ImGui. Its width model is approximate.
// Tests actual HUD control flow, clipping and layout consistency.
#include <cstdint>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <cstring>
using ImU32=uint32_t;
#define IM_COL32(R,G,B,A) ((ImU32)(R)|((ImU32)(G)<<8)|((ImU32)(B)<<16)|((ImU32)(A)<<24))
struct ImVec2 {float x=0,y=0;ImVec2()=default;ImVec2(float a,float b):x(a),y(b){}};
struct ImFont {
    ImVec2 CalcTextSizeA(float size,float,float wrap,const char* text) {
        float lines=1,line=0,maxLine=0;
        const float width=0.56f*size;
        // Match common word wrapping behavior in a deliberately simple model.
        std::string t=text;
        std::size_t j=0;
        while(j<t.size()){
            std::size_t e=j;
            while(e<t.size()&&t[e]!=' '&&t[e]!='\n')++e;
            std::size_t chars=0;
            for(std::size_t p=j;p<e;++p)if((static_cast<unsigned char>(t[p])&0xc0)!=0x80)++chars;
            const float word=chars*width;
            if(wrap>0&&line>0&&line+word>wrap){maxLine=(std::max)(maxLine,line);++lines;line=0;}
            line+=word;
            while(wrap>0&&line>wrap){maxLine=(std::max)(maxLine,wrap);line-=wrap;++lines;}
            if(e<t.size()){
                if(t[e]=='\n'){maxLine=(std::max)(maxLine,line);line=0;++lines;}
                else line+=width;
                ++e;
            }
            j=e;
        }
        return ImVec2((std::max)(maxLine,line),lines*size);
    }
};
struct TextItem {std::string text;ImVec2 pos,size,clipMin,clipMax;};
struct RectItem {ImVec2 min,max;ImU32 color;float rounding;bool filled;};
struct ImDrawList {
    std::vector<TextItem> texts;
    std::vector<RectItem> rects;
    std::vector<std::pair<ImVec2,ImVec2>> clips;
    void AddText(ImFont* f,float size,ImVec2 pos,ImU32,const char* str,const char*,float wrap){
        auto measured=f->CalcTextSizeA(size,1e20f,wrap>0?wrap:1e20f,str);
        auto clip=clips.back();texts.push_back({str,pos,measured,clip.first,clip.second});
    }
    void AddRectFilled(ImVec2 a,ImVec2 b,ImU32 c,float r){rects.push_back({a,b,c,r,true});}
    void AddRect(ImVec2 a,ImVec2 b,ImU32 c,float r){rects.push_back({a,b,c,r,false});}
    void PushClipRect(ImVec2 a,ImVec2 b,bool){clips.emplace_back(a,b);}
    void PopClipRect(){clips.pop_back();}
};
namespace ImGui {
    struct IO{ImVec2 DisplaySize;};
    inline IO io; inline ImDrawList draw;
    inline IO& GetIO(){return io;}
    inline ImDrawList* GetForegroundDrawList(){return &draw;}
}
