#pragma once
#include "engine.hpp"
namespace seam {
// Use the same vocabulary for switches inside a word and across spaces.
inline constexpr string_view browserNames="firefox chrome safari edge brave";
inline constexpr string_view typingContext=
    "seam thunderbird notepad onenote outlook excel teams grammarly word "
    "keyboard software app chatgpt windows macbook pc phone computer laptop";
// A token between spaces can contain several languages. Every path covers
// the original spelling exactly, including any unrecognized letters.
enum class Script {Pinyin, English, Unknown};
struct Run {
    Script script;
    string raw;
};
vector<Run> partition(const Dictionary&,const string& raw,bool recovery=false);
bool plausibleSwitch(const Dictionary&,const vector<Run>&,const History&);
Choice quickReading(const Dictionary&,const string& raw,const History&);
}
