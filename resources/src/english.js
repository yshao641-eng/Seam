// Restore missing apostrophes in English words. Keep the typed spelling
// available for undo. The source text, offsets, and punctuation never change.
const englishModel=APOSTROPHE_DATA;
const wordTags=new Map();
for(const [tag,words] of Object.entries(englishModel.roles))
  for(const w of words.split(' '))wordTags.set(w,tag);
function englishTag(w){
  if(!w)return '#';
  return wordTags.get(w)??(w.endsWith('ing')?'VBG':w.endsWith('ly')?'RB':w.endsWith('ed')?'VBN':'NN');
}
// Log odds for a subject plus auxiliary versus a possessive determiner.
// Trained offline on part-of-speech contexts in tools/english.py.
function itsScore(prev,next,following){
  const a=englishTag(prev),b=englishTag(next),c=englishTag(following);
  const features=['bias','p:'+a,'n:'+b,'r:'+c,'pn:'+a+':'+b,'nr:'+b+':'+c,'left:'+prev,'right:'+next];
  return features.reduce((total,key)=>total+(englishModel.weights[key]||0),0);
}
const contractions=new Map();
for(const form of `
don't doesn't didn't can't couldn't shouldn't wouldn't won't isn't aren't
wasn't weren't hasn't haven't hadn't mustn't needn't mightn't oughtn't
shan't ain't couldn't've shouldn't've wouldn't've can't've won't've
could've should've would've might've must've
I'm I've you're you've you'll you'd we've they've they're they'll they'd
he's she's that's there's here's what's who's how's where's when's why's
what'll who'll that'll there'll there'd how'd where'd what'd who'd
y'all o'clock
`.trim().split(/\s+/)){
  contractions.set(form.toLowerCase().replaceAll("'",''),form);
}
const ambiguousForms=new Set(['its','lets','ill','id','well','were','wed','hell','shell','shed','hed']);
const commonVerbs=new Set(`
be have do go get come see call meet send try keep say take give make ask
let know leave play eat drink talk tell love find need think start stop pay show
look use check watch catch bring run buy pick stay move drive help turn
finish build work wait write read sleep walk put head join text discuss hear
begin chat sit plan learn change fix study open visit hope order speak
`.trim().split(/\s+/));
for(const v of englishModel.verbs.split(' '))commonVerbs.add(v);
const flexibleVerbs=new Set(englishModel.flexible.split(' '));
function contextualContraction(word,prev,next,following){
  // These spellings double as ordinary English words. Require positive
  // evidence for a contraction, such as "lets meet" or "ill be there".
  const clauseStart=!prev||/^(?:and|but|because|if|when|then|so|or|now|think|guess|know|hope|sure|maybe|just|that|please|ok|okay|hey|yes|no|yeah|tomorrow|today|tonight)$/.test(prev);
  if(!next)return;
  if(word==='its'){
    const score=itsScore(prev,next,following);
    if(/^(?:own|first|last|best|worst)$/.test(next)&&following)return;
    if(score>=0.9)return "it's";
    if(clauseStart&&next==='time'&&/^(?:to|for)$/.test(following))return "it's";
    if(!clauseStart||score< -0.45)return;
    if(/^(?:a|an|the|my|your|our|their|his|her|been|not|already|never|always|just|still|too|so|really|very|almost|raining|snowing|getting|going|working|ok|okay|fine|time|me|you|mine|yours|over|here|there|late|cold|hot|true|easy|hard|fun|great|nice|good|bad|beautiful|amazing|important|possible|impossible|worth|better|worse|done)$/.test(next))return "it's";
    return;
  }
  if(!clauseStart)return;
  // Some common verbs, such as "search", also occur frequently as
  // nouns. Require a following complement for their less certain uses.
  const verb=commonVerbs.has(next)||flexibleVerbs.has(next)&&following&&
    /^(IN|DT|PRP|PRP[$]|TO|RB)$/.test(englishTag(following));
  if(word==='lets')return verb||next==='not'?"let's":undefined;
  if(word==='were'){
    if(/^(?:going|gonna|doing|meeting|running|at|working|trying|getting|having|ready|late|back|here|home|done|talking|leaving|on|almost|really|still|not|both|all|happy|friends|sorry|sure)$/.test(next))return "we're";
    return;
  }
  if(word==='id'||word==='wed'||word==='shed'||word==='hed'){
    if(!/^(?:had|like|love|prefer|rather|better|be|say|have|never|probably|really|want|recommend|suggest|go|take|think|do|expect|already)$/.test(next))return;
    return {id:"I'd",wed:"we'd",shed:"she'd",hed:"he'd"}[word];
  }
  if(!verb&&!(englishTag(next)==='RB'&&commonVerbs.has(following)))return;
  if(word==='well'&&/^(?:do|have)$/.test(next)&&/^(?:i|you|we|they|he|she|it)$/.test(following))return;
  return {ill:"I'll",well:"we'll",hell:"he'll",shell:"she'll"}[word];
}
function restoreApostrophes(rows,text){
  const adjacent=(i,d)=>{
    let j=i+d;
    if(/^[ \t]+$/.test(rows[j]?.raw||''))j+=d;
    const t=rows[j]?.raw;
    return [t&&/^[a-z]+$/i.test(t)?t.toLowerCase():'',j];
  };
  let code=false;
  for(let i=0;i<rows.length;i++){
    const row=rows[i],{start,raw}=row;
    if(raw==='\x60'){code=!code;continue;}
    if(code||row.locked||!/^(?:[A-Z]?[a-z]+|[A-Z]+)$/.test(raw))continue;
    const word=raw.toLowerCase();
    const ambiguous=ambiguousForms.has(word);
    if(!ambiguous&&!contractions.has(word))continue;
    // The tokenizer already keeps URLs, email addresses, existing
    // apostrophes, identifiers, and hyphenated words together.
    if(/[@#\\/=]/.test(text[start-1]||'')||/[\\/=]/.test(text[start+raw.length]||''))continue;
    const caps=raw===raw.toUpperCase();
    if(caps&&(ambiguous||raw==='IM'))continue;
    const [prev]=adjacent(i,-1);
    if((word==='wont'||word==='cant')&&/^(?:my|your|our|their|his|her|the)$/.test(prev))continue;
    const [next,j]=adjacent(i,1);
    const [following]=adjacent(j,1);
    let form=ambiguous?contextualContraction(word,prev,next,following):contractions.get(word);
    if(!form)continue;
    if(caps)form=form.toUpperCase();
    else if(raw[0]===raw[0].toUpperCase())form=form[0].toUpperCase()+form.slice(1);
    rows[i]={...row,value:form,auto:false,parts:undefined,englishEdit:true,
      corrected:form,options:[form,raw]};
  }
  return rows;
}
