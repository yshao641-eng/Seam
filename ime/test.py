"""Build and run Seam's portable tests with a native C++17 compiler."""
from concurrent.futures import ThreadPoolExecutor
import argparse
import os
from pathlib import Path
import subprocess

import build

HERE = Path(__file__).resolve().parent
ORIGINAL = HERE.parent / 'resources' / 'tests'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--out', type=Path, default=HERE / 'dist')
    parser.add_argument('--jobs', type=int, default=2)
    parser.add_argument('--sanitize', action='store_true', help='ASan and UBSan, if supported by the compiler')
    args = parser.parse_args()
    out = args.out.resolve()
    build.stage_data(out)
    folder = out / ('checked' if args.sanitize else 'native')
    folder.mkdir(parents=True, exist_ok=True)
    cxx = os.environ.get('CXX', 'c++')
    flags = ['-std=c++17', '-ffp-contract=off', '-Wall', '-Wextra', '-I'+str(out),
             '-I'+str(HERE/'engine')]
    if args.sanitize:
        flags += ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer',
                  '-fno-sanitize-recover=all']
    else:
        flags += ['-O3']
    fixtures = {
        'network': [],
        'safety': [],
        'reviewtest': [],
        'type': [ORIGINAL/'v2.txt', ORIGINAL/'ai.txt', ORIGINAL/'apostrophes.txt', HERE/'tests/chat.txt'],
        'context': [HERE/'tests/context.txt'],
        'writing': [HERE/'tests/writing.txt',HERE/'tests/mixed.txt'],
    }
    sources = sorted((HERE/'engine').glob('*.cpp'))
    headers = [out/'pack.h', *sorted((HERE/'engine').glob('*.hpp')), HERE/'tests/util.hpp']
    key = subprocess.check_output([cxx, '--version'], text=True)+str(flags)

    def compile_unit(source):
        obj = folder / (source.stem + '.o')
        build.cached(obj, [source, *headers], key, lambda: build.run([cxx, *flags, '-c', source, '-o', obj], out))
        return obj

    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        objects = list(pool.map(compile_unit, sources))
        tests = list(pool.map(compile_unit, [HERE/'tests'/(name+'.cpp') for name in fixtures]))
    failed = []
    for (name, files), obj in zip(fixtures.items(), tests):
        target = folder / ('test-'+name+('.exe' if os.name == 'nt' else ''))
        build.cached(target, [*objects, obj], key, lambda: build.run([cxx, *flags, *objects, obj, '-o', target], out))
        status = subprocess.run([target, out/'Seam.dat', *files], cwd=HERE).returncode
        if status:
            failed.append(f'{name} ({status})')
    if failed:
        raise SystemExit('Failed tests '+', '.join(failed))
    print('All portable tests passed.')


if __name__ == '__main__':
    main()
