"""Collect the checked installer and a clean, rebuildable source archive."""
import argparse
import hashlib
from pathlib import Path
import shutil
import sys
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parent
BASE = ROOT / 'duet3'
sys.path.insert(0, str(HERE))
import build


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inputs():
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--dist',type=Path,default=HERE/'dist')
    parser.add_argument('--output',type=Path,default=HERE/'packages')
    parser.add_argument('--captures',type=Path,help='Optional directory of native test window captures')
    args=parser.parse_args()
    dist,out=args.dist.resolve(),args.output.resolve()
    out.mkdir(exist_ok=True,parents=True)
    setup='Duet-IME-Setup.exe'
    build.check_pe(dist/setup,'x86',False)
    for arch,filename in [('x86','Duet32.dll'),('x64','Duet.dll'),('arm64','Duet.dll')]:
        build.check_pe(dist/arch/filename,arch,True)
    exe=out/setup
    shutil.copyfile(dist/setup,exe)
    sources=out/'Duet-IME-source.zip'
    windows=out/'Duet-IME-Windows.zip'
    with ZipFile(sources,'w',ZIP_DEFLATED,compresslevel=6) as archive:
        for source in inputs():
            archive.write(source,source.relative_to(ROOT).as_posix())
        archive.write(dist/'Notices.txt','Notices.txt')
        archive.writestr('README.txt','Start with ime/README.md for the Windows keyboard build and test instructions.\r\n')
    with ZipFile(windows,'w',ZIP_DEFLATED) as archive:
        archive.write(exe,setup,compress_type=ZIP_STORED)
        archive.write(dist/'Read me.txt','Read me.txt')
        archive.write(dist/'Notices.txt','Notices.txt')
        archive.write(HERE/'EVALUATION.md','Test results.md')
        archive.writestr('SHA256.txt',sha(exe)+'  '+setup+'\r\n')
        if args.captures:
            for name,part in [('document.png','Typing.png'),('typing.mp4','Typing.mp4'),
                              ('candidate.png','F2 light.png'),('candidate-dark.png','F2 dark.png')]:
                archive.write(args.captures/name, 'Preview/'+part)
    for archive in (sources,windows):
        with ZipFile(archive) as zipped:
            if zipped.testzip() is not None:
                raise RuntimeError('Corrupt archive '+str(archive))
            if archive==windows and zipped.read(setup)!=exe.read_bytes():
                raise RuntimeError('Installer mismatch')
    lines=[sha(file)+'  '+file.name for file in (exe,windows,sources)]
    (out/'Duet-IME-SHA256.txt').write_bytes(('\r\n'.join(lines)+'\r\n').encode('ascii'))
    print('\n'.join(lines))


if __name__=='__main__':
    main()
