"""Optional regeneration of the portable BGE word index. No network access.

See README.md for the original model, revision, license and regeneration steps.
The regular Windows build uses the precomputed assets/semantics.bin.
"""
from pathlib import Path
from array import array
import argparse
import gzip
import hashlib
import json
import math
import re
import sys
import struct
import time

import numpy as np
import onnxruntime as ort

HERE=Path(__file__).resolve().parents[1]
DIMS=128
LIMIT=98000
TAGS={'n':1,'v':2,'a':4}
def han(word):
    return 2<=len(word)<=4 and all('\u3400'<=c<='\u9fff' for c in word)

def code(word):
    k=0
    for c in word:k=(k<<16)+ord(c)
    return k

def vocabulary(jieba):
    # Include common spoken words as well as the nouns and verbs that
    # distinguish two competing segmentations of the same Pinyin run.
    tags={}
    priority={}
    for line in jieba.read_text(encoding='utf-8').splitlines():
        w,n,pos=line.rsplit(' ',2)
        if not han(w):continue
        tag=TAGS.get(pos[:1],0)
        if pos.startswith('vn'):tag|=1
        tags[w]=tag
        priority[w]=math.log(int(n)+1)+(.5 if tag else 0)+(.4 if len(w)==2 else 0)
    raw=gzip.decompress((HERE.parent/'resources/assets/lexicon.gz').read_bytes())
    size=struct.unpack_from('<I',raw)[0]
    pairs=[a for a,b in json.loads(raw[4:4+size])['pairs']]
    r=array('H');r.frombytes(raw[4+size:])
    if sys.byteorder=='big':r.byteswap()
    i=1
    while i<len(r):
        header=r[i];n=header&15;num=(header>>4)&2047;i+=1
        if 2<=n<=4:
            w=''.join(pairs[j] for j in r[i:i+n])
            if han(w):
                f=9.9 if num>=2000 else ((num&1023)-1)*.02166084939249829
                if num<2000 and num&1024:tags[w]=tags.get(w,0)|1
                priority[w]=max(priority.get(w,0),f-2.25+(.35 if w in tags else 0))
        i+=n
    for row in (HERE/'engine/topics.txt').read_text(encoding='utf-8').splitlines():
        if row.startswith('#'):continue
        for w in row.split():
            if han(w):priority[w]=100
    for name in ('senses.txt','english-topics.txt'):
        for row in (HERE/'engine'/name).read_text(encoding='utf-8').splitlines():
            if row.startswith('#'):continue
            for w in row.split():
                if han(w):priority[w]=100
    for row in (HERE/'engine/chat.tsv').read_text(encoding='utf-8').splitlines():
        if row and not row.startswith('#'):
            w=row.split()[1]
            if han(w):priority[w]=100
    words=sorted(priority,key=lambda w:(-priority[w],w))[:LIMIT]
    words.sort(key=code)
    return words,[tags.get(w,0) for w in words]

def model(path):
    expected={'encoder.onnx':'15b717c382bcb518ba457b93ea6850ede7f4f1cd8937454aa06972366cd19bcc',
              'vocab.txt':'45bbac6b341c319adc98a532532882e91a9cefc0329aa57bac9ae761c27b291c'}
    for name,sha in expected.items():
        if hashlib.sha256((path/name).read_bytes()).hexdigest()!=sha:raise ValueError('Unexpected weights or vocabulary')
    o=ort.SessionOptions();o.intra_op_num_threads=3;o.inter_op_num_threads=1
    m=ort.InferenceSession(str(path/'encoder.onnx'),o,providers=['CPUExecutionProvider'])
    # The vocabulary includes a Unicode separator as a token. Splitting
    # it with str.splitlines() would shift all following Chinese character IDs.
    with (path/'vocab.txt').open(encoding='utf-8') as f:
        vocab={w.rstrip('\r\n'):i for i,w in enumerate(f)}
    assert len(vocab)==21128 and vocab['鱼']==7824 and vocab['俚']==923
    return m,vocab

def embed(words,m,vocab):
    vectors=[]
    started=time.monotonic()
    for i in range(0,len(words),128):
        batch=words[i:i+128]
        tokens=[[vocab['[CLS]']]+[vocab.get(c,100) for c in w]+[vocab['[SEP]']] for w in batch]
        width=max(map(len,tokens));a=np.zeros([len(tokens),width],dtype=np.int64)
        for n,row in enumerate(tokens):a[n,:len(row)]=row
        cls=m.run(None,{'input_ids':a,'attention_mask':(a!=0).astype('int64'),'token_type_ids':np.zeros_like(a)})[0][:,0].copy()
        vectors.append(cls/np.linalg.norm(cls,axis=1,keepdims=True).clip(1e-8))
        if i%(128*100)==0:print(i,len(words),'words encoded in',round(time.monotonic()-started,2),'seconds',flush=True)
    return np.concatenate(vectors)

def compress(x):
    # Center and rotate onto the largest principal axes. Scale each row to
    # unit length and store a portable int8 dot product representation.
    x=x-x.mean(axis=0)
    e,v=np.linalg.eigh(x.T@x)
    v=v[:,-DIMS:]
    v*=np.sign(v[np.abs(v).argmax(axis=0),np.arange(DIMS)])
    y=(x@v)/(e[-DIMS:]**.19)
    y/=np.linalg.norm(y,axis=1,keepdims=True).clip(1e-8)
    return np.rint(y*320).clip(-127,127).astype('i1')

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('encoder',type=Path)
    parser.add_argument('jieba',type=Path)
    parser.add_argument('--cache',type=Path)
    parser.add_argument('--output',type=Path,default=HERE/'assets/semantics.bin')
    args=parser.parse_args()
    words,tags=vocabulary(args.jieba)
    cached=None
    if args.cache and args.cache.exists():
        prior=np.load(args.cache)
        if np.array_equal(prior['words'],words):cached=prior['vectors']
    if cached is None:
        m,vocab=model(args.encoder)
        cached=embed(words,m,vocab)
        if args.cache:np.savez(args.cache,words=words,vectors=cached)
    q=compress(cached)
    with args.output.open('wb') as f:
        f.write(struct.pack('<4sII',b'DBG1',len(words),DIMS))
        f.write(np.asarray([code(w) for w in words],dtype='<u8').tobytes())
        f.write(bytes(tags))
        f.write(q.tobytes())
    print(args.output,args.output.stat().st_size,'bytes',flush=True)
if __name__=='__main__':main()
