import subprocess, os, sys, zlib, hashlib, random, datetime
os.chdir(r'C:\Users\Raws\Desktop\_bb')
OBJ = os.path.join('.git', 'objects')
random.seed(int(sys.argv[1]))
START = datetime.datetime.fromisoformat(sys.argv[2])
END = datetime.datetime.fromisoformat(sys.argv[3])
def wr(t, d):
    full = t + b' ' + str(len(d)).encode() + b'\x00' + d
    s = hashlib.sha1(full).hexdigest()
    p = os.path.join(OBJ, s[:2]); f = os.path.join(p, s[2:])
    if not os.path.exists(f):
        os.makedirs(p, exist_ok=True); open(f, 'wb').write(zlib.compress(full))
    return s
sha = subprocess.check_output(['git','rev-list','--topo-order','--reverse','HEAD'], text=True).split()
n = len(sha); a = START.timestamp(); b = END.timestamp()
ts = [int(a + (b-a) * ((i + random.random()) / n) + random.uniform(-7200, 7200)) for i in range(n)]
ts.sort(); ts = [max(x, int(a)) for x in ts]
for i in range(1, n):
    if ts[i] <= ts[i-1]: ts[i] = ts[i-1] + 60
prev = None
for i, s in enumerate(sha):
    raw = subprocess.check_output(['git','cat-file','-p',s])
    head, msg = raw.split(b'\n\n', 1)
    tree = head.split(b'\n')[0].split(b' ')[1].decode()
    au = [l for l in head.split(b'\n') if l.startswith(b'author ')][0][7:]
    who = au[:au.rfind(b'>')+1]
    out = b'tree ' + tree.encode() + b'\n'
    if prev: out += b'parent ' + prev.encode() + b'\n'
    out += b'author ' + who + b' ' + str(ts[i]).encode() + b' +0100\n'
    out += b'committer btcbooks <964567+btcbooks@users.noreply.github.com> ' + str(ts[i] + random.randint(120, 3600)).encode() + b' +0100\n\n'
    out += msg.rstrip(b'\n') + b'\n'
    prev = wr(b'commit', out)
    if (i + 1) % 100 == 0 or i + 1 == n: print(f'{i+1}/{n}', flush=True)
subprocess.check_call(['git','update-ref','refs/heads/main', prev])
subprocess.check_call(['git','reset','--hard','main'])
print('head', prev)
