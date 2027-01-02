"""Build the read-only, shareable native prediction tables from Seam's assets."""
from array import array
from pathlib import Path
import hashlib, gzip, io, json, math, re, struct, sys
HERE=Path(__file__).resolve().parent
BASE=HERE.parent/'resources'
ASSETS=BASE/'assets'
SOURCE=BASE/'src'

def u32(n):return struct.pack('<I',n)
def read(p):return p.read_text(encoding='utf-8')
def payload(a):
    if sys.byteorder=='big':a.byteswap()
    return a.tobytes()
def load(p):return json.loads(read(p))

def sense_table(semantic,count,width,header,segment):
    """Put related terms and their weighted centroids in the BGE space.

    The normal, offline build only needs Python's standard library. A new
    anchor must be in the portable vocabulary, or this build fails loudly.
    """
    ids={v[0]:i for i,v in enumerate(struct.iter_unpack('<Q',semantic[12:12+8*count]))}
    vectors=memoryview(semantic)[12+9*count:].cast('b')
    def index(word):
        code=int.from_bytes(word.encode('utf-16-be'),'big')
        if code not in ids:
            raise ValueError(f'{word} is missing from the semantic index. Rebuild with tools/semantics.py.')
        return ids[code]
    rows={}
    for line in read(HERE/'engine/senses.txt').splitlines():
        if not line or line.startswith('#'):continue
        target,*terms=line.split()
        mark=terms.index('|')
        strong=sorted({index(w) for w in terms[:mark]})
        weak=sorted({index(w) for w in terms[mark+1:]}-set(strong))
        assert index(target) not in rows and strong
        rows[index(target)]=strong,weak
    header+=['struct Sense {uint32_t candidate,begin,weak,end;};',
             'constexpr Sense senses[]={']
    anchors=[]
    prototypes=array('b')
    for candidate,(strong,weak) in sorted(rows.items()):
        start=len(anchors)
        anchors.extend(strong+weak)
        header.append('{%d,%d,%d,%d},'%(candidate,start,start+len(strong),len(anchors)))
        values=[0]*width
        for item,weight in [(candidate,2)]+[(a,2) for a in strong]+[(a,1) for a in weak]:
            for j,c in enumerate(vectors[item*width:(item+1)*width]):
                values[j]+=weight*c
        scale=320/math.sqrt(sum(x*x for x in values))
        prototypes.extend(max(-127,min(127,round(x*scale))) for x in values)
    header+=['};','constexpr uint32_t anchors[]={'+','.join(str(i) for i in anchors)+'};']
    segment('prototypes',prototypes.tobytes())

def build(out):
    out.mkdir(exist_ok=True,parents=True)
    data=io.BytesIO()
    header=['#pragma once','#include <stdint.h>','namespace seam { namespace pack {']
    def constant(name,n):header.append('constexpr uint32_t %s = %du;'%(name,n))
    def segment(name,raw):
        data.write(b'\0'*(-data.tell()%64))
        constant(name,data.tell())
        constant(name+'Size',len(raw))
        data.write(raw)
    def strings(name,mapping):
        content=bytearray()
        offsets=array('I')
        for key,item in sorted(mapping.items()):
            assert '\0' not in key and key
            offsets.append(len(content))
            content.extend(key.encode()+b'\0'+item.encode()+b'\0')
        segment(name,payload(offsets))
        segment(name+'Data',content)
    data.write(b'Seam TSF\x04\x00')
    # Pinyin syllable lookup is computed once at build time instead of at
    # activation in every application. Collision checks still use full keys.
    lex=gzip.decompress((ASSETS/'lexicon.gz').read_bytes())
    n=struct.unpack_from('<I',lex)[0]
    meta=json.loads(lex[4:4+n])
    recordBytes=lex[4+n:]
    records=array('H')
    records.frombytes(recordBytes)
    if sys.byteorder=='big':records.byteswap()
    segment('records',recordBytes)
    pairs=meta['pairs']
    assert all(ord(c)<65536 and len(s)<=7 and s.isascii() for c,s in pairs)
    segment('pairs',b''.join(struct.pack('<H8s',ord(c),s.encode('ascii')) for c,s in pairs))
    # Reverse reading index. This also preserves alternate pronunciations
    # so a semantic substitution must match the syllables the user typed.
    by_char=sorted(range(len(pairs)),key=lambda i:(ord(pairs[i][0]),-len(pairs[i][1])))
    assert len(pairs)<65536
    first=array('H')
    i=0
    for c in range(65537):
        while i<len(pairs) and ord(pairs[by_char[i]][0])<c:i+=1
        first.append(i)
    segment('spellFirst',payload(first))
    segment('spellIndex',payload(array('H',by_char)))
    size=meta['size']
    heads=array('I',[0])*size
    spellings=[s.encode('ascii') for c,s in pairs]
    i=1
    while i<len(records):
        h=0
        for j in range(i+1,i+1+(records[i]&15)):
            for c in spellings[records[j]]:h=(h*31+c)&0xffffffff
        k=(h^(h>>16))&(size-1)
        while heads[k]:k=(k+1)&(size-1)
        heads[k]=i
        while True:
            bits=records[i];i+=(bits&15)+1
            if bits&32768:break
    assert i==len(records)
    segment('heads',payload(heads))
    strings('syllables',{s:'1' for _,s in pairs if len(s)>1 or s in 'aeo'})
    strings('shortcuts',{k:' '.join(v) for k,v in meta['shortcuts'].items()})
    extra={}
    for entry in load(ASSETS/'slang.json'):
        word,syllables,level=entry[:3]
        extra.setdefault(syllables.replace(' ',''),{})[word]=level
    for row in read(HERE/'engine'/'chat.tsv').splitlines():
        if not row or row.startswith('#'):continue
        key,word,level=row.split()
        assert key.isalpha() and key.isascii() and key.islower()
        assert level in ('1','2','3','4') and (level!='4' or len(word)>=3)
        extra.setdefault(key,{})[word]=int(level)
    strings('informal',{k:' '.join(str(n)+w for w,n in v.items()) for k,v in extra.items()})
    # The lower-cost fallback and English priority are separate from the neural lexicon.
    basic,english=json.loads(gzip.decompress((ASSETS/'basic.gz').read_bytes()))
    strings('basic',{k:' '.join(str(rank)+':'+w for w,rank in v) for k,v in basic.items()})
    strings('english',{k:str(i+1) for i,k in enumerate(english)})
    hints={}
    for terms in read(SOURCE/'context.js').split(chr(96))[1].strip().split():
        words,cue=terms.split('=')
        for w in words.split(','):hints[w]=cue
    hints.update({'plate':'一盘','bowl':'一碗','bowls':'两碗','bottles':'几瓶','gel':'发胶',
                  'styling':'造型','hairspray':'发胶','ferment':'发酵','dumplings':'水饺','snack':'零食',
                  'drinking':'喝','drinks':'饮料','cook':'做','cooked':'煮了','midnight':'半夜'})
    strings('gloss',hints)
    labels={}
    for line in read(HERE/'engine/english-topics.txt').splitlines():
        if not line or line.startswith('#'):continue
        cue,*words=line.split()
        for word in words:labels[word]=cue
    strings('topics',labels)
    semantic=(HERE/'assets/semantics.bin').read_bytes()
    magic,count,width=struct.unpack_from('<4sII',semantic,0)
    assert magic==b'DBG1' and width==128 and len(semantic)==12+count*(width+9)
    constant('conceptCount',count)
    constant('dimensions',width)
    segment('conceptKeys',semantic[12:12+8*count])
    segment('conceptTags',semantic[12+8*count:12+9*count])
    segment('vectors',semantic[12+9*count:])
    sense_table(semantic,count,width,header,segment)
    apost=load(ASSETS/'english.json')
    strings('tags',{w:k for k,words in apost['roles'].items() for w in words.split()})
    strings('odds',{k:str(x) for k,x in apost['weights'].items()})
    js=read(SOURCE/'english.js').split(chr(96))
    strings('contractions',{w.lower().replace("'",''):w for w in js[1].split()})
    verbs={w:'1' for w in apost['flexible'].split()}
    verbs.update({w:'2' for w in (apost['verbs']+' '+js[3]).split()})
    strings('verbs',verbs)
    strings('proof',json.loads(gzip.decompress((HERE/'assets/proof.json.gz').read_bytes())))
    tokenIds=array('H',[1])*65536
    for i,w in enumerate(load(BASE/'model/vocab.json')['tokens']):
        if len(w)==1 and ord(w)<65536:tokenIds[ord(w)]=i
    segment('tokens',payload(tokenIds))
    # Embed the trained parameters in the SIMD layout used by our C++ runner.
    # Fixed offsets are only valid for this exact upstream graph.
    model=(BASE/'model/lm_step.ort').read_bytes()
    assert hashlib.sha256(model).hexdigest()=='e036febfb8f7bdf941f1637be127ff539ea95b937a4c2a27f4c6ab897138fc6c'
    order=iter(map(int,re.findall(r'\d+',read(SOURCE/'offsets.h').split('{')[1])))
    def take(size):
        off=next(order)
        assert off+size<=len(model)
        return model[off:off+size]
    for label,rows in [('characters',12288),('positions',256)]:
        segment(label,take(rows*256));segment(label+'Scale',take(4));constant(label+'Zero',take(1)[0])
    for label in ('shift','lastWeight','lastBias'):segment(label,take(1024))
    layer=bytearray()
    for l in range(6):
        start=len(layer)
        for _ in range(4):layer.extend(take(1024))
        for n,m in [(256,768),(256,256),(256,1024),(1024,256)]:
            weight=take(n*m)
            scale=take(4)
            zp=take(1)[0]
            bias=take(m*4)
            layer.extend(scale+b'\0'*60+bias)
            w=array('h',(v-zp for v in weight))
            trans=array('h')
            for j in range(0,m,4):
                for i in range(0,n*m,8*m):
                    for r in range(j,j+4):trans.extend(w[i+r:i+r+8*m:m])
            assert len(trans)==n*m
            layer.extend(payload(trans))
        if not l:stride=len(layer);constant('stride',stride)
        assert len(layer)==(l+1)*stride
    assert next(order,None) is None
    segment('layers',layer)
    # Preserve the original attribution field inside the repacked model
    # as well as in the adjacent, unmodified model.json and user notices.
    metadata=(BASE/'model/model.json').read_bytes()
    assert json.loads(metadata)['attribution'].encode('utf-8') in model
    segment('metadata',metadata+b'\0')
    segment('notice',(BASE/'model/NOTICE').read_bytes()+b'\0')
    digest=hashlib.sha256(data.getbuffer()).digest()
    constant('size',data.tell())
    header+=['constexpr unsigned char digest[32]={'+','.join(map(str,digest))+'};','}}']
    (out/'Seam.dat').write_bytes(data.getbuffer())
    (out/'pack.h').write_text('\n'.join(header)+'\n',encoding='ascii')
    print(meta['words'],'word records,',len(extra),'informal spellings,',len(english),'English terms,',data.tell(),'bytes',flush=True)
if __name__=='__main__':build(Path(sys.argv[1]) if len(sys.argv)>1 else HERE/'dist')
