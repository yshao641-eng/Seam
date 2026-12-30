#include "writer.hpp"
namespace duet {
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
    snapshot.reset();dropHead();spaced=false;held=0;sentence=Sentence{};
    return {std::move(text),true,consume};
}
Edit Writer::finish(const Dictionary& dict,wstring raw,End action,bool consume,bool carry){
    auto result=polish(dict,sentence,raw,action);
    auto edit=end(std::move(result.text),consume);
    if(carry)sentence=std::move(result.after);
    return edit;
}
Edit Writer::preview(const Dictionary& dict,const Choice& answer){
    if(!composingWord()||answer.text.empty())return {visible,false};
    if(domain(input()))return show(previousText+original+widen(input()));
    if(han(answer.text.back())){
        // Keep an already converted prefix stable while the next letters
        // arrive. The decoder still reconsiders the full raw spelling.
        liveHead=answer.text;liveLength=input().size();
    }else dropHead();
    return show(polish(dict,sentence,prefix+answer.text).text);
}
Edit Writer::press(const Dictionary& dict,Stroke key,const Choice& answer,int index){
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
        // Escape restores only the most recent spelling. Earlier words of
        // this phrase keep their current form, including capitalization.
        auto text=typing?polish(dict,sentence,prefix).text+Engine::literal(raw,keys.left()):
                        original.empty()?visible:previousText+original;
        keys.clear();
        return end(std::move(text));
    }
    if(!typing&&k==Key::Backspace){
        // A separator may have been suppressed after Han. Delete exactly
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
        auto text=prefix+keys.display();
        keys.clear();
        dotted.clear();beforeDot.clear();
        previousText.clear();original=std::move(text);original+=L' ';
        prefix=polish(dict,sentence,original,End::DoubleSpace).text;
        return show(prefix);
    }
    if(!typing&&separator){
        spaced=true;
        dotted.clear();beforeDot.clear();
        if(!prefix.empty()&&terminal(prefix.back())){
            keys.clear();return finish(dict,prefix+L" ",End::Keep,true,true);
        }
        prefix+=L' ';original+=L' ';
        return show(polish(dict,sentence,prefix).text);
    }
    spaced=separator;
    if(k==Key::Character||k==Key::Backspace){
        auto e=keys.press(dict,key,answer,index);
        if(e.finish){
            if(k==Key::Backspace&&!prefix.empty()&&e.text.empty()){
                dropHead();return show(polish(dict,sentence,prefix).text);
            }
            return end(polish(dict,sentence,prefix).text+e.text,e.consume);
        }
        if(domain(input()))return show(previousText+original+widen(input()));
        if(liveLength>input().size()||input().size()<raw.size())dropHead();
        if(liveLength&&liveLength<=input().size())
            return show(polish(dict,sentence,prefix+liveHead).text+widen(input().substr(liveLength)));
        // Keep the incomplete part literal while typing. Grammar is applied
        // once the model returns or the next real boundary arrives.
        auto start=polish(dict,sentence,prefix).text;
        if(!start.empty()&&punctuation(start.back())&&!e.text.empty()&&e.text.front()!=L' ')start+=L' ';
        return show(start+e.text);
    }
    dropHead();
    auto previous=polish(dict,sentence,prefix).text;
    const auto literal=Engine::literal(raw,keys.left());
    if(k==Key::ForceSpace){
        auto e=keys.press(dict,{Key::Accept},answer,index);
        return end(polish(dict,sentence,prefix+e.text).text+L" ");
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
    auto e=keys.press(dict,command,answer,index);
    if(!e.finish){
        return show(polish(dict,sentence,prefix+e.text).text);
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
        return show(polish(dict,sentence,prefix).text);
    }
    if(symbol&&!e.consume)e.text+=key.typed;
    return finish(dict,prefix+e.text,submit?End::Return:End::Keep,!forward);
}
}
