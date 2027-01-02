#pragma once
#include "engine.hpp"

namespace seam {
// Summaries cross automatic composition boundaries. Rewrites only ever
// affect text inside the current, still live TSF composition.
struct Sentence {
    string previous,penultimate,first;
    unsigned english=0,chinese=0;
    bool initial=true,clause=true,question=false,subject=false,finite=false;
    bool startsWithGreeting=false;
    wchar_t edge=0;
};
struct Polished {
    wstring text;
    Sentence after;
};
enum class End { Keep, Return, DoubleSpace };
Polished polish(const Dictionary& dict,const Sentence& before,wstring_view text,End action=End::Keep,bool keepSpace=false);
void correctSpelling(const Dictionary& dict,const History& history,const string& input,Choice& answer);
}
