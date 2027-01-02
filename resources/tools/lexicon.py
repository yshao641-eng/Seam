"""Make a compact, syllable-aligned lexicon from Wanxiang and Seam's existing phrases."""
from importlib.util import find_spec
import sys, collections, json, re, math, struct, gzip, unicodedata
from pathlib import Path
from pypinyin import lazy_pinyin
from functools import lru_cache

source=Path(sys.argv[1]) if len(sys.argv)>1 else Path('vendor')
tokens=json.loads(Path('model/vocab.json').read_text(encoding='utf-8'))['tokens']
vocab={w:i for i,w in enumerate(tokens)}
@lru_cache(None)
def plain(key):
    u=unicodedata.normalize('NFD',key.lower()).replace('u\u0308','v')
    return ''.join(c for c in u if 'a'<=c<='z')
nouns=set()
with Path(find_spec('jieba').origin).with_name('dict.txt').open(encoding='utf8') as f:
    for line in f:
        name,_,pos=line.rstrip().split(' ')
        if pos.startswith('n') and len(name)>1:nouns.add(name)
pairs={}
lex=collections.defaultdict(dict)
han=re.compile('[一-龥]+')
def add(word,syllables,freq,priority=0):
    if len(syllables)!=len(word) or not 1<=len(word)<=9 or not all(syllables):return
    key=''.join(syllables)
    if not 1<len(key)<=32 and key not in ['a','e','o']:return
    seq=tuple(pairs.setdefault((ch,sy),len(pairs)) for ch,sy in zip(word,syllables))
    score=priority or min(960,1+round(32*math.log2(freq+1)))+(1024 if word in nouns else 0)
    lex[key][seq]=max(score,lex[key].get(seq,0))

def data(name):
    with (source/(name+'.dict.yaml')).open(encoding='utf-8') as f:
        for line in f:
            items=line.rstrip().split('\t')
            if len(items)!=3 or not items[2].isdigit():continue
            w,py,count=items
            if len(w)>9 or not han.fullmatch(w):continue
            yield w,py,int(count)
for w,py,f in data('zi'):
    if w in vocab and f>=2:add(w,[plain(py)],f)
for w,py,f in data('jichu'):
    threshold=5 if len(w)>2 and w[-1] in '了吧啦呢啊呀吗耶嘞嘛哇哦呗呦哟呐哒' else 60 if len(w)<=6 else 160
    if f<threshold or any(c not in vocab for c in w):continue
    add(w,[plain(s) for s in py.split()],f)
for name in ['diming','mingren','yiren','duoyin']:
    for w,py,f in data(name):
        if len(w)<2 or any(c not in vocab for c in w):continue
        if name!='duoyin' and f<60:continue
        add(w,[plain(s) for s in py.split()],max(230,min(f,9000)))
# Mark existing conversation shortcuts. Their relative priority is used as a
# tie-break, never as a replacement for content in the input.
for filename,priority in [('common.txt',0),('colloquial.txt',2001)]:
    for w in Path('assets',filename).read_text(encoding='utf-8').split():
        if len(w)>1:add(w,lazy_pinyin(w),750,priority)
for word,py in [('哎呦','ai you'),('哎呦我去','ai you wo qu'),('哎呦我去','ai yo wo qu'),
                ('哎呦','ai yo'),('卧槽','wo cao'),('我去','wo qu'),('我靠','wo kao'),
                ('嗯嗯','en en'),('真的服了','zhen de fu le')]:
    add(word,py.split(),500,2005)
digits='零一二三四五六七八九'
def number(n):
    if n<10:return digits[n]
    if n>=100:return '一百'+('零' if 0<n%100<10 else '')+(('一' if 10<=n%100<20 else '')+number(n%100) if n%100 else '')
    return (digits[n//10] if n>=20 else '')+'十'+(digits[n%10] if n%10 else '')
for n in range(121):
    word=number(n)+'岁'
    add(word,lazy_pinyin(word),500,2010 if n>=10 else 2008)

assert len(pairs)<65536
out=bytearray()
size=2
while size<2*len(lex):size*=2
shortcuts={}
for word in Path('assets/shortcuts.txt').read_text(encoding='utf-8').split():
    key=''.join(s[0] for s in lazy_pinyin(word))
    shortcuts.setdefault(key,[]).append(word)
metadata=dict(shortcuts=shortcuts,pairs=list(pairs),size=size,words=sum(len(v) for v in lex.values()),spellings=len(lex))
header=json.dumps(metadata,separators=(',',':'),ensure_ascii=False).encode()
if len(header)%2:header+=b' '
out.extend(struct.pack('<I',len(header)))
out.extend(header)
out.extend(b'\x00\x00')
for k in sorted(lex):
    entries=sorted(lex[k].items(),key=lambda x:-x[1] if x[1]>=2000 else -(x[1]&1023))
    for i,(seq,v) in enumerate(entries):
        first=len(seq)+(v<<4)+(32768 if i+1==len(entries) else 0)
        out.extend(struct.pack('<'+'H'*(len(seq)+1),first,*seq))
print('Pair count',len(pairs),'spellings',len(lex),'words',metadata['words'],'bytes',len(out))
Path('assets/lexicon.gz').write_bytes(gzip.compress(out,compresslevel=7,mtime=0))
print('compressed',Path('assets/lexicon.gz').stat().st_size)
