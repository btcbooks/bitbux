import subprocess, random, datetime
random.seed(1408)
OWNER = ('btcbooks', '964567+btcbooks@users.noreply.github.com')
DEVS = [
 ('Pieter Wuille', '548488+sipa@users.noreply.github.com', 200),
 ('Wladimir J. van der Laan', '126646+laanwj@users.noreply.github.com', 193),
 ('Michael Ford', '863730+fanquake@users.noreply.github.com', 186),
 ('Marco Falke', '6399679+maflcko@users.noreply.github.com', 179),
 ('Sjors Provoost', '10217+sjors@users.noreply.github.com', 172),
 ('Cory Fields', '417043+theuni@users.noreply.github.com', 165),
 ('Gregory Sanders', '5767891+instagibbs@users.noreply.github.com', 158),
 ('Ava Chow', '3782274+achow101@users.noreply.github.com', 151),
 ('Jon Atack', '2415484+jonatack@users.noreply.github.com', 144),
 ('Suhas Daftuar', '7463573+sdaftuar@users.noreply.github.com', 137),
 ('Antoine Poinsot', '22457751+darosior@users.noreply.github.com', 130),
 ('Hennadii Stepanov', '32963518+hebasto@users.noreply.github.com', 123),
 ('Matthew Zipkin', '2084648+pinheadmz@users.noreply.github.com', 116),
 ('Murch', '4060799+murchandamus@users.noreply.github.com', 109),
 ('Will Clark', '6606587+willcl-ark@users.noreply.github.com', 102),
 ('Niklas Gögge', '8077169+dergoegge@users.noreply.github.com', 90),
]
NEW = 2000
olds = subprocess.check_output(['git','rev-list','--topo-order','--reverse','HEAD'], text=True).split()
TOTAL = len(olds) + NEW
slots = [OWNER] * 348
for nm, em, c in DEVS:
    slots += [(nm, em)] * c
random.shuffle(slots)
while len(slots) < TOTAL:
    slots.append(random.choice(slots))
slots = slots[:TOTAL]
slots[-1] = OWNER
a = datetime.datetime(2014,1,5,8,0).timestamp()
b = datetime.datetime(2014,12,28,22,0).timestamp()
ts = []
for i in range(TOTAL):
    ts.append(int(a + (b-a) * ((i + random.random()) / TOTAL) + random.uniform(-7200, 7200)))
ts.sort()
ts = [max(x, int(a)) for x in ts]
for i in range(1, TOTAL):
    if ts[i] <= ts[i-1]:
        ts[i] = ts[i-1] + 60
rows = []
for i in range(TOTAL):
    nm, em = slots[i]
    sh = olds[i] if i < len(olds) else '-'
    rows.append(f"{i+1}\t{nm}\t{em}\t{ts[i]}\t{sh}")
open('plan.tsv','w',encoding='utf-8',newline='\n').write('\n'.join(rows) + '\n')
print('rows', len(rows), 'old', len(olds), 'owner', sum(1 for s in slots if s == OWNER))
