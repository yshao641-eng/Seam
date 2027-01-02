"""Collect the checked installer and a clean, rebuildable source archive."""
import argparse
import hashlib
from pathlib import Path
import shutil
import sys
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parent
BASE = ROOT / 'resources'
sys.path.insert(0, str(HERE))
import build


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inputs():
    for name in ('.gitignore','.gitattributes','README.md','RESOURCES.md','THIRD_PARTY_NOTICES.txt'):
        yield ROOT/name
    for directory in ('engine','win','tools','tests','packaging','assets','licenses'):
        for source in sorted((HERE / directory).rglob('*')):
            if source.is_file() and not source.is_symlink() and '__pycache__' not in source.parts:
                yield source
    for pattern in ('*.md','*.py'):
        yield from sorted(HERE.glob(pattern))
    for directory in ('assets','model'):
        for source in sorted((BASE/directory).iterdir()):
            if source.is_file() and source.suffix != '.wasm':
                yield source
    for name in ['NOTICE.txt','requirements-optional.txt','src/context.js','src/english.js',
                 'src/offsets.h','tests/v2.txt','tests/ai.txt','tests/apostrophes.txt',
                 'tests/sample.py','tests/noise.py']:
        yield BASE/name
    for tool in sorted((BASE/'tools').glob('*.py')):
        if tool.name!='compile.py':
            yield tool


def package_checks(dist, out):
    """Ship only the three public test programs for each target."""
    target=out/'Seam-Windows-Check.zip'
    guide=HERE/'packaging'/'Windows checks.txt'
    script=HERE/'packaging'/'Check Seam.cmd'
    with ZipFile(target,'w',ZIP_DEFLATED) as archive:
        archive.writestr(script.name,script.read_text(encoding='ascii').replace('\n','\r\n').encode('ascii'))
        archive.writestr('Read me.txt',guide.read_text(encoding='utf-8').replace('\n','\r\n').encode('utf-8-sig'))
        for arch in build.TARGETS:
            for test in build.TEST_PROGRAMS:
                program=dist/arch/(test+'.exe')
                build.check_pe(program,arch,False)
                archive.write(program,program.relative_to(dist).as_posix())
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dist',type=Path,default=HERE/'dist')
    parser.add_argument('--output',type=Path,default=HERE/'packages')
    parser.add_argument('--captures',type=Path,help='Optional directory of native test window captures')
    parser.add_argument('--checks',action='store_true',help='Also bundle the separate Windows checks built with --tests')
    args=parser.parse_args()
    dist,out=args.dist.resolve(),args.output.resolve()
    out.mkdir(exist_ok=True,parents=True)
    setup='Seam-Setup.exe'
    build.check_pe(dist/setup,'x86',False)
    for arch,filename in [('x86','Seam32.dll'),('x64','Seam.dll'),('arm64','Seam.dll')]:
        build.check_pe(dist/arch/filename,arch,True)
    exe=out/setup
    shutil.copyfile(dist/setup,exe)
    sources=out/'Seam-source.zip'
    windows=out/'Seam-Windows.zip'
    with ZipFile(sources,'w',ZIP_DEFLATED,compresslevel=6) as archive:
        for source in inputs():
            archive.write(source,source.relative_to(ROOT).as_posix())
    with ZipFile(windows,'w',ZIP_DEFLATED) as archive:
        archive.write(exe,setup,compress_type=ZIP_STORED)
        archive.write(dist/'Read me.txt','Read me.txt')
        archive.write(HERE/'EVALUATION.md','Test results.md')
        archive.writestr('SHA256.txt',sha(exe)+'  '+setup+'\r\n')
        if args.captures:
            for name,part in [('document.png','Typing.png'),('typing.mp4','Typing.mp4'),
                              ('query.png','Search.png'),('address.png','Web address.png'),
                              ('parts.png','Change a word.png'),('remember.png','Remember a phrase.png'),
                              ('review-in-document.png','Correct a name.png'),
                              ('light-HINT.png','Spelling hint.png'),
                              ('light-EDIT.png','Edit keys.png'),
                              ('light-CHARS.png','Review light.png'),('dark-CHARS.png','Review dark.png')]:
                archive.write(args.captures/name, 'Preview/'+part)
            for name,part in [('light-PARTS.png','Word choices.png'),
                              ('light-MIDDLE.png','Middle character.png'),('light-RANGE.png','Drag to select.png'),
                              ('light-SHADE.png','English and Chinese choices.png'),
                              ('light-MULTI.png','Change two words.png'),('zh-MULTI.png','跨词修改.png'),
                              ('light-UNCHANGED.png','Edit before changes.png'),
                              ('zh-MIDDLE.png','修改中间一个字.png'),('zh-RANGE.png','拖选改字.png'),
                              ('zh-UNCHANGED.png','修改前.png'),('zh-SHADE.png','中英文选项.png'),
                              ('zh-HINT.png','拼写提示.png'),('zh-LONG.png','长句提示.png'),
                              ('zh-PARTS.png','按词修改.png'),('zh-CHARS.png','按单字修改.png'),
                              ('zh-EDIT.png','修改拼写.png')]:
                if (args.captures/name).is_file():
                    archive.write(args.captures/name, 'Preview/'+part)
    packages=[windows,sources]
    if args.checks:
        packages.append(package_checks(dist,out))
    for archive in packages:
        with ZipFile(archive) as zipped:
            if zipped.testzip() is not None:
                raise RuntimeError('Corrupt archive '+str(archive))
            if archive==windows and zipped.read(setup)!=exe.read_bytes():
                raise RuntimeError('Installer mismatch')
    lines=[sha(file)+'  '+file.name for file in (exe,*packages)]
    (out/'Seam-SHA256.txt').write_bytes(('\r\n'.join(lines)+'\r\n').encode('ascii'))
    print('\n'.join(lines))


if __name__=='__main__':
    main()
