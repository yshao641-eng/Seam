#pragma once
#include "net.hpp"
#include "semantics.hpp"

namespace duet {
struct Word {
    wstring text;
    double frequency=0;
    int priority=0,chat=0;
    bool noun=false;
};
struct Hypothesis {
    wstring text;
    string corrected;
    double cost=0, chat=0, penalty=0, neural=0, score=0;
    int priority=0;
    uint64_t nouns=0;
    bool alternative=false;
};
using Beam=vector<Hypothesis>;
using Repairs=vector<std::pair<string,double>>;
class Predictor {
    const Dictionary& table;
    Network lm;
    Meanings meanings;
    std::unordered_map<string,vector<Word>> entries;
    std::unordered_set<string> syllables,prefixes;
    std::unordered_map<string,vector<string>> missing;
    std::unordered_map<string,string> sounds;
    std::array<string,26> neighbors;
    vector<Byte> reachable(const string& key)const;
    Repairs variants(const string &key,bool exact,bool weak,bool fuzzy=false)const;
    Repairs paired(const string& key);
    Beam paths(const string& key,int limit);
    double nounBias(const Hypothesis& h,const wstring& left) const;
    void score(Beam& pool,const wstring& context);
    Beam readings(const string& key,const wstring& context);
    void applyTopics(const string& key,Beam& ranked,const wstring& context,const Nearby* nearby);
    void applyReference(Beam&,const wstring& context,const Nearby* nearby);
public:
    explicit Predictor(const Dictionary& t);
    void watch(const std::atomic<uint32_t>& current,uint32_t job){lm.watch(current,job);}
    bool stale()const{return lm.stale();}
    void clear();
    const vector<Word>& lookup(const string& key);
    bool syllable(const string& key)const{return syllables.count(key)!=0;}
    bool pronounceable(const string& key)const;
    bool needsObject(const string& key,wstring_view left);
    bool neighborEdit(const string& a,const string& b)const;
    Repairs repairSyllable(const string& key)const;
    Beam predict(const string& key,const wstring &context={},const wstring &right={},
                 const Repairs& target={},bool edit=true,const Nearby* nearby=nullptr);
};
}
