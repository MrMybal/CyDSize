#pragma once
#include <cyui/Core.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace app_ui {
inline double luminance(ImU32 color) {
    auto linear=[](unsigned value){const auto x=value/255.0;return x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4);};
    return .2126*linear(color&255)+.7152*linear((color>>8)&255)+.0722*linear((color>>16)&255);
}
inline double contrast(ImU32 a,ImU32 b) {
    const auto x=luminance(a),y=luminance(b);return (std::max(x,y)+.05)/(std::min(x,y)+.05);
}
inline ImU32 text_on(ImU32 background) {
    const auto preferred=cyui::palette().text;
    if(contrast(preferred,background)>=4.5)return preferred;
    return contrast(IM_COL32_BLACK,background)>contrast(IM_COL32_WHITE,background)?IM_COL32_BLACK:IM_COL32_WHITE;
}
inline void readable_palette() {
    auto p=cyui::palette();
    const ImU32 grounds[]={p.bg0,p.bg1,p.bg2,p.bg3,p.bg4,p.bg5};
    auto readable=[&](ImU32 color){
        auto minimum=[&](ImU32 value){double score=21;for(auto bg:grounds)score=std::min(score,contrast(value,bg));return score;};
        if(minimum(color)>=4.5)return color;
        const auto target=minimum(IM_COL32_BLACK)>minimum(IM_COL32_WHITE)?IM_COL32_BLACK:IM_COL32_WHITE;
        for(int i=1;i<=100;++i){const auto adjusted=cyui::mix(color,target,i/100.f);if(minimum(adjusted)>=4.5)return adjusted;}
        return target;
    };
    p.text=readable(p.text);p.textDim=readable(p.textDim);p.textFaint=readable(p.textFaint);
    p.accent=readable(p.accent);p.accentHover=readable(p.accentHover);p.accentDim=readable(p.accentDim);
    p.success=readable(p.success);p.warning=readable(p.warning);p.error=readable(p.error);p.info=readable(p.info);
    p.accentText=contrast(IM_COL32_BLACK,p.accent)>contrast(IM_COL32_WHITE,p.accent)?IM_COL32_BLACK:IM_COL32_WHITE;
    cyui::setPalette(p);ImGui::GetStyle().DisabledAlpha=1.f;
}
inline ImU32 tone_colour(cyui::Tone tone){
    const auto& p=cyui::palette();
    switch(tone){case cyui::Tone::accent:return p.accent;case cyui::Tone::success:return p.success;case cyui::Tone::warning:return p.warning;case cyui::Tone::error:return p.error;case cyui::Tone::info:return p.info;default:return p.textDim;}
}
inline ImU32 badge_background(ImU32 color){return cyui::mix(cyui::palette().bg2,color,.16f);}
inline void badge(const char* text,cyui::Tone tone){
    cyui::ScopedFont font(cyui::boldFont(),.8f);
    const auto label=ImGui::CalcTextSize(text),pad=cyui::dp(6,2),origin=ImGui::GetCursorScreenPos();
    const ImVec2 size{label.x+2*pad.x,label.y+2*pad.y};const auto color=tone_colour(tone),fill=badge_background(color);
    auto* draw=ImGui::GetWindowDrawList();draw->AddRectFilled(origin,{origin.x+size.x,origin.y+size.y},fill,cyui::dp(4));
    draw->AddRect(origin,{origin.x+size.x,origin.y+size.y},color,cyui::dp(4));
    draw->AddText({origin.x+pad.x,origin.y+pad.y},text_on(fill),text);ImGui::Dummy(size);
}
inline void item_icon(ImDrawList* draw,ImVec2 origin,bool folder,bool link=false) {
    const auto scale=cyui::dp(1);auto at=[&](float x,float y){return ImVec2(origin.x+x*scale,origin.y+y*scale);};
    const auto& p=cyui::palette();
    if(folder){
        draw->AddRectFilled(at(0,2),at(8,7),p.warning,2*scale);
        draw->AddRectFilled(at(0,5),at(16,15),p.warning,2*scale);
        draw->AddLine(at(2,7),at(14,7),cyui::darker(p.warning,.25f),scale);
    }else{
        const ImVec2 corners[]={at(3,1),at(10,1),at(15,6),at(15,16),at(3,16)};
        draw->AddPolyline(corners,5,p.info,ImDrawFlags_Closed,1.5f*scale);
        draw->AddLine(at(10,1),at(10,6),p.info,scale);draw->AddLine(at(10,6),at(15,6),p.info,scale);
        draw->AddLine(at(6,10),at(12,10),p.info,scale);draw->AddLine(at(6,13),at(11,13),p.info,scale);
    }
    if(link){draw->AddRectFilled(at(9,10),at(18,18),p.bg1,scale);draw->AddLine(at(10,17),at(16,11),p.info,2*scale);draw->AddLine(at(12,11),at(16,11),p.info,scale);draw->AddLine(at(16,11),at(16,15),p.info,scale);}
}
// Keep the numeric label on a solid background, outside the changing fill.
inline void share_bar(double fraction,ImU32 fill) {
    auto size=ImVec2(ImGui::GetContentRegionAvail().x,ImGui::GetTextLineHeight());
    const auto origin=ImGui::GetCursorScreenPos();auto* draw=ImGui::GetWindowDrawList();ImGui::Dummy(size);
    char text[32];std::snprintf(text,sizeof(text),"%.1f%%",fraction*100);
    const auto text_width=ImGui::CalcTextSize("100.0%").x;
    const float width=size.x-text_width-cyui::dp(9);
    if(width>=cyui::dp(20)){
        const float height=std::max(cyui::dp(5),size.y*.6f),y=origin.y+(size.y-height)*.5f;
        draw->AddRectFilled({origin.x,y},{origin.x+width,y+height},cyui::palette().bg3,height*.5f);
        const auto value=width*static_cast<float>(std::clamp(fraction,0.,1.));
        if(value>0)draw->AddRectFilled({origin.x,y},{origin.x+value,y+height},fill,std::min(height*.5f,value*.5f));
    }
    draw->AddText({origin.x+std::max(0.f,size.x-ImGui::CalcTextSize(text).x),origin.y},text_on(cyui::palette().bg1),text);
}
}
