"""Build a small English part-of-speech index and an it's/its logistic model.
Only the UD English EWT training annotations are used. No drafts or test data.
"""
from collections import Counter, defaultdict
import json
import math
from pathlib import Path
import re
import sys
import hashlib

src = Path(sys.argv[1]) if len(sys.argv)>1 else Path('vendor/en_ewt-ud-train.conllu')
assert hashlib.sha256(src.read_bytes()).hexdigest()=='3fb78e2b55482c8ee00caa653af436c88c9e5bc9a73ce26e4ae3ddc79d2b7e7b'

def normalize(s):
    s=s.lower()
    return s if re.fullmatch('[a-z]+',s) else ''

sentences=[]
tags=defaultdict(Counter)
for block in src.read_text(encoding='utf-8').split('\n\n'):
    seq=[]
    for line in block.splitlines():
        cols=line.split('\t')
        if not cols[0].isdigit() or len(cols)!=10: continue
        word=normalize(cols[1])
        if word: tags[word][cols[4]]+=1
        seq.append((word,cols[2],cols[3],cols[4]))
    if seq: sentences.append(seq)

def fallback(w):
    if not w: return '#'
    if w.endswith('ing'): return 'VBG'
    if w.endswith('ly'): return 'RB'
    if w.endswith('ed'): return 'VBN'
    return 'NN'
roles={}
verbs=[]
flexible=[]
for word,counts in tags.items():
    if len(word)>22: continue
    most,n=counts.most_common(1)[0]
    if most.startswith('NN'): most='NN'
    if most.startswith('JJ'): most='JJ'
    # Rare tokens default to their spelling-based class.
    if n>=2 and most!=fallback(word):
        roles[word]=most
    bare=counts['VB']+counts['VBP']
    if bare>=2 and bare>=sum(counts.values())*.63: verbs.append(word)
    elif bare>=3 and bare>=sum(counts.values())*.25: flexible.append(word)
def tag(w):
    return roles.get(w,fallback(w))
def features(p,n,r):
    a,b,c=map(tag,(p,n,r))
    return ['bias','p:'+a,'n:'+b,'r:'+c,'pn:'+a+':'+b,'nr:'+b+':'+c,'left:'+p,'right:'+n]
examples=[]
for s in sentences:
    for i,(w,lemma,pos,xpos) in enumerate(s):
        if w in {'it','she','he'} and i+1<len(s) and s[i+1][1] in {'be','have'} and s[i+1][2:] == ('AUX','VBZ'):
            label,after=1,i+2
        elif w in {'its','his','her','their','our','my','your'} and xpos=='PRP$':
            label,after=0,i+1
        else:
            continue
        prev=s[i-1][0] if i else ''
        nxt=s[after][0] if after<len(s) else ''
        other=s[after+1][0] if after+1<len(s) else ''
        if not nxt: continue
        examples.append((features(prev,nxt,other),label,1 if w in {'it','its'} else 0.16))
# Weighted logistic regression, with L2 regularization and a fixed step size.
# The most common context classes carry information even for new words.
counts=Counter(f for fs,_,_ in examples for f in fs)
rows=[([f for f in fs if counts[f]>=3],y,w) for fs,y,w in examples]
weights={f:0.0 for f in counts if counts[f]>=3}
step=1.3/sum(w for _,_,w in rows)
for iteration in range(180):
    grad={f:-1.5*v for f,v in weights.items()}
    for fs,y,w in rows:
        z=sum(weights[f] for f in fs)
        err=(y-1/(1+math.exp(-z)))*w
        for f in fs:grad[f]+=err
    for f in weights:weights[f]+=step*grad[f]
by_tag=defaultdict(list)
for word,role in sorted(roles.items()):by_tag[role].append(word)
model={'flexible':' '.join(sorted(flexible)),'roles':{k:' '.join(v) for k,v in by_tag.items()},'verbs':' '.join(sorted(verbs)),
       'weights':{f:round(w,4) for f,w in weights.items()}}
Path('assets/english.json').write_text(json.dumps(model,sort_keys=True,separators=(',',':')),encoding='utf-8')
print(len(rows),'training contexts,',len(weights),'features,',len(verbs),'bare verbs,',len(roles),'tagged words')
