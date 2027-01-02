#include "keyboard.hpp"
#include "forms.hpp"
namespace seam {
bool Keyboard::marker(wchar_t c){
    // Latin letters outside ASCII and combining accents belong to the
    // same word. Do not reinterpret the remaining letters in e.g. Cécile.
    const bool accent=(c>=0xc0&&c<=0x24f&&c!=0xd7&&c!=0xf7)||
                      (c>=0x300&&c<=0x36f)||(c>=0x1e00&&c<=0x1eff);
    return accent||c==L'@'||c==L'#'||c==L'/'||c==L'\\'||c==L'_'||c==L'='||c==96;
}
void Keyboard::resetInput(){
    accepted.clear();acceptedLength=0;shown.clear();raw.clear();dot=0;
    history.nearby.reset();
}
bool Keyboard::resolution(Stroke k)const{
    if(!active()||pending()||dot||k.key==Key::Literal||k.key==Key::Cancel||k.key==Key::Backspace)return false;
    if(k.key==Key::Character)return raw.size()>=192;
    return !(k.key==Key::Boundary&&(marker(k.typed)||k.typed=='-'));
}
Edit Keyboard::press(const Dictionary& dict,Stroke key,const Choice &answer,int index,bool keepSpace){
    if(paused()){
        if(key.key==Key::Cancel){clear();return {{},true,true};}
        if(key.key==Key::Boundary&&key.typed==96){code=!code;verbatim=false;}
        if(key.key==Key::Space||key.key==Key::Accept||key.key==Key::Finish||key.key==Key::ForceSpace){
            // Protection is local to one token. An accidental unmatched
            // backtick must not switch off conversion for the rest of a
            // paragraph. A matched pair can still end the token earlier.
            verbatim=code=false;
        }
        history=History{};
        // A protected token is never put into the predictor. On Windows,
        // these keystrokes continue to the focused application.
        return {{},true,false};
    }
    if(key.key==Key::Character){
        if(dot){
            // A single dot followed immediately by another label may be a
            // domain name. A run of dots is regular punctuation.
            bool address=dot==1;
            auto s=(address?Engine::literal(raw,history)+L".":shown)+key.typed;
            resetInput();history=History{};verbatim=address;
            return {s,true};
        }
        if(raw.size()>=192){
            auto s=answer.text.empty()?Engine::literal(raw,history):answer.text;
            s+=key.typed;resetInput();history=History{};
            return {s,true};
        }
        raw.push_back((char)key.typed);
        shown=acceptedLength?accepted+L" "+widen(raw.substr(acceptedLength)):Engine::literal(raw,history);
        return {shown,false};
    }
    if(key.key==Key::Backspace&&active()){
        if(dot>1){--dot;shown.pop_back();return {shown,false};}
        if(dot)dot=0;
        else raw.pop_back();
        if(raw.size()<acceptedLength){acceptedLength=0;accepted.clear();}
        if(!active()){resetInput();return {{},true};}
        if(acceptedLength)shown=accepted+(pending()&&!keepSpace?L"":L" "+widen(raw.substr(acceptedLength)));
        else shown=Engine::literal(raw,history);
        return {shown,false};
    }
    if(key.key==Key::Cancel){
        // Escape cancels the live part without deleting earlier words the
        // user already accepted while the ambiguity window was open.
        auto s=accepted;
        resetInput();history=History{};
        return {s,true};
    }
    if(!active()){
        // A Unicode packet (such as an emoji) belongs to the app. Restore
        // a deferred separator before it, then pass the packet through.
        if(key.key==Key::External&&history.gap&&!history.spaceWritten){
            history=History{};
            return {L" ",true,false};
        }
        if(key.key==Key::Boundary&&marker(key.typed)){
            code=key.typed==96;
            verbatim=!code;
        }
        history=History{};
        return {{},true,false};
    }
    const bool symbol=key.key==Key::Boundary;
    const bool hard=key.key==Key::Literal||(symbol&&(marker(key.typed)||key.typed==L'-'));
    wstring chosen=answer.text;
    if(index>0&&(size_t)index<=answer.options.size())chosen=answer.options[index-1];
    if(hard||chosen.empty())chosen=Engine::literal(raw,history);
    // Single-letter list markers such as (a), a) and [a] are common in
    // English documents. A Han context can still end a parenthesis in 啊.
    if(symbol&&!index&&raw=="a"&&(key.typed==L')'||key.typed==L']')&&
       !history.gap&&(!history.nearby||!history.nearby->afterHan))chosen=L"a";
    if(pending()&&key.key!=Key::Literal){chosen=accepted;if(!chosen.empty()&&(keepSpace||!han(chosen.back())))chosen+=L' ';}
    if(dot)chosen=hard?Engine::literal(raw,history)+wstring(dot,L'.'):shown;
    // Waiting for another syllable or an English disambiguator is bounded.
    // The current result is already visible directly at the caret.
    bool space=key.key==Key::Space;
    bool separated=keepSpace&&!chosen.empty()&&han(chosen.back());
    // 啊 and 了 may turn out to start a Latin phrase. Keep one word of
    // look-ahead while still displaying the physical space immediately.
    if(space&&(!separated||reconsiderWord(raw))&&!pending()&&!dot&&!index&&answer.defer){
        accepted=chosen;raw+=' ';acceptedLength=raw.size();
        shown=chosen;
        if(!shown.empty()&&(keepSpace||!han(shown.back())))shown+=L' ';
        return {shown,false};
    }
    if(symbol&&key.typed==L'.'&&!pending()&&dot<3&&!index&&
       raw.find(' ')==string::npos&&(dot||chosen!=Engine::literal(raw,history)||raw=="www")){
        ++dot;shown=chosen+L".";return {shown,false};
    }
    if(symbol){
        chosen+=key.typed;
        if(key.typed==96)code=true;
        else if(marker(key.typed)||key.typed==L'-'||ends(chosen,L"http:")||ends(chosen,L"https:"))verbatim=true;
    }
    if(space&&!dot&&!pending())history=Engine::accept(dict,history,chosen,true);
    else history=History{};
    if(key.key==Key::ForceSpace||(space&&(keepSpace||chosen.empty()||!han(chosen.back())||pending())))chosen+=L' ';
    history.spaceWritten=keepSpace&&history.gap;
    resetInput();
    return {chosen,true,key.key!=Key::Finish&&key.key!=Key::External};
}
}
