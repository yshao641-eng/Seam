"""Cross-build the Windows TSF keyboard. See README.md for the toolchain."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys

import pack

HERE = Path(__file__).resolve().parent
BASE = HERE.parent / 'resources'
TARGETS = {'x64': 'x86_64', 'x86': 'x86', 'arm64': 'aarch64'}
MACHINES = {'x64': 0x8664, 'x86': 0x14c, 'arm64': 0xaa64}
LIBS = ['-lole32','-loleaut32','-luuid','-ladvapi32','-luser32','-lgdi32','-lbcrypt']
FLAGS = ['-std=c++17','-ffp-contract=off','-O2','-fno-rtti','-fno-exceptions',
         '-DNDEBUG','-DUNICODE','-D_UNICODE']
TEST_PROGRAMS = ['service','registration','live']
SOURCES = sorted((HERE/'engine').glob('*.cpp')) + sorted((HERE/'win').glob('*.cpp'))
HEADERS = sorted((HERE/'engine').glob('*.hpp')) + sorted((HERE/'win').glob('*.hpp'))
DATA_FILES = [HERE/'pack.py', HERE/'engine/chat.tsv',HERE/'engine/english-topics.txt',HERE/'engine/senses.txt',
              HERE/'assets/semantics.bin', HERE/'assets/proof.json.gz', BASE/'src/context.js', BASE/'src/offsets.h',
              BASE/'src/english.js'] + sorted((BASE/'model').glob('*')) + sorted((BASE/'assets').glob('*'))
ZIG = ([os.environ['ZIG']] if os.environ.get('ZIG') else ['zig'] if shutil.which('zig')
       else [sys.executable, '-m', 'ziglang'])

def run(args, out):
    subprocess.run([str(a) for a in args], cwd=out, check=True)

def digest(paths, extra=''):
    h = hashlib.sha256(extra.encode())
    for p in paths:
        if p.is_file():
            h.update(p.name.encode())
            h.update(hashlib.sha256(p.read_bytes()).digest())
    return h.hexdigest()

def cached(dest, paths, extra, action):
    stamp = dest.with_name(dest.name + '.build')
    key = digest(paths,extra)
    if dest.is_file() and stamp.is_file() and stamp.read_text() == key + digest([dest]):
        return
    print('Building', dest.parent.name+'/'+dest.name, flush=True)
    action()
    stamp.write_text(key + digest([dest]), encoding='ascii')

def stage_data(out):
    out.mkdir(parents=True,exist_ok=True)
    # A missing or edited header invalidates the pack as well as the DLLs.
    stamp = out/'data.build'
    dat,header = out/'Seam.dat',out/'pack.h'
    key = digest(DATA_FILES)
    if not (dat.exists() and header.exists() and stamp.is_file()
            and stamp.read_text()==key+digest([dat,header])):
        pack.build(out)
        stamp.write_text(key+digest([dat,header]),encoding='ascii')

def notices():
    def read(p):
        return p.read_text(encoding='utf-8-sig').strip()
    model = BASE/'model'
    assets = BASE/'assets'
    s = read(BASE/'NOTICE.txt')
    # Keep upstream credits. Describe the layout and runtime in this build.
    intro = """Seam Input Method 4.1 beta 4
Offline English and Pinyin keyboard for Windows

The embedded Transformer is msime/pinyin-ime-keystroke-reranker-8M, revision
ea91fcbc94ab8d801faab250ee02d78ed0de5b77, licensed under Apache-2.0.
https://huggingface.co/msime/pinyin-ime-keystroke-reranker-8M

Seam repacks the parameters into a native SIMD layout and indexes the vocabulary.
Activation quantization is implemented in C++. Predictions can differ slightly
from ONNX Runtime. The attribution in model.json and the upstream model notice
are also embedded in Seam.dat. The source package contains the original model.

Seam's dictionary data uses new binary lookup tables. Its additional chat
spellings and ranking adjustments are included in the source package. The
adapted conversational, English and basic dictionary data retain CC BY-SA 4.0.
The additional English word frequencies, word pairs, part-of-speech tags,
verb forms and punctuation statistics are derived from the training split
of Universal Dependencies English Web Treebank r2.16, CC BY-SA 4.0.
https://github.com/UniversalDependencies/UD_English-EWT/tree/r2.16

The semantic index is derived from BAAI/bge-small-zh-v1.5 (MIT) using
the quantized ONNX conversion by Xenova. Vectors for common Chinese terms
were centered, projected to 128 dimensions and quantized for offline use.
The word list and part-of-speech tags also use jieba 0.42.1 (MIT) and the
adapted Pinyin lexicon credited below. The BGE model is used at build time.
https://huggingface.co/BAAI/bge-small-zh-v1.5
https://huggingface.co/Xenova/bge-small-zh-v1.5
https://github.com/fxsjy/jieba

The candidate window uses Phosphor Icons 2.1.1 (MIT) converted from SVG
to raster masks, and colors adapted from the Nature theme by tweakcn
(Apache-2.0) with a darker hover surface and native contrast support.
https://phosphoricons.com/
https://tweakcn.com/r/themes/nature.json
https://github.com/jnsahaj/tweakcn

"""
    s = intro + s[s.index('The Pinyin lexicon'):].replace('for this editor', 'for Seam')
    for path in [model/'NOTICE',model/'model.json',model/'LICENSE',
                 assets/'wanxiang-license.txt',assets/'basic-credits.txt',
                 assets/'jieba-license.txt',assets/'crow-notice.txt',assets/'crow-license.md',
                 assets/'ewt-notice.txt',assets/'ewt-license.txt',*sorted((HERE/'licenses').glob('*.txt'))]:
        s += '\n\n----- '+ path.parent.name+'/'+path.name+' -----\n\n' + read(path)
    return s+'\n'

def windows_text(dest, text):
    dest.write_bytes((text.replace('\r\n','\n').replace('\n','\r\n')).encode('utf-8-sig'))

def stage_docs(out):
    for p in (HERE/'assets/seam.ico', HERE/'assets/setup-panel.bmp', HERE/'win/Seam.rc'):
        shutil.copyfile(p, out/p.name)
    shutil.copyfile(BASE/'model/model.json',out/'model.json')
    windows_text(out/'Notices.txt',notices())
    windows_text(out/'Read me.txt',(HERE/'packaging/Read me.txt').read_text(encoding='utf-8'))
    windows_text(out/'Seam.nsi',(HERE/'packaging/Seam.nsi').read_text(encoding='utf-8'))

def check_pe(file,arch,dll):
    data=file.read_bytes()
    pe=struct.unpack_from('<I',data,0x3c)[0]
    machine=struct.unpack_from('<H',data,pe+4)[0]
    flags=struct.unpack_from('<H',data,pe+22)[0]
    if data[:2]!=b'MZ' or data[pe:pe+4]!=b'PE\0\0' or machine!=MACHINES[arch] or bool(flags&0x2000)!=dll:
        raise RuntimeError('Wrong target or file type for '+str(file))
    if dll:
        for symbol in (b'DllGetClassObject',b'DllCanUnloadNow',b'DllRegisterServer',b'DllUnregisterServer'):
            if symbol+b'\0' not in data:
                raise RuntimeError('Missing COM export '+symbol.decode())

def build_arch(out, arch, version, jobs, tests):
    folder=out/arch
    folder.mkdir(exist_ok=True)
    target=TARGETS[arch]+'-windows-gnu'
    name='Seam32' if arch=='x86' else 'Seam'
    dll=folder/(name+'.dll')
    resource=folder/'Seam.res'
    resources=[out/'Seam.rc',out/'seam.ico']
    defs=HERE/'win'/(name+'.def')
    rc=['/d','SEAM_X86'] if arch=='x86' else []
    cached(resource,resources,version+arch,lambda:run(ZIG+['rc',*rc,'/fo',resource,'Seam.rc'],out))
    flags=['-target',target,*FLAGS,'-I'+str(out),'-I'+str(HERE/'win'),'-I'+str(HERE/'engine')]
    baseline=[*HEADERS,out/'pack.h',HERE/'build.py']
    def compile_file(source):
        obj=folder/(source.stem+'.o')
        cmd=ZIG+['c++',*flags,'-g0','-c',source,'-o',obj]
        cached(obj,[source,*baseline],version+str(flags),lambda:run(cmd,out))
        return obj
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        objects=list(pool.map(compile_file,SOURCES))
    link=ZIG+['c++','-target',target,'-shared','-O2','-s','-o',dll,defs,*objects,resource,*LIBS]
    cached(dll,[*objects,resource,defs,HERE/'build.py'],version,lambda:run(link,out))
    check_pe(dll,arch,True)
    if tests:
        cached(folder/'Seam.dat',[out/'Seam.dat'],'test data',
               lambda:shutil.copyfile(out/'Seam.dat',folder/'Seam.dat'))
        for name in TEST_PROGRAMS:
            source=HERE/'tests'/(name+'.cpp')
            program=folder/(name+'.exe')
            cmd=ZIG+['c++',*flags,'-s','-municode',source,*LIBS,'-lmsctf','-o',program]
            cached(program,[source,*baseline,*sorted((HERE/'tests').glob('*.hpp'))],version,lambda:run(cmd,out))
            check_pe(program,arch,False)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out',type=Path,default=HERE/'dist')
    parser.add_argument('--jobs',type=int,default=2)
    parser.add_argument('--arch',choices=[*TARGETS,'all'],default='all')
    parser.add_argument('--tests',action='store_true',help='Build Windows integration probes, never installed')
    parser.add_argument('--no-setup',action='store_true')
    parser.add_argument('--data-only',action='store_true')
    args=parser.parse_args()
    out=args.out.resolve()
    stage_data(out)
    if args.data_only:return
    if not args.no_setup and args.arch!='all':
        parser.error('Use --no-setup for a single architecture')
    stage_docs(out)
    version=subprocess.check_output(ZIG+['version'],text=True).strip()
    print('Zig',version,flush=True)
    for arch in TARGETS if args.arch=='all' else [args.arch]:
        build_arch(out,arch,version,args.jobs,args.tests)
    if not args.no_setup:
        print('Packaging the universal installer',flush=True)
        nsis=os.environ.get('MAKENSIS','makensis')
        run([nsis,('/V3' if os.name=='nt' else '-V3'),'Seam.nsi'],out)
        setup=out/'Seam-Setup.exe'
        check_pe(setup,'x86',False)
        print(hashlib.sha256(setup.read_bytes()).hexdigest(),setup)

if __name__=='__main__':
    main()
