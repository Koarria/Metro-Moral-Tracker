#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

// Measure must return each task card's full height at the supplied font/width.
// Column assignment preserves catalog order (top to bottom, then left to right).
namespace hudlayout {
struct Plan {
    int columns=1;
    float font=14, width=0, columnWidth=0, gap=0, height=0, header=0, note=0, footer=0;
    std::vector<int> ends;
    std::vector<float> rows;
    bool fits=false;
};
inline std::vector<int> balance(const std::vector<float>& heights,int columns,float gap){
    const int n=static_cast<int>(heights.size());
    if(n==0)return {0};
    columns=(std::min)(n,columns);
    // Exact contiguous partition minimizing the tallest column.
    std::vector<std::vector<float>> dp(columns+1,std::vector<float>(n+1,std::numeric_limits<float>::infinity()));
    std::vector<std::vector<int>> prev(columns+1,std::vector<int>(n+1,0));
    std::vector<float> sums(n+1,0);
    for(int i=0;i<n;++i)sums[i+1]=sums[i]+heights[i]+gap;
    dp[0][0]=0;
    for(int c=1;c<=columns;++c)for(int e=c;e<=n;++e)for(int j=c-1;j<e;++j){
        const float h=sums[e]-sums[j]-gap;
        const float score=(std::max)(dp[c-1][j],h);
        if(score<dp[c][e]){dp[c][e]=score;prev[c][e]=j;}
    }
    std::vector<int> ends(columns);int e=n;
    for(int c=columns;c>0;--c){ends[c-1]=e;e=prev[c][e];}
    return ends;
}
template<class Measure,class Header,class Note,class Footer>
Plan choose(int n,float maxW,float maxH,float normalFont,float minFont,
            Measure measure,Header header,Note note,Footer footer){
    Plan fallback;float overflow=std::numeric_limits<float>::infinity();
    // Try largest font first; prefer narrower layouts at the same text size.
    for(float f=normalFont;f>=minFont-0.01f;f-=1.f){
        const float gap=0.46f*f;
        const int maxCols=(std::min)(4,(std::max)(1,n));
        for(int cols=1;cols<=maxCols;++cols){
            // Two widths per column count: compact first, then wider if needed.
            for(float ratio:{22.f,28.f,34.f}){
                const float w=(std::min)(maxW,cols*f*ratio+(cols+1)*gap+f);
                const float inner=w-2*f;
                const float cw=(inner-(cols-1)*gap)/cols;
                if(cw<8*f && cols>1)continue;
                if(cw<=0)continue;
                Plan p;p.columns=cols;p.font=f;p.width=w;p.columnWidth=cw;p.gap=gap;
                p.header=header(f,inner);p.note=note(f,inner);p.footer=footer(f,inner);
                for(int i=0;i<n;++i)p.rows.push_back(measure(i,f,cw));
                p.ends=balance(p.rows,cols,gap);
                float body=0;
                int start=0;
                for(int end:p.ends){
                    float h=0;for(int j=start;j<end;++j)h+=p.rows[j]+(j==start?0:gap);
                    body=(std::max)(body,h);start=end;
                }
                p.height=p.header+body+p.note+p.footer;
                p.fits=p.height<=maxH;
                if(p.fits)return p;
                if(p.height-maxH<overflow){overflow=p.height-maxH;fallback=p;}
            }
        }
    }
    return fallback;
}
}
