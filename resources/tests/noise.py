"""Fixed, single-keystroke perturbations on external conversational sentences."""
import random,math,json,sys
from pathlib import Path
root=Path(sys.argv[1]) if len(sys.argv)>1 else Path('bench')
keys = {ch:(x+[0,.25,.75][y],y) for y,letters in enumerate(['qwertyuiop','asdfghjkl','zxcvbnm']) for x,ch in enumerate(letters)}
for part in ['dev','test']:
    data=json.loads((root/(part+'.json')).read_text(encoding='utf-8'))
    noisy=[]
    rng=random.Random(8172)
    for row in data:
        s=row['input']
        if len(s)<8:continue
        i=rng.randint(1,len(s)-2)
        kind=['adj','swap','omit','repeat'][len(noisy)%4]
        if kind=='adj':
            neighbors=[c for c in keys if c!=s[i] and math.dist(keys[c],keys[s[i]])<1.28]
            t=s[:i]+rng.choice(neighbors)+s[i+1:]
        elif kind=='swap':
            if s[i]==s[i+1]:i=next(j for j in range(1,len(s)-1) if s[j]!=s[j+1])
            t=s[:i]+s[i+1]+s[i]+s[i+2:]
        elif kind=='omit':
            t=s[:i]+s[i+1:]
        else:
            t=s[:i]+s[i]+s[i:]
        noisy.append(dict(row,id=kind+'-'+row['id'],input=t,true_key=s))
    (root/('noise-'+part+'.json')).write_text(json.dumps(noisy,ensure_ascii=False),encoding='utf-8')
    print(part,len(noisy))
