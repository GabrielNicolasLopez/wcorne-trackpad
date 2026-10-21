"""Apply the maintained driver patch before west build (local or CI).
No manual edits to downloaded sources. Refuses mismatched revisions/hunks;
repeated runs are safe and never reset or discard dependency changes.
"""
import argparse
from pathlib import Path
import subprocess

REVISION = '16126b7b22363962a9114000a88b6bf6015ade4e'

def apply(workspace):
    module = Path(workspace) / 'cirque-input-module'
    patch = Path(__file__).resolve().parents[1] / 'patches/cirque-secondary-tap.patch'
    def git(*args):
        return subprocess.run(['git', '-C', str(module), *args], capture_output=True, text=True)
    revision = git('rev-parse', 'HEAD')
    if revision.returncode or revision.stdout.strip() != REVISION:
        raise RuntimeError('Cirque revision mismatch: run west update with the pinned manifest')
    if git('apply', '--reverse', '--check', str(patch)).returncode == 0:
        print('Secondary tap patch already applied')
        return
    check = git('apply', '--check', str(patch))
    if check.returncode:
        raise RuntimeError(check.stderr)
    result = git('apply', str(patch))
    if result.returncode:
        raise RuntimeError(result.stderr)
    print('Applied secondary tap patch')

if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('workspace', help='West workspace containing cirque-input-module')
    apply(parser.parse_args().workspace)
