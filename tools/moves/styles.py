# styles.py [FIGHTER[:KIND]...]: whether a finishing move of ours ends the same whichever style it is won in, from the first style (WATCH in Fatality training) and the two others.
# Compares the animation he ends with and the joints of the last pictures. Without names, every fighter with one of ours. JOBS=n at once
import sys,os,subprocess,math
from concurrent.futures import ThreadPoolExecutor
D='runs/t/styles'; os.makedirs(D,exist_ok=True); RUN=os.environ.get('RUN','2500')
def run(f,k,s):
    out=f'{D}/{f}_{k}_{s}.txt'
    if os.path.exists(out): os.remove(out)
    keys='20:-,'+','.join(f'{t}:1,{t+4}:-' for t in range(520,781,40))
    env=dict(os.environ,SDL_AUDIODRIVER='dummy',MKD_NO_FLIES='1',MKD_CLOSE='1',MKD_WIN='0',MKD_FINISH=f'0,{k}',MKD_STYLE=str(s),MKD_MOTION=out)
    p=subprocess.run(['./scorpion','--size','160x90','--fight',f'#{f}','Mileena','--run',RUN,'--draw-from','9999','--input',keys,'--shot',out[:-3]+'png'],env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,errors='replace')
    open(out[:-3]+'log','w').write(p.stdout); return p.returncode
def read(f,k,s):
    rows=[]
    try:
        for l in open(f'{D}/{f}_{k}_{s}.txt'):
            w=l.split()
            if len(w)<6+2+51: continue
            v=list(map(float,w[8:59])); hip,head=v[0:3],v[9:12]; rows.append((w[6],float(w[7]),[ (v[i]-hip[0],v[i+1],v[i+2]-hip[2]) for i in range(0,51,3)]))
    except OSError: pass
    return rows
def main():
    todo=[]
    for a in sys.argv[1:] or [*map(str,range(33,56)),'0','3']:
        f,_,k=a.partition(':'); todo+=[(int(f),int(x)) for x in ([k] if k else '4567')]
    with ThreadPoolExecutor(int(os.environ.get('JOBS','6'))) as ex: codes=dict(zip([(f,k,s) for f,k in todo for s in range(3)],ex.map(lambda a:run(*a),[(f,k,s) for f,k in todo for s in range(3)])))
    for f,k in todo:
        R=[read(f,k,s) for s in range(3)]
        if not R[0]: continue
        said=[]
        for s in (1,2):
            A,B=R[0],R[s]; n=min(len(A),len(B))
            if n==0: said.append(f'style {s}: no move'); continue
            names=[t for t in range(n) if A[t][0]!=B[t][0]]; far=[max(math.dist(p,q) for p,q in zip(A[t][2],B[t][2])) for t in range(n)]
            late=[t for t in range(60,n) if far[t]>.1]
            said.append(f'style {s}: '+(f'{len(names)} other clips from {names[0]}, last {A[n-1][0]}/{B[n-1][0]}; ' if names else '')+(f'joints apart {len(late)} from {late[0]}, at the end {far[n-1]:.2f}' if late else 'same'))
        print(f,k,len(R[0]),[codes[f,k,s] for s in range(3)],' | '.join(said),flush=True)
main()
