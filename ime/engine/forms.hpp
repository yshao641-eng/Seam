#pragma once
#include "engine.hpp"
#include <functional>

namespace seam {
// Keep explicit spelling boundaries, quantities and short language cues
// consistent in the background model and the time-limited keyboard path.
using ReadSide=std::function<wstring(const string&,const History&)>;
Choice writtenForm(const Dictionary&,const string& raw,const History&,const string& next,const ReadSide&);
wstring clockReading(string_view spelling);
bool reconsiderWord(const string& raw);
bool markedPlace(string_view spelling);
}
