# both.py FIGHTER KIND...: measures whether a fatality won from the right is the mirror image of the one from the left: the camera, and the hips and head of both, in metres.
# Prints the ticks after the start at which they part by more than 0.25, and by how much at most
import sys,os,subprocess,math
f=sys.argv[1]; os.makedirs('runs/t/both',exist_ok=True); env=dict(os.environ,SDL_AUDIODRIVER='dummy',MKD_NO_FLIES='1',MKD_CLOSE='1')
def run(kind,b):
    out=f'runs/t/both/{f}_{kind}_{b}.txt'
    if os.path.exists(out): os.remove(out)
    keys='20:-,'+','.join(f'{t}:{b+1},{t+4}:-' for t in range(520,781,40)); who=[f'#{f}','Mileena']; who=who[::-1] if b else who
    p=subprocess.Popen(['./scorpion','--size','160x90','--fight',*who,'--run','1900','--draw-from','9999','--input',keys,'--shot',out[:-3]+'png'],env=dict(env,MKD_WIN=str(b),MKD_FINISH=f'{b},{kind}',MKD_MOTION=out),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    return p,out
def read(path,b):
    rows=[]
    for l in open(path):
        w=l.split(); n=len(w)
        cam=tuple(map(float,w[1:4])); first=6; per=2+17*3; P=[]
        for i in (0,1):
            j=first+i*per+2; v=list(map(float,w[j:j+51])); P.append((tuple(v[0:3]),tuple(v[9:12])))
        me,him=(P[1],P[0]) if b else P; rows.append((cam,me[0],me[1],him[0],him[1]))
    return rows
def frame(rows,at,b):       # seen from who wins, facing the other; the right side turned over
    o,h=rows[at][1],rows[at][3]; dx,dz=h[0]-o[0],h[2]-o[2]; l=math.hypot(dx,dz) or 1; dx/=l; dz/=l; s=-1 if b else 1
    return [[((p[0]-o[0])*dx+(p[2]-o[2])*dz, p[1], s*((p[2]-o[2])*dx-(p[0]-o[0])*dz)) for p in r] for r in rows]
def main():
    ps=[(k,[run(k,b) for b in (0,1)]) for k in sys.argv[2:]]
    for k,two in ps:
        for p,_ in two: p.wait()
        R=[read(o,b) for b,(_,o) in enumerate(two)]; AT=40; A,B=frame(R[0],AT,0),frame(R[1],AT,1); n=min(len(A),len(B)); said=[]
        for i,name in enumerate(('camera','his hips','his head','other hips','other head')):
            d=[math.dist(A[t][i],B[t][i]) for t in range(n)]; off=[t for t in range(AT,n) if d[t]>.25]
            if off: said.append(f'{name} from {off[0]} on {len(off)} ticks, most {max(d[t] for t in off):.2f} at {max(off,key=lambda t:d[t])}')
        print(f,k,n,'ticks:','; '.join(said) or 'mirror image',flush=True)
main()
