"""Measure the visible typing result, including automatic editing.

Uses the same local English samples as evaluate.py. The perturbation test is
synthetic. It does not assume every difference in the original data is wrong.
"""
import argparse
from collections import Counter
import json
import random
import re
from pathlib import Path
from evaluate import HERE,run

def changed(a,b):
    if a==b:return 'unchanged'
    if a.lower().replace("'",'').replace(' ','')==b.lower().replace("'",'').replace(' ',''):
        return 'case_spaces_apostrophes'
    if re.sub(r"[\W_]+",'',a.lower())==re.sub(r"[\W_]+",'',b.lower()):return 'punctuation'
    return 'other'

def type_lines(out,items):
    outputs=[]
    for text,line in zip(items,run(out,'writing',items)):
        assert line.startswith(text+' -> ')
        outputs.append(line[len(text)+4:])
    return outputs

def mistakes(samples):
    rng=random.Random(48071)
    rows=['qwertyuiop','asdfghjkl','zxcvbnm']
    keys={c:(i+(0,.25,.75)[j],j) for j,row in enumerate(rows) for i,c in enumerate(row)}
    for line in samples:
        # One internal slip per line in a lowercase word of 5–14 letters.
        words=[word for word in re.findall(r'\b[a-zA-Z]{2,14}\b',line)]
        choices=[n for n,w in enumerate(words) if n and len(w)>=5 and w.islower()]
        if not choices:continue
        n=rng.choice(choices)
        left,word=words[n-1],words[n]
        i=rng.randrange(1,len(word)-1)
        kind=rng.choice(['neighbor','transpose','extra','missing'])
        if kind=='neighbor':
            x,y=keys[word[i]]
            other=rng.choice([c for c,(cx,cy) in keys.items() if 0<(cx-x)**2+(cy-y)**2<=1.6])
            wrong=word[:i]+other+word[i+1:]
        elif kind=='transpose':
            wrong=word[:i]+word[i+1]+word[i]+word[i+2:]
        elif kind=='extra':wrong=word[:i+1]+word[i:]
        else:wrong=word[:i]+word[i+1:]
        if wrong==word:continue
        yield left+' '+wrong,left+' '+word,kind

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('bench',type=Path)
    p.add_argument('--out',type=Path,default=HERE/'dist')
    args=p.parse_args()
    for name in ['english-test','english-extra']:
        items=[row['input'] for row in json.loads((args.bench/(name+'.json')).read_text(encoding='utf-8'))]
        counts=Counter(changed(a,b) for a,b in zip(items,type_lines(args.out,items)))
        print(name,dict(counts),flush=True)
        if name!='english-test':continue
        pairs=list(mistakes(items))
        correct=[clean for _,clean,_ in pairs]
        original=type_lines(args.out,correct)
        noisy=type_lines(args.out,[wrong for wrong,_,_ in pairs])
        results={}
        for (_,clean,kind),a,b in zip(pairs,original,noisy):
            r=results.setdefault(kind,Counter())
            r['total']+=1
            expected=clean.split()[-1]
            if a.split() and a.lower().split()[-1]==expected:r['retained_clean']+=1
            if b.split() and b.lower().split()[-1]==expected:r['restored']+=1
        print('synthetic',json.dumps(results,sort_keys=True),flush=True)

if __name__=='__main__':
    main()
