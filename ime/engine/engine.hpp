#pragma once
#include "predict.hpp"

namespace seam {
// Directly accepted phrases and an optional, bounded snapshot from the
// focused field. Never shared between text services or saved to disk.
struct History {
    wstring cue;
    string previous;
    std::shared_ptr<const Nearby> nearby;
    // A Han word just ended. In literal spacing mode its physical space
    // is already in the host, but this remains a useful language cue.
    bool gap=false,spaceWritten=false;
    int englishRun=0;
    bool operator==(const History& h) const {
        return gap==h.gap&&spaceWritten==h.spaceWritten&&previous==h.previous&&cue==h.cue&&englishRun==h.englishRun&&nearby==h.nearby;
    }
    void consume(const Dictionary& table,wstring_view token,bool separated=false);
};
struct Choice {
    wstring text;
    vector<wstring> options;
    string corrected;
    bool defer=false,weakReading=false;
    void offer(const wstring &option);
    void choose(wstring word);
};
struct Basic {
    wstring value;
    int cost=100000;
    bool automatic=false;
};
string contraction(const Dictionary&,const string& raw,const string& prev,const string& next={},const string& after={});
class Engine {
    const Dictionary& dict;
    Predictor predictor;
    Basic decode(const string& key);
    Choice chinese(const string &key,const History &history,const string& next,bool force,
                   const Repairs& target={},bool grouped=false);
    Choice embedded(const string&,const History&,const string& next);
    Choice longPhrase(const string&,const History&);
    Choice inlineText(const string& token,const History& h);
    Choice word(const string &raw,const History& h,const string& next,const string& after);
    bool mergeable(const string& key)const;
public:
    explicit Engine(const Dictionary& t):dict(t),predictor(t){}
    void watch(const std::atomic<uint32_t>& current,uint32_t job){predictor.watch(current,job);}
    void clear(){predictor.clear();}
    Choice suggest(const string &raw,const History &context={});
    static wstring literal(const string &raw,const History& h);
    static History accept(const Dictionary& table,const History &h,const wstring &value,bool space);
};
}
