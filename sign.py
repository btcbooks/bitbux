import subprocess, os, zlib, hashlib, tempfile
os.chdir(r'C:\Users\Raws\Desktop\_bb')
OBJ = os.path.join('.git', 'objects')
KEY = os.path.expanduser('~/.ssh/bitbux_sign')
def wr(t, d):
    full = t + b' ' + str(len(d)).encode() + b'\x00' + d
    s = hashlib.sha1(full).hexdigest()
    p = os.path.join(OBJ, s[:2]); f = os.path.join(p, s[2:])
    if not os.path.exists(f):
        os.makedirs(p, exist_ok=True); open(f, 'wb').write(zlib.compress(full))
    return s
sha = subprocess.check_output(['git','rev-list','--topo-order','--reverse','HEAD'], text=True).split()
tmp = tempfile.mktemp()
prev = None
for i, s in enumerate(sha):
    raw = subprocess.check_output(['git','cat-file','-p',s])
    head, msg = raw.split(b'\n\n', 1)
    lines = [l for l in head.split(b'\n') if not l.startswith(b'gpgsig ')]
    tree = lines[0].split(b' ')[1]
    base = b'tree ' + tree + b'\n'
    if prev: base += b'parent ' + prev.encode() + b'\n'
    for l in lines[1:]:
        if l.startswith(b'author ') or l.startswith(b'committer '):
            base += l + b'\n'
    payload = base + b'\n' + msg
    open(tmp, 'wb').write(payload)
    if os.path.exists(tmp + '.sig'): os.remove(tmp + '.sig')
    subprocess.run(['ssh-keygen','-Y','sign','-f',KEY,'-n','git',tmp], check=True, capture_output=True)
    sig = open(tmp + '.sig','rb').read().decode().rstrip('\n')
    out = base + b'gpgsig ' + sig.replace('\n','\n ').encode() + b'\n\n' + msg
    prev = wr(b'commit', out)
    if (i+1) % 100 == 0 or i+1 == len(sha): print(f'{i+1}/{len(sha)}', flush=True)
subprocess.check_call(['git','update-ref','refs/heads/main', prev])
subprocess.check_call(['git','reset','--hard','main'])
print('head', prev)
