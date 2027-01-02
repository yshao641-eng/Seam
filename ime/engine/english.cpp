#include "engine.hpp"
namespace seam {
namespace {
inline bool subjectBoundary(const string &prev) {
    return prev.empty()||oneOf(prev,"and but because if when then so or now think guess know hope sure maybe just that please ok okay hey yes no yeah tomorrow today tonight");
}
inline double weight(string_view s) {
    // Do not inherit the host application's locale for decimal separators.
    double v=0,scale=1;
    bool negative=!s.empty()&&s.front()=='-',decimal=false;
    for(char c:s) {
        if(c=='.')decimal=true;
        if(!digit(c))continue;
        v=v*10+c-'0';if(decimal)scale*=10;
    }
    return (negative?-v:v)/scale;
}
string tag(const Dictionary& dict,const string &word) {
    if(word.empty())return "#";
    auto value=dict.tags(word);
    if(!value.empty())return string(value);
    if(ends(word,"ing"))return "VBG";
    if(ends(word,"ly"))return "RB";
    if(ends(word,"ed"))return "VBN";
    return "NN";
}
}
string contraction(const Dictionary& dict,const string &raw,const string &prev,const string &next,const string &after) {
    if(raw.empty())return {};
    const bool caps=std::all_of(raw.begin(),raw.end(),upper);
    if(!caps&&!std::all_of(raw.begin()+1,raw.end(),lower))return {};
    const auto key=fold(raw);
    if(caps&&(key=="im"||dict.contractions(key).empty()))return {};
    if(oneOf(key,"wont cant")&&oneOf(prev,"my your our their his her the"))return {};
    auto result=string(dict.contractions(key));
    if(result.empty()&&!next.empty()){
        const bool atStart=subjectBoundary(prev);
        if(key=="its"){
            string a=tag(dict,prev),b=tag(dict,next),c=tag(dict,after);
            double odds=0;
            for(auto &item:vector<string>{"bias","p:"+a,"n:"+b,"r:"+c,"pn:"+a+":"+b,"nr:"+b+":"+c,"left:"+prev,"right:"+next})
                odds+=weight(dict.odds(item));
            if(oneOf(next,"own first last best worst")&&!after.empty())return {};
            if(odds>=.9 ||(atStart&&next=="time"&&oneOf(after,"to for")) ||
               (atStart&&odds>=-.45&&oneOf(next,"a an the my your our their his her been not already never always just still too so really very almost raining snowing getting going working ok okay fine time me you mine yours over here there late cold hot true easy hard fun great nice good bad beautiful amazing important possible impossible worth better worse done")))result="it's";
        }else if(atStart){
            bool verb=dict.verbs(next)=="2"||
                (dict.verbs(next)=="1"&&!after.empty()&&oneOf(tag(dict,after),"IN DT PRP PRP$ TO RB"));
            if(key=="lets"&&(verb||next=="not"||
               (oneOf(next,"then just now also first really all")&&!dict.verbs(after).empty())))result="let's";
            else if(key=="were"&&oneOf(next,"going gonna doing meeting running at working trying getting having ready late back here home done talking leaving on almost really still not both all happy friends sorry sure"))result="we're";
            else if(oneOf(key,"id wed shed hed")&&oneOf(next,"had like love prefer rather better be say have never probably really want recommend suggest go take think do expect already"))
                result=key=="id"?"I'd":key=="wed"?"we'd":key=="shed"?"she'd":"he'd";
            else if(verb||(tag(dict,next)=="RB"&&dict.verbs(after)=="2")){
                if(key=="well"&&oneOf(next,"do have")&&oneOf(after,"i you we they he she it"))return {};
                if(key=="ill")result="I'll";
                if(key=="well")result="we'll";
                if(key=="hell")result="he'll";
                if(key=="shell")result="she'll";
            }
        }
    }
    if(!result.empty()) {
        if(caps){for(auto &c:result)if(lower(c))c-=32;}
        else if(upper(raw[0])&&lower(result[0]))result[0]-=32;
    }
    return result;
}
}
