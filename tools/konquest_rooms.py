import sys; sys.path.insert(0,'tmp')
from places import *
import json
ALL={}
for r in NUM:
    try: s=load(r)
    except Exception as e: print(r,e); continue
    s,tb,obj,inside=realm(r)
    callers=defaultdict(set); I=[]
    for i in range(len(s.f)):
        for at,p,f,a in code(s,i):
            if f>>24:
                if B[f&0xffffff]=='call': callers[a[0]-1].add(i)
            elif F[f]=='start_konquest_interior': I.append((i,a))
    print('=====',r,'calls',len(I),'uids',len(obj))
    n=lambda x: tname(s,x-1) if 0<x<=len(s.t) else (None if not x else x)
    out=[]
    for i,a in I:
        doors=set(); todo=[i]; seen=set()
        while todo:
            g=todo.pop()
            if g in seen: continue
            seen.add(g); m=re.match(r'trigger_(\d+)_door_(\d+)',fname(s,g))
            if m: doors.add((int(m[1]),int(m[2])))
            else: todo+=callers[g]
        row=rows(s,a[0]-1)[0] if 0<a[0]<=len(s.t) else None
        g=lambda x:[v for q in (rows(s,x-1) or []) for v in q if isinstance(v,str)] if 0<x<=len(s.t) else []
        d=dict(fn=fname(s,i),doors=sorted(doors),pos=[tuple(round(c) for c in obj[u]) for u,_ in doors if u in obj],room=n(a[0]),objs=n(a[1]),items=g(a[2]),npcs=g(a[3]),walls=n(a[4]),floor=n(a[5]),
           props=[q[0] for q in rows(s,a[1]-1)] if 0<a[1]<=len(s.t) else [], roomrow=row)
        out.append(d); print({k:v for k,v in d.items() if k!='roomrow'})
    ALL[r]=out
json.dump(ALL,open(sys.path[0] and '%s/rooms.json'%__file__.rsplit('/',1)[0],'w'),default=str)
