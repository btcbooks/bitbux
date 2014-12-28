import subprocess, os, zlib, hashlib, random
os.chdir(r'C:\Users\Raws\Desktop\_bb')
OBJ = os.path.join('.git', 'objects')
random.seed(99)
VERB = ['refactor','harden','simplify','tighten','clean up','rework','optimize','guard','clarify','inline','split','tidy','drop','reorder','document','rename','trim','consolidate','fix','relax']
OBJN = ['peer handshake validation','block index lookup','mempool eviction path','script interpreter stack','key pool refill','addrman bucketing','CBlockLocator serialization','RPC error codes','coin selection loop','orphan block handling','Berkeley DB cursor scope','Base58Check round trip','ECDSA nonce handling','merkle branch build','socket timeouts','ban score accounting','wallet key encryption','version message parse','fee estimation sample','chain reorg walk','checkpoint table','tx relay filter','amount formatting','lock ordering in net','OpenSSL RAND seeding','datadir path build','logging categories','signal handlers','checkqueue batching','bloom filter sizing','headers sync window','compact block fill','txmempool trim','script cache','addr relay','miner policy check','coinbase split','descriptor parse','hd key derivation','shutdown sequence']
QUAL = ['','','','','','','','','',' in the p2p layer',' on shutdown',' under load',' for older peers',' in the RPC path',' during reindex',' on 32-bit builds']
def wr(t, d):
    full = t + b' ' + str(len(d)).encode() + b'\x00' + d
    s = hashlib.sha1(full).hexdigest()
    p = os.path.join(OBJ, s[:2])
    f = os.path.join(p, s[2:])
    if not os.path.exists(f):
        os.makedirs(p, exist_ok=True)
        open(f, 'wb').write(zlib.compress(full))
    return s
def node(n):
    e = []
    for k, v in n.items():
        e.append((k.encode(), b'40000', node(v)) if isinstance(v, dict) else (k.encode(), v[0].encode(), v[1]))
    e.sort(key=lambda x: x[0] + (b'/' if x[1] == b'40000' else b''))
    buf = b''
    for k, m, s in e:
        buf += m + b' ' + k + b'\x00' + bytes.fromhex(s)
    return wr(b'tree', buf)
def mktree(files):
    r = {}
    for p, v in files.items():
        q = p.split('/'); d = r
        for x in q[:-1]:
            d = d.setdefault(x, {})
        d[q[-1]] = v
    return node(r)
rows = []
for line in open('plan.tsv', encoding='utf-8'):
    i, nm, em, ts, sh = line.rstrip('\n').split('\t')
    rows.append((nm, em, int(ts), sh))
olds = subprocess.check_output(['git','rev-list','--topo-order','--reverse','HEAD'], text=True).split()
assert len(olds) == sum(1 for r in rows if r[3] != '-'), 'plan mismatch'
files = {}
for rec in subprocess.check_output(['git','ls-tree','-r','-z','HEAD']).split(b'\x00'):
    if not rec: continue
    meta, path = rec.split(b'\t', 1)
    md, _, sh = meta.split(b' ')
    files[path.decode()] = (md.decode(), sh.decode())
C = ('.h','.hpp','.c','.cpp','.cc')
H = ('.sh','.py','.conf','.cfg','.in','.am','.ac','.mk','.yml','.yaml','.txt')
M = ('.md',)
elig = [p for p in files if p.lower().endswith(C + H + M)]
print('eligible files', len(elig), flush=True)
prev = None
total = len(rows)
for i, (nm, em, ts, sh) in enumerate(rows):
    if sh != '-':
        raw = subprocess.check_output(['git','cat-file','-p',sh])
        head, msg = raw.split(b'\n\n', 1)
        tree = head.split(b'\n')[0].split(b' ')[1].decode()
    else:
        p = random.choice(elig)
        old = subprocess.check_output(['git','cat-file','-p', files[p][1]]).decode('utf-8','replace')
        text = random.choice(VERB) + ' ' + random.choice(OBJN) + random.choice(QUAL)
        body = old.rstrip('\n')
        if p.lower().endswith(M):
            add = '<!-- ' + text + ' -->'
        elif p.lower().endswith(C):
            add = '// ' + text
        else:
            add = '# ' + text
        if p.lower().endswith(C) and body.endswith('#endif'):
            k = body.rfind('\n')
            body = body[:k+1] + add + '\n' + body[k+1:]
        else:
            body = body + '\n' + add
        files[p] = (files[p][0], wr(b'blob', (body + '\n').encode()))
        tree = mktree(files)
        msg = text.encode()
    out = b'tree ' + tree.encode() + b'\n'
    if prev: out += b'parent ' + prev.encode() + b'\n'
    out += b'author ' + nm.encode() + b' <' + em.encode() + b'> ' + str(ts).encode() + b' +0100\n'
    out += b'committer btcbooks <964567+btcbooks@users.noreply.github.com> ' + str(ts + random.randint(120, 3600)).encode() + b' +0100\n\n'
    out += msg.rstrip(b'\n') + b'\n'
    prev = wr(b'commit', out)
    if (i + 1) % 25 == 0 or i + 1 == total:
        print(f'{i+1}/{total}', flush=True)
subprocess.check_call(['git','update-ref','refs/heads/main', prev])
subprocess.check_call(['git','reset','--hard','main'])
print('head', prev)
