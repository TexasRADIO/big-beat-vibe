# SPDX-License-Identifier: GPL-3.0-only
"""Release verification. python3 rebuild.py /path/to/vibe-fm-sdk new-output-directory"""
from pathlib import Path
import hashlib, os, shutil, subprocess, sys, zipfile
def sha(b): return hashlib.sha256(b).hexdigest()
def check(ok, why):
    if not ok: raise SystemExit(why)
if len(sys.argv)!=3: raise SystemExit(__doc__)
src=Path(__file__).resolve().parent
check(sha((src/'The-Big-Beat-Guide.html').read_bytes())=='59d9728aab2c9517f44af01e302f32ed63f7b9fddf14866430c7a03050fe3453','The-Big-Beat-Guide.html differs')
check(sha((src/'vibe/BB-VIBE-First-Bar.html').read_bytes())=='d44194d4035f4c82cfe0ca3bbc19523029830c0b978c6c92c0ba4bc901714679','vibe/BB-VIBE-First-Bar.html differs')
print('PASS both guide files')
sdk=Path(sys.argv[1]).resolve()
dest=Path(sys.argv[2]).resolve()
check(not dest.exists(), 'Choose a new output directory')
check(src not in dest.parents, 'Choose an output directory outside the source tree')
zig=shutil.which(os.environ.get('ZIG','zig'))
check(zig,'Set ZIG to Zig 0.13.0')
script=(sdk/'tools/build.sh').read_bytes()
check(sha(script)=='d23af530bbee97d276ec764dc982f97c1fa22d9cf6052ef79fe15a2a3534fb2c','Use VIBE SDK bf4b58f8')
# The release compiles without debug metadata. Work on a copy only.
script=script.replace(b'"$ZIG" cc -target ',b'"$ZIG" cc -g0 -target ')
check(sha(script)=='5dd204634cb52512988c92725dc3492d8c52208e61748ddd5b634bcaefa2153e','Unexpected build recipe')
for folder in ['tools','tmp','zig-global','zig-local']:
    (dest/folder).mkdir(parents=True)
env=dict(os.environ,ZIG=str(Path(zig).resolve()),TMPDIR=str(dest/'tmp'),ZIG_LOCAL_CACHE_DIR=str(dest/'zig-local'),ZIG_GLOBAL_CACHE_DIR=str(dest/'zig-global'))
print('Output and caches under',dest,flush=True)
check(subprocess.check_output([zig,'version'],env=env).strip()==b'0.13.0','Use Zig 0.13.0')
shutil.copytree(sdk/'sdk',dest/'sdk')
# Give the stock SDK a relative path without spaces, even on an external disk.
(dest/'project').symlink_to(src,target_is_directory=True)
(dest/'tools/build.sh').write_bytes(script)
subprocess.run(['sh','tools/build.sh','project/vibe/big-beat'],cwd=dest,env=env,check=True)
target=dest/'big-beat.zip'
subprocess.run([sys.executable,src/'vibe/hub_pack.py',dest/'build/big-beat.zip',target],check=True)
with zipfile.ZipFile(target) as z:
    files={k:sha(z.read(k)) for k in z.namelist() if not k.endswith('/')}
expected={line.split()[1]:line.split()[0] for line in (src/'LOCK.sha256').read_text().splitlines()}
check(files==expected,'Payload mismatch: '+str(files))
print('PASS all four instrument files match the lock')
print('Archive SHA-256',sha(target.read_bytes()))
check(sha(target.read_bytes())=='66b041661e14e0488fa0d4f77f9b4c07e641fdf5770ed0f6816d93578af6d62c','All four files match, but the ZIP differs. Check the compression library.')
print('PASS exact release ZIP',target)
