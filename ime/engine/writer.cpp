#include "writer.hpp"
namespace seam {
namespace {
bool punctuation(wchar_t c){return contains(wstring_view(L",.;:!?"),c);}
bool terminal(wchar_t c){return contains(wstring_view(L".!?。！？"),c);}
bool digitWord(const string& word){return !word.empty()&&std::all_of(word.begin(),word.end(),digit);}
}
bool Writer::domain(const string& label)const{
    if(prefix.empty()||prefix.back()!=L'.'||original.empty()||original.back()!=L'.')return false;
    // A new word after a full stop is ordinary prose, unless this is a
    // recognizable domain, file extension, abbreviation or decimal.
    return original==L"www."||digitWord(label)||(original.size()==2&&label.size()==1)||oneOf(fold(label),
        "com org net edu gov io cn uk co us in dev app me ai ca au ru de eu jp kr cc tv xyz info biz tech store cloud online site "
        "js ts jsx tsx py cs exe cpp txt zip gz md htm html css json xml yml png gif jpeg jpg pdf doc docx xls xlsx ppt pptx mp4 mov mp3 csv");
}
void Writer::setNearby(std::shared_ptr<const Nearby> context){
    if(!active()&&context&&!sentence.english&&!sentence.chinese){
        sentence.initial=sentence.clause=context->newSentence;
        if(!context->newSentence)sentence.previous=context->previous;
    }
    keys.setNearby(context);
    snapshot=std::move(context);
    dropHead();
}
Edit Writer::show(wstring text){
    visible=std::move(text);
    return {visible,false};
}
Edit Writer::end(wstring text,bool consume){
    prefix.clear();visible.clear();original.clear();previousText.clear();
    dotted.clear();beforeDot.clear();
    snapshot.reset();recent={};dropHead();spaced=false;held=0;sentence=Sentence{};
    return {std::move(text),true,consume};
}
Edit Writer::finish(const Dictionary& dict,wstring raw,End action,bool consume,bool carry){
    auto result=render(dict,raw,action);
    auto edit=end(std::move(result.text),consume);
    if(carry)sentence=std::move(result.after);
    return edit;
}
Edit Writer::preview(const Dictionary& dict,const Choice& prediction){
    auto answer=prediction;
    if(keepSpace)retainSpaces(dict,input(),answer);
    if(!composingWord()||answer.text.empty())return {visible,false};
    if(search){
        auto raw=widen(input());
        return show(std::any_of(answer.text.begin(),answer.text.end(),han)?answer.text:raw);
    }
    if(domain(input()))return show(previousText+original+widen(input()));
    if(han(answer.text.back())){
        // Keep an already converted prefix stable while the next letters
        // arrive. The decoder still reconsiders the full raw spelling.
        liveHead=answer.text;liveLength=input().size();
    }else dropHead();
    return show(render(dict,prefix+answer.text).text);
}
Reading Writer::inspect(const Dictionary& d,const Choice& choice)const{
    if(!active())return {};
    if(!composingWord()){
        if(recent.replace(recent.values.text)!=visible)return {};
        return recent;
    }
    if(domain(input()))return {};
    auto proposed=*this;
    if(choice.text.empty()){
        Choice literal;literal.text=widen(input());
        return liveReading(visible,input(),literal);
    }
    auto shown=choice;
    if(keepSpace)retainSpaces(d,input(),shown);
    return liveReading(proposed.preview(d,choice).text,input(),shown);
}
bool Writer::rollover(Stroke key)const{
    // Commit at a plausible phrase break *before* starting a new spelling.
    // Otherwise the 193rd letter was written as a literal suffix to the
    // preceding text and could never join the next Pinyin syllable.
    auto& raw=input();
    if(key.key!=Key::Character||raw.size()<136)return false;
    if(raw.size()>=192)return true;
    if(!lower((char)key.typed)||!contains(string_view("nwthjdzyrkbq"),(char)key.typed))return false;
    for(string_view end:{"shihou","ranhou","danshi","suoyi","yihou","le","ma","ba","nihao","xiexie","chifan","zaijian"})
        if(ends(raw,end))return true;
    return false;
}
Edit Writer::press(const Dictionary& d,Stroke k,const Choice& prediction,int index){
    auto answer=prediction;
    if(keepSpace)retainSpaces(d,input(),answer);
    // Remember only the latest completed token in the live composition.
    // The snapshot is discarded on focus loss, final commit or cancellation.
    const bool boundary=k.key==Key::Space||k.key==Key::Boundary;
    auto raw=boundary&&composingWord()?keys.input():string{};
    auto result=search?searchKey(d,k,answer):handle(d,k,answer,index);
    if(result.finish){recent={};return result;}
    if(boundary&&active()){
        if(!raw.empty()){
            Choice chosen=answer;
            if(chosen.text.empty())chosen.text=widen(raw);
            recent=liveReading(result.text,raw,chosen);
        }else if(recent){
            auto stem=recent.before+recent.values.text;
            if(result.text.compare(0,stem.size(),stem)==0)recent.after=result.text.substr(stem.size());
            else recent={};
        }
    }
    return result;
}
// Only the live query token is ours. Never read an address, rewrite a
// previous query, or add grammar and sentence punctuation to a search.
Edit Writer::searchKey(const Dictionary& d,Stroke stroke,const Choice& answer){
    auto k=stroke.key;
    if(paused()){
        auto passthrough=keys.press(d,k==Key::Submit?Stroke{Key::Finish}:stroke);
        return end(std::move(passthrough.text),passthrough.consume);
    }
    if(k==Key::Character||k==Key::Backspace){
        auto e=keys.press(d,stroke);
        if(e.finish)return end(std::move(e.text),e.consume);
        return show(std::move(e.text));
    }
    auto spelling=widen(input());
    const bool hasInput=!spelling.empty();
    if(k==Key::Boundary&&!searchPunctuation(stroke.typed)){
        // A period, scheme separator, path, e-mail or other URL syntax
        // restores the exact keys, even following an inline Han preview.
        if(contains(wstring_view(L".:/@_#&=%+~-\\"),stroke.typed))keys.protectToken();
        else keys.clear();
        if(hasInput)spelling+=stroke.typed;
        return end(std::move(spelling),hasInput);
    }
    bool convert=k!=Key::Cancel&&k!=Key::Literal&&
        std::any_of(answer.text.begin(),answer.text.end(),han);
    wstring result=convert?answer.text:spelling;
    if(k==Key::Space||k==Key::ForceSpace)result+=L' ';
    // A user-supplied question mark, comma or closing quote should not
    // undo the preceding search. URL paths are already in verbatim mode.
    if(k==Key::Boundary&&hasInput)result+=stroke.typed;
    keys.clear();
    bool pass=k==Key::Submit||k==Key::Finish||k==Key::External||(k==Key::Boundary&&!hasInput);
    return end(std::move(result),!pass);
}
Edit Writer::handle(const Dictionary& dict,Stroke key,const Choice& answer,int index){
    const Key k=key.key;
    const bool symbol=k==Key::Boundary;
    const bool separator=k==Key::Space;
    const bool submit=k==Key::Submit;
    const bool forward=submit||k==Key::Finish||k==Key::External;
    auto raw=keys.input();
    const bool typing=keys.active();
    if(paused()||(!active()&&k!=Key::Character)){
        auto e=keys.press(dict,submit?Stroke{Key::Finish}:key,answer,index);
        return end(std::move(e.text),e.consume);
    }
    if(k==Key::Cancel||k==Key::Literal){
        if(!composingWord()&&recent&&recent.replace(recent.values.text)==visible){
            auto text=recent.replace(widen(recent.keys));
            keys.clear();
            return end(std::move(text));
        }
        // Escape restores only the most recent spelling. Earlier words of
        // this phrase keep their current form, including capitalization.
        auto text=typing?render(dict,prefix).text+Engine::literal(raw,keys.left()):
                        original.empty()?visible:previousText+original;
        keys.clear();
        return end(std::move(text));
    }
    if(!typing&&k==Key::Backspace){
        // Backspace after an explicit space deletes that space. Remove
        // one displayed scalar, never the preceding paragraph or field.
        auto out=visible;
        if(!out.empty()){
            if(out.back()>=0xdc00&&out.back()<=0xdfff&&out.size()>1&&
               out[out.size()-2]>=0xd800&&out[out.size()-2]<=0xdbff)out.pop_back();
            out.pop_back();
        }
        keys.clear();return end(std::move(out));
    }
    if(separator&&spaced){
        if(keepSpace&&visible.size()>=2&&visible.back()==L' '&&
           (han(visible[visible.size()-2])||contains(wstring_view(L"。，；：？！"),visible[visible.size()-2]))){
            keys.clear();
            return end(visible+L" ");
        }
        auto text=prefix+keys.display();
        keys.clear();
        dotted.clear();beforeDot.clear();
        previousText.clear();original=std::move(text);original+=L' ';
        prefix=render(dict,original,End::DoubleSpace).text;
        return show(prefix);
    }
    if(!typing&&separator){
        spaced=true;
        dotted.clear();beforeDot.clear();
        if(!prefix.empty()&&terminal(prefix.back())){
            keys.clear();return finish(dict,prefix+L" ",End::Keep,true,true);
        }
        prefix+=L' ';original+=L' ';
        return show(render(dict,prefix).text);
    }
    spaced=separator;
    if(k==Key::Character||k==Key::Backspace){
        auto e=keys.press(dict,key,answer,index,keepSpace);
        if(e.finish){
            if(k==Key::Backspace&&!prefix.empty()&&e.text.empty()){
                dropHead();return show(render(dict,prefix).text);
            }
            return end(render(dict,prefix).text+e.text,e.consume);
        }
        if(domain(input()))return show(previousText+original+widen(input()));
        if(liveLength>input().size()||input().size()<raw.size())dropHead();
        if(liveLength&&liveLength<=input().size())
            return show(render(dict,prefix+liveHead).text+widen(input().substr(liveLength)));
        // Keep the incomplete part literal while typing. Grammar is applied
        // once the model returns or the next real boundary arrives.
        auto start=render(dict,prefix).text;
        if(!start.empty()&&punctuation(start.back())&&!e.text.empty()&&e.text.front()!=L' ')start+=L' ';
        return show(start+e.text);
    }
    dropHead();
    auto previous=render(dict,prefix).text;
    const auto literal=Engine::literal(raw,keys.left());
    if(k==Key::ForceSpace){
        auto e=keys.press(dict,{Key::Accept},answer,index);
        return end(render(dict,prefix+e.text).text+L" ");
    }
    if((typing&&domain(raw))||(!dotted.empty()&&symbol&&
            contains(wstring_view(L"@/_\\"),key.typed))){
        auto full=(dotted.empty()?previousText+original:beforeDot+dotted)+widen(raw);
        if(separator)full+=L' ';
        else if(symbol)full+=key.typed;
        keys.clear();
        if(symbol&&Keyboard::marker(key.typed))keys.press(dict,key);
        return end(std::move(full),!forward);
    }
    if(symbol&&(Keyboard::marker(key.typed)||key.typed==L'-')){
        // Protected tokens are never passed through sentence editing.
        auto e=keys.press(dict,key,answer,index);
        if(!typing&&key.typed==L'/'&&(ends(prefix,L"http:")||ends(prefix,L"https:")))
            previous=previousText+original;
        if(!e.consume)e.text+=key.typed;
        return end(previous+e.text);
    }
    const bool mark=symbol&&punctuation(key.typed);
    auto command=(submit||mark)?Stroke{Key::Accept}:key;
    auto e=keys.press(dict,command,answer,index,keepSpace);
    if(!e.finish){
        return show(render(dict,prefix+e.text).text);
    }
    if(index>0)return end(previous+e.text,e.consume);
    if(mark||separator){
        if(mark&&key.typed==L'.'&&raw.find(' ')==string::npos){
            if(dotted.empty())beforeDot=previous;
            dotted+=literal+L".";
        }else{dotted.clear();beforeDot.clear();}
        previousText=std::move(previous);
        original=literal+(mark?wstring(1,key.typed):L" ");
        prefix+=e.text;
        if(mark)prefix+=key.typed;
        ++held;
        // Do not keep a whole message as one undo unit. Only a short
        // expression is revisable. A new snapshot is taken at each cut.
        if(prefix.size()>=192||(separator&&held>=8&&!endsAny(prefix,{L" a ",L" an "})))
            return finish(dict,prefix,End::Keep,true,true);
        keys.setNearby(Nearby::withPhrase(dict,snapshot,prefix));
        return show(render(dict,prefix).text);
    }
    if(symbol&&!e.consume)e.text+=key.typed;
    return finish(dict,prefix+e.text,submit?End::Return:End::Keep,!forward);
}
}
