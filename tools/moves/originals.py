"""How long the originals hold still while the winner is in view, and how long they take to come to it. First: for k in 1 2; do for f in {0..27}; do zsh tools/moves/motion.sh $k $f Scorpion; done; done
   python tools/moves/originals.py [FILE...]: the same for others, such as runs/motion/5-41.txt; needs numpy"""
import sys, glob, os; sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from motion import *
# which way the camera's angle points: the convention that has the two fighters in front most often
def fwd(y,k): return np.array([[np.sin(y),np.cos(y)],[-np.sin(y),-np.cos(y)],[np.cos(y),np.sin(y)],[-np.cos(y),-np.sin(y)],[-np.sin(y),np.cos(y)],[np.sin(y),-np.cos(y)]][k])
R={p[12:-4]:load(p) for p in sorted(glob.glob('runs/motion/[12]-*.txt'))}
R={k:r for k,r in R.items() if len(r)>200 and any('FT_' in x[2][0][0] or 'z_fat' in x[2][0][0] for x in r)}
def cosine(r,i,k,who=0):
    c=np.array(r[i][1]); d=r[i][2][who][2][0]-c[:3]; f=fwd(c[4],k); d=d[[0,2]]; return d@f/np.linalg.norm(d)
sc=[np.mean([max(cosine(r,i,k,0),cosine(r,i,k,1)) for r in R.values() for i in range(35,300,15)]) for k in range(6)]; k=int(np.argmax(sc)); print('convention',k,np.round(sc,2))
def holds(r,lo=34,hi=450):
    s=study(r); out=[]
    for a,l in s['still']:
        if a<lo or a>min(hi,len(r)-2): continue
        if np.mean([cosine(r,i,k)>0.8 for i in range(a,a+l,3)])<=0.5: continue
        h=np.linalg.norm(np.diff(s['p'],axis=0),axis=2).max(1)*100; b=max(lo,a-60); q=b+int(np.argmax(h[b:a])) if a>b else a
        slow=a
        out.append((a,l,a-q,round(float(h[q]),1),round(float(s['move'][a:a+l].mean()*100),2)))
    return out
A={n:holds(r) for n,r in R.items()}; H=[x for v in A.values() for x in v]
ls=np.array([x[1] for x in H]); fast=np.array([x[2] for x in H if x[3]>8])
print(len(R),'moves,',sum(1 for v in A.values() if v),'hold still in view; holds',len(H),'length median',np.median(ls),'quartiles',np.percentile(ls,[25,75,90]),'longest',ls.max())
print('from the fastest moment (over 8 cm a tick) to still, ticks: median',np.median(fast),np.percentile(fast,[10,25,75]))
print('share of the first 450 ticks still in view: median %', np.median([100*sum(x[1] for x in v)/416 for v in A.values()]))
for p in sys.argv[1:]:
    v = holds(load(p)); print(p, '(at, ticks, since the fastest moment, how fast that was, cm a tick meanwhile)', v, 'still in view %.0f%%' % (100 * sum(x[1] for x in v) / 416))
