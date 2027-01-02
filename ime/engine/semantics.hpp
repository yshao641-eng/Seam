#pragma once
#include "text.hpp"

namespace seam {
// A snapshot is confined to one active composition. Longer-range evidence
// consists of vocabulary IDs and distances, never the document paragraphs.
struct Nearby {
    static constexpr int MaxUnits=2048;
    static constexpr int MaxParagraphs=4;
    struct Term {uint32_t id;float weight;bool recent;};
    vector<Term> terms;
    wstring immediate,priorClause;
    string previous;
    wchar_t referent=0;
    bool newSentence=true,afterHan=false;
    static std::shared_ptr<const Nearby> collect(const Dictionary&,wstring_view before,bool fromField=true);
    static std::shared_ptr<const Nearby> withPhrase(const Dictionary&,const std::shared_ptr<const Nearby>&,
                                                   wstring_view phrase);
};

class Meanings {
    const uint64_t *ids;
    const Byte *tags;
    const int8_t *vectors,*prototypes;
public:
    static constexpr uint32_t Missing=UINT32_MAX;
    explicit Meanings(const Dictionary &dict):
        ids(reinterpret_cast<const uint64_t*>(dict.data+pack::conceptKeys)),
        tags(dict.data+pack::conceptTags),vectors(reinterpret_cast<const int8_t*>(dict.data+pack::vectors)),
        prototypes(reinterpret_cast<const int8_t*>(dict.data+pack::prototypes)){}
    static uint64_t key(wstring_view word);
    uint32_t find(wstring_view word)const;
    unsigned tag(wstring_view word)const;
    double similarity(uint32_t a,uint32_t b)const;
    double sentence(wstring_view phrase,wstring_view left)const;
    double evidence(wstring_view candidate,const Nearby& nearby,double *recent=nullptr)const;
    bool defined(wstring_view candidate)const;
};
}
